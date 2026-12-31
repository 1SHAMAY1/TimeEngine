#include "PreRequisites.h"
#include "SceneSerializer.hpp"
#include "Log.h"
#include "ComponentRegistry.hpp"
#include "TagComponent.hpp"
#include "TilemapComponent.hpp"
#include "Path2DComponent.hpp"
#include "TransformComponent.hpp"
#include "Utils/TEFileSystem.hpp"

SceneSerializer::SceneSerializer(const TERef<Scene> &scene) : m_Scene(scene) {}

bool SceneSerializer::Serialize(const TEString &filepath)
{
    TEString parentDir = filepath.GetParentPath();
    if (!parentDir.IsEmpty() && !TEFileSystem::Exists(parentDir))
    {
        TEFileSystem::CreateDirectories(parentDir);
    }

    TEString outContent;
    if (!SerializeToString(outContent))
        return false;

    return TEFileSystem::WriteAllText(filepath, outContent);
}

bool SceneSerializer::SerializeToString(TEString &outString)
{
    if (!m_Scene)
        return false;

    TEString out;
    out += "Scene: ";
    out += m_Scene->GetName();
    out += "\n";
    out += "Entities:\n";

    auto &entityManager = m_Scene->GetEntityManager();
    TEArray<EntityID> entities;
    entities.Reserve(entityManager.GetAliveCount());
    entityManager.ForEachAliveEntity([&](EntityID id) { entities.Add(id); });

    for (EntityID id : entities)
    {
        Entity entity(id, &entityManager);

        // Skip transient entities spawned by SubSceneComponent
        if (auto *tc = entityManager.GetComponent<TransformComponent>(entity))
        {
            if (tc->bIsSubSceneInstance)
                continue;
        }

        out += "  - Entity: ";
        out += TEString::FromInt64(static_cast<int64_t>(id));
        out += "\n";

        // Tag
        auto *tagComp = entityManager.GetComponent<TagComponent>(entity);
        if (tagComp)
        {
            out += "    Tag: ";
            out += tagComp->Tag;
            out += "\n";
        }

        // Components via ComponentRegistry (ID-based so flat packed DynamicSchema & pure-data components work cleanly)
        TEArray<ComponentID> compIDs;
        entityManager.GetAllComponentIDs(id, compIDs);
        const auto &registryMap = ComponentRegistry::Get().GetComponents();

        for (size_t ci = 0; ci < compIDs.Num(); ++ci)
        {
            ComponentID compID = compIDs[ci];
            void *rawComp = entityManager.GetComponentRaw(id, compID);
            if (!rawComp)
                continue;

            TEStringView nameView = ComponentTypeRegistry::Get().GetName(compID);
            TEString compName(nameView.data(), nameView.size());
            if (compName.IsEmpty() || compName == "TagComponent")
                continue;

            const ComponentTypeInfo *typeInfo = entityManager.FindComponentTypeInfo(compID);
            const bool isDynamicSchema =
                typeInfo && HasComponentFlag(typeInfo->Flags, EComponentFlags::DynamicSchema);

            auto it = registryMap.find(compName);
            if (it != registryMap.end())
            {
                out += "    ";
                out += compName;
                out += ":\n";
                for (const auto &prop : it->second.Properties)
                {
                    if (prop.SerializeFunc)
                    {
                        TEString valStr = prop.SerializeFunc(rawComp);
                        out += "      ";
                        out += prop.Name;
                        out += ": ";
                        out += valStr;
                        out += "\n";
                    }
                }

                if (compName == "TilemapComponent")
                {
                    auto *tilemap = static_cast<TilemapComponent *>(rawComp);
                    TEArray<TEString> layerLines;
                    tilemap->SerializeLayersToLines(layerLines);
                    if (!layerLines.IsEmpty())
                    {
                        out += "      TileLayers:\n";
                        for (const auto &layerLine : layerLines)
                        {
                            out += "        - ";
                            out += layerLine;
                            out += "\n";
                        }
                    }
                }
                else if (compName == "Path2DComponent")
                {
                    auto *pathComp = static_cast<Path2DComponent *>(rawComp);
                    out += "      PathData: ";
                    out += pathComp->SerializePathToLine();
                    out += "\n";
                }
            }
        }

        if (const auto *sc = entityManager.GetComponent<ScriptComponent>(id))
        {
            if (!sc->Scripts.IsEmpty())
            {
                out += "    Scripts:\n";
                for (const auto &slot : sc->Scripts)
                {
                    out += "      - Handle: ";
                    out += TEString::FromInt64(static_cast<int64_t>(slot.ScriptHandle));
                    out += "\n";
                }
            }
        }
    }

    if (m_Scene->HasEmbeddedScript())
    {
        out += "---BeginSceneScript---\n";
        out += m_Scene->GetEmbeddedScriptSource();
        if (!out.EndsWith("\n"))
            out += "\n";
        out += "---EndSceneScript---\n";
    }

    outString = out;
    return true;
}

bool SceneSerializer::Deserialize(const TEString &filepath)
{
    if (!TEFileSystem::Exists(filepath))
        return false;

    TEString content = TEFileSystem::ReadAllText(filepath);
    return DeserializeFromString(content);
}

bool SceneSerializer::DeserializeFromString(const TEString &inString)
{
    if (!m_Scene)
        return false;

    auto &entityManager = m_Scene->GetEntityManager();

    Entity currentEntity;
    void *currentComponent = nullptr;
    TEString currentComponentName = "";
    bool readingScripts = false;
    bool readingTileLayers = false;

    // Extract embedded SceneScript section if present
    int scriptStart = inString.Find("---BeginSceneScript---");
    int scriptEnd = inString.Find("---EndSceneScript---");
    if (scriptStart >= 0 && scriptEnd > scriptStart)
    {
        int startPos = scriptStart + 22; // length of "---BeginSceneScript---"
        TEString scriptSource = inString.Mid(startPos, scriptEnd - startPos).Trim();
        m_Scene->SetEmbeddedScriptSource(scriptSource);
    }

    TEMap<EntityID, EntityID> idMap;
    TEArray<TEPair<EntityID, EntityID>> pendingParents;

    TEArray<TEString> lines = inString.Split("\n");

    for (const auto &rawLine : lines)
    {
        TEString line = rawLine.Trim();
        if (line.IsEmpty())
            continue;

        if (line == "---BeginSceneScript---")
            break; // Stop entity parsing at scene script block

        size_t indent = 0;
        for (size_t i = 0; i < rawLine.Length(); ++i)
        {
            if (rawLine[i] == ' ' || rawLine[i] == '\t')
                indent++;
            else
                break;
        }

        if (line.StartsWith("Scene:"))
        {
            continue;
        }

        if (line == "Entities:")
        {
            continue;
        }

        if (line.StartsWith("- Entity:"))
        {
            readingScripts = false;
            readingTileLayers = false;
            TEString idStr = line.Mid(9).Trim();

            EntityID oldID = 0;
            if (!idStr.IsEmpty())
            {
                oldID = static_cast<EntityID>(idStr.ToInt64());
            }

            currentEntity = m_Scene->CreateEntity();
            if (oldID != 0)
            {
                idMap[oldID] = currentEntity.GetID();
            }
            currentComponent = nullptr;
            currentComponentName = "";
            continue;
        }

        if (!currentEntity.IsValid())
            continue;

        if (line.StartsWith("Tag:") && indent == 4)
        {
            TEString tagStr = line.Mid(4).Trim();
            auto *tagComp = entityManager.GetComponent<TagComponent>(currentEntity);
            if (tagComp)
            {
                tagComp->Tag = tagStr;
            }
            continue;
        }

        if (indent == 4 && line == "Scripts:")
        {
            readingScripts = true;
            readingTileLayers = false;
            currentComponent = nullptr;
            continue;
        }

        if (indent == 4 && line.EndsWith(":"))
        {
            readingScripts = false;
            readingTileLayers = false;
            TEString compName = line.Left(line.Length() - 1).Trim();
            currentComponentName = compName;

            const auto &registryMap = ComponentRegistry::Get().GetComponents();
            auto it = registryMap.find(currentComponentName);
            if (it != registryMap.end())
            {
                if (it->second.Factory)
                {
                    currentComponent = it->second.Factory(&entityManager, currentEntity.GetID());
                }
            }
            else
            {
                currentComponent = nullptr;
            }
            continue;
        }

        if (indent == 6 && line == "Scripts:")
        {
            readingScripts = true;
            readingTileLayers = false;
            continue;
        }

        if (indent == 6 && line == "TileLayers:")
        {
            readingTileLayers = true;
            readingScripts = false;
            if (currentComponent && currentComponentName == "TilemapComponent")
            {
                static_cast<TilemapComponent *>(currentComponent)->ClearLayers();
            }
            continue;
        }

        if (indent == 8 && readingTileLayers && line.StartsWith("- "))
        {
            if (currentComponent && currentComponentName == "TilemapComponent")
            {
                static_cast<TilemapComponent *>(currentComponent)->DeserializeLayerLine(line.Mid(2));
            }
            continue;
        }

        if ((indent == 6 || indent == 8) && readingScripts && line.StartsWith("- Handle:"))
        {
            TEString hStr = line.Mid(9).Trim();
            if (!hStr.IsEmpty())
            {
                AssetHandle handle = static_cast<AssetHandle>(hStr.ToInt64());
                auto *sc = entityManager.GetComponent<ScriptComponent>(currentEntity.GetID());
                if (!sc)
                    sc = entityManager.AddComponent<ScriptComponent>(currentEntity.GetID());
                if (sc)
                    sc->AddScript(handle);
            }
            continue;
        }

        if (indent == 6 && line.StartsWith("PathData:"))
        {
            if (currentComponent && currentComponentName == "Path2DComponent")
            {
                static_cast<Path2DComponent *>(currentComponent)->DeserializePathLine(line.Mid(9).Trim());
            }
            continue;
        }

        if (indent == 6 && currentComponent)
        {
            int colonPos = line.Find(":");
            if (colonPos != -1)
            {
                TEString propName = line.Left(colonPos).Trim();
                TEString propValue = line.Mid(colonPos + 1).Trim();

                const auto &registryMap = ComponentRegistry::Get().GetComponents();
                auto it = registryMap.find(currentComponentName);
                if (it != registryMap.end())
                {
                    for (const auto &prop : it->second.Properties)
                    {
                        if (prop.Name == propName && prop.DeserializeFunc)
                        {
                            if (propName == "Parent")
                            {
                                if (!propValue.IsEmpty() && propValue != "0")
                                {
                                    EntityID oldID = static_cast<EntityID>(propValue.ToInt64());
                                    pendingParents.Add({currentEntity.GetID(), oldID});
                                }
                                else
                                {
                                    prop.DeserializeFunc(currentComponent, "0");
                                }
                            }
                            else
                            {
                                prop.DeserializeFunc(currentComponent, propValue);
                            }
                            break;
                        }
                    }
                }
            }
        }
    }

    // Pass 2.5: Resolve Parent links now that all entities exist in idMap
    for (const auto &entry : pendingParents)
    {
        auto *tc = entityManager.GetComponent<TransformComponent>(Entity(entry.Key, &entityManager));
        if (!tc)
            continue;
        if (idMap.find(entry.Value) != idMap.end())
            tc->Parent = idMap[entry.Value];
        else
            tc->Parent = 0;
    }

    // Pass 3: Rebuild intrusive TransformComponent sibling hierarchy links
    entityManager.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (auto *tc = entityManager.GetComponent<TransformComponent>(id))
            {
                tc->FirstChild = NullEntity;
                tc->NextSibling = NullEntity;
                tc->PrevSibling = NullEntity;
            }
        });

    entityManager.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (auto *tc = entityManager.GetComponent<TransformComponent>(id))
            {
                if (tc->Parent != NullEntity && entityManager.IsValid(tc->Parent))
                {
                    EntityID parentID = tc->Parent;
                    tc->Parent = NullEntity;
                    TETransformHierarchyLinkChild(entityManager, parentID, id);
                }
            }
        });

    return true;
}

bool SceneSerializer::SerializeEntityToString(Scene *scene, Entity entity, TEString &outString)
{
    if (!scene || !entity.IsValid())
        return false;

    auto &entityManager = scene->GetEntityManager();
    EntityID id = entity.GetID();

    TEString out;
    out += "Entity: ";
    out += TEString::FromInt64(static_cast<int64_t>(id));
    out += "\n";

    // Tag
    auto *tagComp = entityManager.GetComponent<TagComponent>(entity);
    if (tagComp)
    {
        out += "  Tag: ";
        out += tagComp->Tag;
        out += "\n";
    }

    // Components via ComponentRegistry
    TEArray<ComponentID> allCompIDs;
    entityManager.GetAllComponentIDs(id, allCompIDs);
    const auto &registryMap = ComponentRegistry::Get().GetComponents();
    auto &compReg = ComponentRegistry::Get();

    for (size_t ci = 0; ci < allCompIDs.Num(); ++ci)
    {
        const ComponentMetadata *meta = compReg.GetMetadataByID(allCompIDs[ci]);
        void *comp = entityManager.GetComponentRaw(id, allCompIDs[ci]);
        if (!meta || !comp)
            continue;

        const TEString &compName = meta->ClassName;
        if (compName == "TagComponent" || compName == "ScriptComponent" || compName == "WorldTransformComponent")
            continue;

        auto it = registryMap.find(compName);
        if (it != registryMap.end())
        {
            out += "  ";
            out += compName;
            out += ":\n";
            for (const auto &prop : it->second.Properties)
            {
                if (prop.SerializeFunc)
                {
                    TEString valStr = prop.SerializeFunc(comp);
                    out += "    ";
                    out += prop.Name;
                    out += ": ";
                    out += valStr;
                    out += "\n";
                }
            }

            if (compName == "TilemapComponent")
            {
                auto *tilemap = static_cast<TilemapComponent *>(comp);
                TEArray<TEString> layerLines;
                tilemap->SerializeLayersToLines(layerLines);
                if (!layerLines.IsEmpty())
                {
                    out += "    TileLayers:\n";
                    for (const auto &layerLine : layerLines)
                    {
                        out += "      - ";
                        out += layerLine;
                        out += "\n";
                    }
                }
            }
        }
    }

    if (const auto *sc = entityManager.GetComponent<ScriptComponent>(id))
    {
        if (!sc->Scripts.IsEmpty())
        {
            out += "  Scripts:\n";
            for (const auto &slot : sc->Scripts)
            {
                out += "    - Handle: ";
                out += TEString::FromInt64(static_cast<int64_t>(slot.ScriptHandle));
                out += "\n";
            }
        }
    }

    outString = out;
    return true;
}

Entity SceneSerializer::DeserializeEntityFromString(Scene *scene, const TEString &inString, EntityID preferredID)
{
    if (!scene || inString.IsEmpty())
        return Entity();

    auto &entityManager = scene->GetEntityManager();
    TEArray<TEString> lines = inString.Split("\n");

    Entity currentEntity;
    void *currentComponent = nullptr;
    TEString currentComponentName = "";
    bool readingScripts = false;
    bool readingTileLayers = false;

    for (const auto &rawLine : lines)
    {
        TEString line = rawLine.Trim();
        if (line.IsEmpty())
            continue;

        size_t indent = 0;
        for (size_t i = 0; i < rawLine.Length(); ++i)
        {
            if (rawLine[i] == ' ' || rawLine[i] == '\t')
                indent++;
            else
                break;
        }

        if (line.StartsWith("Entity:"))
        {
            TEString idStr = line.Mid(7).Trim();
            EntityID id = preferredID;
            if (id == 0 && !idStr.IsEmpty())
            {
                id = static_cast<EntityID>(idStr.ToInt64());
            }

            if (id != 0 && !entityManager.IsValid(id))
            {
                currentEntity = scene->CreateEntityWithID(id);
            }
            else
            {
                currentEntity = scene->CreateEntity();
            }

            currentComponent = nullptr;
            currentComponentName = "";
            readingScripts = false;
            readingTileLayers = false;
            continue;
        }

        if (!currentEntity.IsValid())
            continue;

        if (line.StartsWith("Tag:") && (indent == 2 || indent == 4))
        {
            TEString tagStr = line.Mid(4).Trim();
            auto *tagComp = entityManager.GetComponent<TagComponent>(currentEntity);
            if (tagComp)
            {
                tagComp->Tag = tagStr;
            }
            continue;
        }

        if ((indent == 2 || indent == 4) && line.EndsWith(":") && line != "Scripts:" && line != "TileLayers:")
        {
            readingScripts = false;
            readingTileLayers = false;
            TEString compName = line.Left(line.Length() - 1).Trim();
            currentComponentName = compName;

            const auto &registryMap = ComponentRegistry::Get().GetComponents();
            auto it = registryMap.find(currentComponentName);
            if (it != registryMap.end())
            {
                if (currentComponentName == "TransformComponent")
                {
                    currentComponent = entityManager.GetComponent<TransformComponent>(currentEntity);
                }
                else if (it->second.Factory)
                {
                    currentComponent = it->second.Factory(&entityManager, currentEntity.GetID());
                }
            }
            else
            {
                currentComponent = nullptr;
            }
            continue;
        }

        if ((indent == 2 || indent == 4 || indent == 6) && line == "Scripts:")
        {
            readingScripts = true;
            readingTileLayers = false;
            continue;
        }

        if ((indent == 4 || indent == 6) && line == "TileLayers:")
        {
            readingTileLayers = true;
            readingScripts = false;
            if (currentComponent && currentComponentName == "TilemapComponent")
            {
                static_cast<TilemapComponent *>(currentComponent)->ClearLayers();
            }
            continue;
        }

        if ((indent == 6 || indent == 8) && readingTileLayers && line.StartsWith("- "))
        {
            if (currentComponent && currentComponentName == "TilemapComponent")
            {
                static_cast<TilemapComponent *>(currentComponent)->DeserializeLayerLine(line.Mid(2));
            }
            continue;
        }

        if ((indent == 4 || indent == 6 || indent == 8) && readingScripts && line.StartsWith("- Handle:"))
        {
            TEString hStr = line.Mid(9).Trim();
            if (!hStr.IsEmpty())
            {
                AssetHandle handle = static_cast<AssetHandle>(hStr.ToInt64());
                auto *sc = entityManager.GetComponent<ScriptComponent>(currentEntity.GetID());
                if (!sc)
                    sc = entityManager.AddComponent<ScriptComponent>(currentEntity.GetID());
                if (sc)
                    sc->AddScript(handle);
            }
            continue;
        }

        if ((indent == 4 || indent == 6) && currentComponent)
        {
            int colonPos = line.Find(":");
            if (colonPos != -1)
            {
                TEString propName = line.Left(colonPos).Trim();
                TEString propValue = line.Mid(colonPos + 1).Trim();

                const auto &registryMap = ComponentRegistry::Get().GetComponents();
                auto it = registryMap.find(currentComponentName);
                if (it != registryMap.end())
                {
                    for (const auto &prop : it->second.Properties)
                    {
                        if (prop.Name == propName && prop.DeserializeFunc)
                        {
                            prop.DeserializeFunc(currentComponent, propValue);
                            break;
                        }
                    }
                }
            }
        }
    }

    return currentEntity;
}

bool SceneSerializer::DeserializeInto(const TEString &filepath, EntityID parentEntity,
                                      TEArray<EntityID> &outSpawnedRoots, TEArray<EntityID> &outAllSpawnedEntities)
{
    if (!m_Scene || !TEFileSystem::Exists(filepath))
        return false;

    auto &em = m_Scene->GetEntityManager();
    TESet<EntityID> existingBefore;
    em.ForEachAliveEntity([&](EntityID id) { existingBefore.Add(id); });

    TEString content = TEFileSystem::ReadAllText(filepath);
    if (!DeserializeFromString(content))
        return false;

    em.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (!existingBefore.Contains(id))
            {
                outAllSpawnedEntities.Add(id);
            }
        });

    for (EntityID id : outAllSpawnedEntities)
    {
        auto *tc = em.GetComponent<TransformComponent>(id);
        if (!tc || tc->Parent == 0)
        {
            outSpawnedRoots.Add(id);
            if (parentEntity != 0 && em.IsValid(parentEntity))
            {
                m_Scene->SetParent(Entity(id, &em), Entity(parentEntity, &em));
            }
        }
    }

    return true;
}

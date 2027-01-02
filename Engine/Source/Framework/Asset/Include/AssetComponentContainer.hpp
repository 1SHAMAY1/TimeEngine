#pragma once

#include "PreRequisites.h"
#include "EntityManager.hpp"
#include "ComponentRegistry.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/SmartPointers.hpp"

struct TE_API AssetNodeEntry
{
    EntityID ID = 0;
    EntityID ParentID = 0;
    TEString Name = "Root";
    bool Visible = true;
};

/**
 * Lazy-allocated ECS component container embeddable in non-DataAsset assets
 * (UIAsset, Actors, Prefabs, etc.). Pure DataAssets do not embed this, keeping
 * their memory footprint completely untouched.
 */
class TE_API AssetComponentContainer
{
public:
    AssetComponentContainer() = default;
    ~AssetComponentContainer() = default;

    AssetComponentContainer(const AssetComponentContainer &) = delete;
    AssetComponentContainer &operator=(const AssetComponentContainer &) = delete;

    AssetComponentContainer(AssetComponentContainer &&) = default;
    AssetComponentContainer &operator=(AssetComponentContainer &&) = default;

    bool IsInitialized() const { return m_EntityManager != nullptr && m_RootID != 0; }

    void EnsureInitialized(const TEString &rootName = "Root")
    {
        if (!m_EntityManager)
            m_EntityManager = CreateScope<EntityManager>();

        if (m_RootID == 0)
        {
            Entity root = m_EntityManager->CreateEntity();
            m_RootID = root.GetID();
            auto *tag = m_EntityManager->AddComponent<TagComponent>(m_RootID);
            if (tag)
                tag->Tag = rootName;
            m_EntityManager->AddComponent<TransformComponent>(m_RootID);
            m_Nodes.Add({m_RootID, 0, rootName, true});
        }
    }

    EntityManager *GetEntityManager() { return m_EntityManager.get(); }
    const EntityManager *GetEntityManager() const { return m_EntityManager.get(); }

    EntityID GetRootID() const { return m_RootID; }
    const TEArray<AssetNodeEntry> &GetNodes() const { return m_Nodes; }
    TEArray<AssetNodeEntry> &GetNodesMutable() { return m_Nodes; }

    AssetNodeEntry *FindNode(EntityID id)
    {
        for (size_t i = 0; i < m_Nodes.Num(); ++i)
        {
            if (m_Nodes[i].ID == id)
                return &m_Nodes[i];
        }
        return nullptr;
    }

    const AssetNodeEntry *FindNode(EntityID id) const
    {
        for (size_t i = 0; i < m_Nodes.Num(); ++i)
        {
            if (m_Nodes[i].ID == id)
                return &m_Nodes[i];
        }
        return nullptr;
    }

    EntityID CreateChildNode(const TEString &name, EntityID parentID = 0)
    {
        EnsureInitialized();
        EntityID actualParent = (parentID != 0 && FindNode(parentID)) ? parentID : m_RootID;
        Entity child = m_EntityManager->CreateEntity();
        EntityID id = child.GetID();
        auto *tag = m_EntityManager->AddComponent<TagComponent>(id);
        if (tag)
            tag->Tag = name;
        auto *tc = m_EntityManager->AddComponent<TransformComponent>(id);
        if (tc)
            tc->Parent = actualParent;
        m_Nodes.Add({id, actualParent, name, true});
        return id;
    }

    bool DeleteNode(EntityID id)
    {
        if (!m_EntityManager || id == 0 || id == m_RootID)
            return false;

        // Collect descendants iteratively to avoid stack recursion on deep trees
        TEArray<EntityID> toDelete;
        toDelete.Add(id);
        for (size_t idx = 0; idx < toDelete.Num(); ++idx)
        {
            EntityID cur = toDelete[idx];
            for (size_t i = 0; i < m_Nodes.Num(); ++i)
            {
                if (m_Nodes[i].ParentID == cur)
                    toDelete.Add(m_Nodes[i].ID);
            }
        }

        for (size_t idx = 0; idx < toDelete.Num(); ++idx)
        {
            EntityID target = toDelete[idx];
            if (m_EntityManager->IsValid(target))
                m_EntityManager->DestroyEntity(Entity(target, m_EntityManager.get()));
            for (int i = TECast<int>(m_Nodes.Num()) - 1; i >= 0; --i)
            {
                if (m_Nodes[static_cast<size_t>(i)].ID == target)
                    m_Nodes.RemoveAt(static_cast<size_t>(i));
            }
        }
        return true;
    }

    bool IsDescendantOf(EntityID candidate, EntityID ancestor) const
    {
        if (candidate == 0 || ancestor == 0)
            return false;
        EntityID cur = candidate;
        for (int depth = 0; depth < 64 && cur != 0; ++depth)
        {
            const AssetNodeEntry *node = FindNode(cur);
            if (!node)
                return false;
            if (node->ParentID == ancestor)
                return true;
            cur = node->ParentID;
        }
        return false;
    }

    bool ReparentNode(EntityID id, EntityID newParentID)
    {
        if (!m_EntityManager || id == 0 || id == m_RootID || id == newParentID)
            return false;
        if (newParentID == 0 || !FindNode(newParentID))
            newParentID = m_RootID;
        if (IsDescendantOf(newParentID, id))
            return false;

        AssetNodeEntry *entry = FindNode(id);
        if (!entry)
            return false;
        entry->ParentID = newParentID;
        if (auto *tc = m_EntityManager->GetComponent<TransformComponent>(id))
            tc->Parent = newParentID;
        return true;
    }

    bool MoveNodeOrder(EntityID id, int delta)
    {
        if (id == 0 || id == m_RootID || delta == 0)
            return false;
        int myIdx = -1;
        EntityID myParent = 0;
        for (size_t i = 0; i < m_Nodes.Num(); ++i)
        {
            if (m_Nodes[i].ID == id)
            {
                myIdx = TECast<int>(i);
                myParent = m_Nodes[i].ParentID;
                break;
            }
        }
        if (myIdx < 0)
            return false;

        const int step = (delta < 0) ? -1 : 1;
        int swapIdx = -1;
        for (int i = myIdx + step; i >= 0 && i < TECast<int>(m_Nodes.Num()); i += step)
        {
            if (m_Nodes[static_cast<size_t>(i)].ParentID == myParent)
            {
                swapIdx = i;
                break;
            }
        }
        if (swapIdx < 0)
            return false;

        AssetNodeEntry tmp = m_Nodes[static_cast<size_t>(myIdx)];
        m_Nodes[static_cast<size_t>(myIdx)] = m_Nodes[static_cast<size_t>(swapIdx)];
        m_Nodes[static_cast<size_t>(swapIdx)] = tmp;
        return true;
    }

    EntityID DuplicateNode(EntityID id)
    {
        if (!m_EntityManager || id == 0 || id == m_RootID)
            return 0;
        const AssetNodeEntry *srcRoot = FindNode(id);
        if (!srcRoot)
            return 0;

        // Collect subtree in parent-before-child BFS order
        TEArray<EntityID> subtree;
        subtree.Add(id);
        for (size_t idx = 0; idx < subtree.Num(); ++idx)
        {
            const EntityID cur = subtree[idx];
            for (size_t i = 0; i < m_Nodes.Num(); ++i)
            {
                if (m_Nodes[i].ParentID == cur)
                    subtree.Add(m_Nodes[i].ID);
            }
        }

        auto &registry = ComponentRegistry::Get();
        TEMap<EntityID, EntityID> remap;
        EntityID newRootID = 0;
        for (size_t idx = 0; idx < subtree.Num(); ++idx)
        {
            const EntityID oldID = subtree[idx];
            const AssetNodeEntry *oldEntry = FindNode(oldID);
            if (!oldEntry)
                continue;

            const EntityID mappedParent =
                (idx == 0) ? oldEntry->ParentID
                           : (remap.Find(oldEntry->ParentID) ? *remap.Find(oldEntry->ParentID) : m_RootID);
            const TEString newName = (idx == 0) ? (oldEntry->Name + " (Copy)") : oldEntry->Name;

            Entity created = m_EntityManager->CreateEntity();
            const EntityID newID = created.GetID();
            remap[oldID] = newID;
            if (idx == 0)
                newRootID = newID;

            m_Nodes.Add({newID, mappedParent, newName, oldEntry->Visible});

            TEArray<ComponentID> compIDs;
            m_EntityManager->GetAllComponentIDs(oldID, compIDs);
            for (size_t c = 0; c < compIDs.Num(); ++c)
            {
                const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[c]);
                if (!meta || !meta->Factory)
                    continue;
                void *dstComp = meta->Factory(m_EntityManager.get(), newID);
                void *srcComp = m_EntityManager->GetComponentRaw(oldID, compIDs[c]);
                if (!dstComp || !srcComp)
                    continue;
                for (size_t p = 0; p < meta->Properties.Num(); ++p)
                {
                    const auto &prop = meta->Properties[p];
                    if (prop.SerializeFunc && prop.DeserializeFunc)
                    {
                        const TEString val = prop.SerializeFunc(srcComp);
                        prop.DeserializeFunc(dstComp, val);
                    }
                }
                if (meta->OnPropertyChanged)
                    meta->OnPropertyChanged(m_EntityManager.get(), newID, dstComp, "");
            }

            if (auto *tc = m_EntityManager->GetComponent<TransformComponent>(newID))
                tc->Parent = mappedParent;
            if (auto *tag = m_EntityManager->GetComponent<TagComponent>(newID))
                tag->Tag = newName;
        }
        return newRootID;
    }

    void CloneInto(EntityManager &dstEm, EntityID dstParent, TEMap<EntityID, EntityID> &outIdMap) const
    {
        outIdMap.Clear();
        if (!m_EntityManager || m_Nodes.IsEmpty())
            return;

        auto &registry = ComponentRegistry::Get();

        // First pass: create entities and map IDs
        for (size_t i = 0; i < m_Nodes.Num(); ++i)
        {
            const AssetNodeEntry &node = m_Nodes[i];
            Entity dstEnt = dstEm.CreateEntity();
            const EntityID dstID = dstEnt.GetID();
            outIdMap[node.ID] = dstID;
        }

        // Second pass: clone every reflected component via SerializeFunc/DeserializeFunc and sync hierarchy
        for (size_t i = 0; i < m_Nodes.Num(); ++i)
        {
            const AssetNodeEntry &node = m_Nodes[i];
            const EntityID *dstPtr = outIdMap.Find(node.ID);
            if (!dstPtr)
                continue;
            const EntityID dstID = *dstPtr;

            TEArray<ComponentID> compIDs;
            m_EntityManager->GetAllComponentIDs(node.ID, compIDs);
            for (size_t c = 0; c < compIDs.Num(); ++c)
            {
                const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[c]);
                void *srcComp = m_EntityManager->GetComponentRaw(node.ID, compIDs[c]);
                if (!meta || !meta->Factory || !srcComp)
                    continue;
                void *dstComp = meta->Factory(&dstEm, dstID);
                if (!dstComp)
                    continue;
                for (size_t p = 0; p < meta->Properties.Num(); ++p)
                {
                    const auto &prop = meta->Properties[p];
                    if (prop.SerializeFunc && prop.DeserializeFunc)
                        prop.DeserializeFunc(dstComp, prop.SerializeFunc(srcComp));
                }
                if (meta->OnPropertyChanged)
                    meta->OnPropertyChanged(&dstEm, dstID, dstComp, "");
            }

            if (!dstEm.HasComponent<TagComponent>(dstID))
                dstEm.AddComponent<TagComponent>(dstID);
            if (auto *tag = dstEm.GetComponent<TagComponent>(dstID); tag && tag->Tag.IsEmpty())
                tag->Tag = node.Name;
            if (!dstEm.HasComponent<TransformComponent>(dstID))
                dstEm.AddComponent<TransformComponent>(dstID);

            EntityID mappedParent = dstParent;
            if (node.ParentID != 0)
            {
                if (const EntityID *p = outIdMap.Find(node.ParentID))
                    mappedParent = *p;
            }
            if (auto *tc = dstEm.GetComponent<TransformComponent>(dstID))
                tc->Parent = mappedParent;
        }
    }

    void *AddComponentByName(EntityID targetID, const TEString &className)
    {
        EnsureInitialized();
        if (targetID == 0 || !m_EntityManager->IsValid(targetID))
            targetID = m_RootID;

        const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadata(className);
        if (!meta || !meta->Factory)
            return nullptr;
        return meta->Factory(m_EntityManager.get(), targetID);
    }

    void RemoveComponentByID(EntityID targetID, ComponentID compID)
    {
        if (!m_EntityManager || compID == NullComponentID || targetID == 0)
            return;
        m_EntityManager->RemoveComponentByID(targetID, compID);
    }

    TEArray<ComponentID> GetComponentIDs(EntityID targetID) const
    {
        TEArray<ComponentID> out;
        if (!m_EntityManager || targetID == 0 || !m_EntityManager->IsValid(targetID))
            return out;
        m_EntityManager->GetAllComponentIDs(targetID, out);
        return out;
    }

    void *GetComponentRaw(EntityID targetID, ComponentID compID)
    {
        if (!m_EntityManager || targetID == 0 || !m_EntityManager->IsValid(targetID))
            return nullptr;
        return m_EntityManager->GetComponentRaw(targetID, compID);
    }

    void Clear()
    {
        m_Nodes.Clear();
        m_RootID = 0;
        m_EntityManager.reset();
    }

    TEString SerializeToText() const
    {
        if (!m_EntityManager || m_Nodes.IsEmpty())
            return "";

        TEString out;
        auto &registry = ComponentRegistry::Get();
        for (size_t i = 0; i < m_Nodes.Num(); ++i)
        {
            const AssetNodeEntry &node = m_Nodes[i];
            out += "ECSNode: " + TEString::FromInt64(static_cast<int64>(node.ID)) + "|" +
                   TEString::FromInt64(static_cast<int64>(node.ParentID)) + "|" + node.Name + "|" +
                   (node.Visible ? "1" : "0") + "\n";

            TEArray<ComponentID> compIDs;
            m_EntityManager->GetAllComponentIDs(node.ID, compIDs);
            for (size_t c = 0; c < compIDs.Num(); ++c)
            {
                const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[c]);
                void *comp = m_EntityManager->GetComponentRaw(node.ID, compIDs[c]);
                if (!meta || !comp)
                    continue;
                out += "ECSComp: " + TEString::FromInt64(static_cast<int64>(node.ID)) + "|" + meta->ClassName + "\n";

                for (size_t p = 0; p < meta->Properties.Num(); ++p)
                {
                    const auto &prop = meta->Properties[p];
                    if (prop.SerializeFunc)
                    {
                        out += "ECSProp: " + prop.Name + "=" + prop.SerializeFunc(comp) + "\n";
                    }
                }
            }
        }
        return out;
    }

    void DeserializeFromText(const TEString &text)
    {
        Clear();
        if (text.IsEmpty())
            return;

        m_EntityManager = CreateScope<EntityManager>();
        TEMap<EntityID, EntityID> idMap;
        void *currentComp = nullptr;
        EntityID currentEntityID = NullEntity;
        const ComponentMetadata *currentMeta = nullptr;

        TEArray<TEString> lines = text.Split("\n");
        for (size_t i = 0; i < lines.Num(); ++i)
        {
            TEString line = lines[i].Trim();
            if (line.IsEmpty())
                continue;

            if (line.StartsWith("ECSNode: "))
            {
                TEArray<TEString> parts = line.Mid(9).Split("|");
                if (parts.Num() >= 4)
                {
                    EntityID oldId = static_cast<EntityID>(parts[0].ToInt64());
                    EntityID oldParent = static_cast<EntityID>(parts[1].ToInt64());
                    TEString name = parts[2];
                    bool visible = (parts[3] == "1");

                    EntityID newParent = 0;
                    if (const EntityID *mappedParent = idMap.Find(oldParent))
                        newParent = *mappedParent;

                    Entity ent = m_EntityManager->CreateEntityWithID(oldId);
                    EntityID newId = ent.GetID();
                    idMap[oldId] = newId;
                    if (m_RootID == 0)
                        m_RootID = newId;
                    m_Nodes.Add({newId, newParent, name, visible});
                    currentComp = nullptr;
                    currentEntityID = NullEntity;
                    currentMeta = nullptr;
                }
            }
            else if (line.StartsWith("ECSComp: "))
            {
                TEArray<TEString> parts = line.Mid(9).Split("|");
                if (parts.Num() >= 2)
                {
                    EntityID oldId = static_cast<EntityID>(parts[0].ToInt64());
                    TEString className = parts[1];
                    const EntityID *mapped = idMap.Find(oldId);
                    EntityID targetId = mapped ? *mapped : m_RootID;
                    const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadata(className);
                    if (meta && meta->Factory && targetId != 0)
                    {
                        currentComp = meta->Factory(m_EntityManager.get(), targetId);
                        currentEntityID = targetId;
                        currentMeta = meta;
                    }
                    else
                    {
                        currentComp = nullptr;
                        currentEntityID = NullEntity;
                        currentMeta = nullptr;
                    }
                }
            }
            else if (line.StartsWith("ECSProp: ") && currentComp && currentMeta)
            {
                TEString kv = line.Mid(9);
                int eq = kv.Find("=");
                if (eq > 0)
                {
                    TEString key = kv.Left(eq);
                    TEString val = kv.Mid(eq + 1);
                    for (size_t p = 0; p < currentMeta->Properties.Num(); ++p)
                    {
                        if (currentMeta->Properties[p].Name == key && currentMeta->Properties[p].DeserializeFunc)
                        {
                            currentMeta->Properties[p].DeserializeFunc(currentComp, val);
                            if (currentMeta->OnPropertyChanged)
                                currentMeta->OnPropertyChanged(m_EntityManager.get(), currentEntityID, currentComp,
                                                               key);
                            break;
                        }
                    }
                }
            }
        }

        // Guarantee TransformComponent::Parent and TagComponent::Tag always match AssetNodeEntry
        for (size_t i = 0; i < m_Nodes.Num(); ++i)
        {
            if (auto *tc = m_EntityManager->GetComponent<TransformComponent>(m_Nodes[i].ID))
                tc->Parent = m_Nodes[i].ParentID;
            if (auto *tag = m_EntityManager->GetComponent<TagComponent>(m_Nodes[i].ID); tag && tag->Tag.IsEmpty())
                tag->Tag = m_Nodes[i].Name;
        }
    }

private:
    TEScope<EntityManager> m_EntityManager;
    EntityID m_RootID = 0;
    TEArray<AssetNodeEntry> m_Nodes;
};

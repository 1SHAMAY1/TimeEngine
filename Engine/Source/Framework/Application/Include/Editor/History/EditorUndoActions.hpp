#pragma once
#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "Editor/ECS/EditorComponents.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"

/// Shared POD state for entity create/destroy/hierarchy undo entries so callers
/// and tests can inspect the live/restored EntityID safely across undo/redo.
struct TE_API EditorEntityUndoState
{
    EntityID EntityId = 0;
    TEString Name;
    TEString Snapshot;
    TETransform Transform;
};

enum class EEntityHierarchyUndoAction : uint8_t
{
    Create = 0,
    Delete = 1
};

/// Zero-inheritance POD factory helpers constructing EditorUndoEntry items
/// for EditorWorld::GetUndoHistory() (replaces IEditorCommand subclasses).
struct TE_API EditorUndoActions
{
    static uint64_t MixKey(uint64_t seed, uint64_t value)
    {
        uint64_t h = seed ^ value;
        h *= 1099511628211ull;
        h ^= (h >> 33);
        return h ? h : 1ull;
    }

    static uint64_t MixString(uint64_t seed, const TEString &text)
    {
        uint64_t h = seed;
        const char *p = text.c_str();
        while (p && *p)
        {
            h ^= static_cast<uint64_t>(static_cast<unsigned char>(*p++));
            h *= 1099511628211ull;
        }
        return h ? h : 1ull;
    }

    /// NOTE: Raw targetPtr is only safe for non-ECS / non-relocating objects.
    /// For Chunked-Archetype ECS components, use MakeEntitySnapshot or MakeEntityTransform.
    template <typename T>
    static EditorUndoEntry MakePropertyChange(const TEString &propertyName, T *targetPtr, const T &oldVal,
                                              const T &newVal, TEFunction<void()> onApplied = nullptr)
    {
        EditorUndoEntry entry;
        entry.Label = "Edit Property '" + propertyName + "'";
        const uint64_t ptrKey = MixKey(0x50524F5043484701ull, reinterpret_cast<uintptr_t>(targetPtr));
        entry.MergeKey = MixString(MixKey(ptrKey, static_cast<uint64_t>(sizeof(T))), propertyName);
        entry.DoFn = [targetPtr, newVal, onApplied]()
        {
            if (targetPtr)
            {
                *targetPtr = newVal;
                if (onApplied)
                    onApplied();
            }
        };
        entry.UndoFn = [targetPtr, oldVal, onApplied]()
        {
            if (targetPtr)
            {
                *targetPtr = oldVal;
                if (onApplied)
                    onApplied();
            }
        };
        return entry;
    }

    /// Atomic multi-step undo entry: executes forward (0..N-1) and undoes in reverse (N-1..0).
    static EditorUndoEntry MakeBatch(const TEString &label, TEArray<EditorUndoEntry> entries)
    {
        auto sharedEntries = CreateRef<TEArray<EditorUndoEntry>>(TEMove(entries));
        EditorUndoEntry batch;
        batch.Label = label;
        batch.DoFn = [sharedEntries]()
        {
            for (size_t i = 0; i < sharedEntries->Num(); ++i)
            {
                if ((*sharedEntries)[i].DoFn)
                    (*sharedEntries)[i].DoFn();
            }
        };
        batch.UndoFn = [sharedEntries]()
        {
            for (size_t i = sharedEntries->Num(); i > 0; --i)
            {
                if ((*sharedEntries)[i - 1].UndoFn)
                    (*sharedEntries)[i - 1].UndoFn();
            }
        };
        return batch;
    }

    /// Archetype-safe entity replacement preserving EntityID, parent, sibling index, and children.
    static bool ApplyEntitySnapshot(const TERef<Scene> &scene, const TERef<EditorEntityUndoState> &state,
                                    const TEString &snapshot)
    {
        if (!scene || !state || snapshot.IsEmpty())
            return false;

        EntityManager &em = scene->GetEntityManager();
        EntityID parentID = NullEntity;
        int32 siblingIndex = -1;
        TEArray<EntityID> children;

        if (state->EntityId != NullEntity && em.IsValid(state->EntityId))
        {
            if (auto *tc = em.GetComponent<TransformComponent>(state->EntityId))
                parentID = tc->Parent;

            if (parentID != NullEntity && em.IsValid(parentID))
            {
                TEArray<EntityID> siblings;
                TETransformHierarchyCollectChildren(em, parentID, siblings);
                for (size_t i = 0; i < siblings.Num(); ++i)
                {
                    if (siblings[i] == state->EntityId)
                    {
                        siblingIndex = static_cast<int32>(i);
                        break;
                    }
                }
            }

            TETransformHierarchyCollectChildren(em, state->EntityId, children);
            for (size_t i = 0; i < children.Num(); ++i)
                TETransformHierarchyUnlinkChild(em, children[i]);

            scene->DestroyEntity(Entity(state->EntityId, &em));
        }

        Entity restored = SceneSerializer::DeserializeEntityFromString(scene.get(), snapshot, state->EntityId);
        if (!restored.IsValid())
            return false;

        state->EntityId = restored.GetID();
        if (parentID != NullEntity && em.IsValid(parentID))
        {
            TETransformHierarchyLinkChild(em, parentID, state->EntityId);
            if (siblingIndex >= 0)
                TETransformHierarchyReorderChild(em, parentID, state->EntityId, static_cast<size_t>(siblingIndex));
        }
        for (size_t i = 0; i < children.Num(); ++i)
        {
            if (em.IsValid(children[i]))
                TETransformHierarchyLinkChild(em, state->EntityId, children[i]);
        }

        scene->MarkDirty(true);
        return true;
    }

    static EditorUndoEntry MakeEntitySnapshot(const TEString &label, TERef<Scene> scene, EntityID entityID,
                                              const TEString &beforeSnapshot, const TEString &afterSnapshot,
                                              uint64_t mergeKey = 0,
                                              TERef<EditorEntityUndoState> *outState = nullptr)
    {
        auto state = CreateRef<EditorEntityUndoState>();
        state->EntityId = entityID;
        if (outState)
            *outState = state;

        EditorUndoEntry entry;
        entry.Label = label;
        entry.MergeKey = mergeKey;
        entry.DoFn = [scene, state, afterSnapshot]() { ApplyEntitySnapshot(scene, state, afterSnapshot); };
        entry.UndoFn = [scene, state, beforeSnapshot]() { ApplyEntitySnapshot(scene, state, beforeSnapshot); };
        return entry;
    }

    static EditorUndoEntry MakeReparentEntity(TERef<Scene> scene, EntityID entityID, EntityID oldParentID,
                                              EntityID newParentID, const TEString &entityName = "")
    {
        EditorUndoEntry entry;
        entry.Label = entityName.IsEmpty() ? ("Reparent Entity #" + TEString::FromInt64(static_cast<int64_t>(entityID)))
                                           : ("Reparent '" + entityName + "'");
        entry.DoFn = [scene, entityID, newParentID]()
        {
            if (!scene)
                return;
            EntityManager &em = scene->GetEntityManager();
            if (!em.IsValid(entityID))
                return;
            Entity parent = (newParentID != NullEntity && em.IsValid(newParentID)) ? Entity(newParentID, &em) : Entity();
            scene->SetParent(Entity(entityID, &em), parent);
        };
        entry.UndoFn = [scene, entityID, oldParentID]()
        {
            if (!scene)
                return;
            EntityManager &em = scene->GetEntityManager();
            if (!em.IsValid(entityID))
                return;
            Entity parent = (oldParentID != NullEntity && em.IsValid(oldParentID)) ? Entity(oldParentID, &em) : Entity();
            scene->SetParent(Entity(entityID, &em), parent);
        };
        return entry;
    }

    static EditorUndoEntry MakeEntityTransform(EntityID entityID, TERef<Scene> scene, const TETransform &oldTransform,
                                               const TETransform &newTransform, uint64_t mergeKey = 0)
    {
        EditorUndoEntry entry;
        entry.Label = "Transform Entity #" + TEString::FromInt(static_cast<int>(entityID));
        entry.MergeKey = (mergeKey != 0) ? mergeKey
                                         : MixKey(MixKey(0x5452414E53464D02ull, static_cast<uint64_t>(entityID)),
                                                  reinterpret_cast<uintptr_t>(scene.get()));
        entry.DoFn = [scene, entityID, newTransform]()
        {
            if (!scene)
                return;
            EntityManager &em = scene->GetEntityManager();
            Entity e(entityID, &em);
            if (e.IsValid())
            {
                if (auto *transform = e.GetComponent<TransformComponent>())
                {
                    transform->Transform = newTransform;
                    scene->MarkDirty(true);
                }
            }
        };
        entry.UndoFn = [scene, entityID, oldTransform]()
        {
            if (!scene)
                return;
            EntityManager &em = scene->GetEntityManager();
            Entity e(entityID, &em);
            if (e.IsValid())
            {
                if (auto *transform = e.GetComponent<TransformComponent>())
                {
                    transform->Transform = oldTransform;
                    scene->MarkDirty(true);
                }
            }
        };
        return entry;
    }

    static EditorUndoEntry MakeCreateEntity(TERef<Scene> scene, const TEString &name = "Entity",
                                            TEFunction<void(EntityID, EntityManager *)> initCallback = nullptr,
                                            TERef<EditorEntityUndoState> *outState = nullptr)
    {
        auto state = CreateRef<EditorEntityUndoState>();
        state->Name = name;
        if (outState)
            *outState = state;

        EditorUndoEntry entry;
        entry.Label = "Create Entity: " + name;
        entry.DoFn = [scene, state, initCallback]()
        {
            if (!scene)
                return;
            if (!state->Snapshot.IsEmpty())
            {
                Entity e = SceneSerializer::DeserializeEntityFromString(scene.get(), state->Snapshot, state->EntityId);
                if (e.IsValid())
                {
                    state->EntityId = e.GetID();
                    scene->MarkDirty(true);
                    return;
                }
            }

            Entity e = scene->CreateEntity(state->Name);
            state->EntityId = e.GetID();
            if (initCallback)
                initCallback(state->EntityId, &scene->GetEntityManager());
            SceneSerializer::SerializeEntityToString(scene.get(), e, state->Snapshot);
            scene->MarkDirty(true);
        };
        entry.UndoFn = [scene, state]()
        {
            if (!scene || state->EntityId == 0)
                return;
            EntityManager &em = scene->GetEntityManager();
            Entity e(state->EntityId, &em);
            if (e.IsValid())
            {
                SceneSerializer::SerializeEntityToString(scene.get(), e, state->Snapshot);
                scene->DestroyEntity(e);
                scene->MarkDirty(true);
            }
        };
        return entry;
    }

    static EditorUndoEntry MakeDestroyEntity(TERef<Scene> scene, Entity entity,
                                             TERef<EditorEntityUndoState> *outState = nullptr)
    {
        auto state = CreateRef<EditorEntityUndoState>();
        if (scene && entity.IsValid())
        {
            state->EntityId = entity.GetID();
            auto *tag = entity.GetComponent<TagComponent>();
            state->Name = tag ? tag->Tag : "Entity";
            SceneSerializer::SerializeEntityToString(scene.get(), entity, state->Snapshot);
        }
        if (outState)
            *outState = state;

        EditorUndoEntry entry;
        entry.Label = "Delete Entity: " + state->Name;
        entry.DoFn = [scene, state]()
        {
            if (!scene || state->EntityId == 0)
                return;
            EntityManager &em = scene->GetEntityManager();
            Entity e(state->EntityId, &em);
            if (e.IsValid())
            {
                SceneSerializer::SerializeEntityToString(scene.get(), e, state->Snapshot);
                scene->DestroyEntity(e);
                scene->MarkDirty(true);
            }
        };
        entry.UndoFn = [scene, state]()
        {
            if (!scene || state->Snapshot.IsEmpty())
                return;
            Entity e = SceneSerializer::DeserializeEntityFromString(scene.get(), state->Snapshot, state->EntityId);
            if (e.IsValid())
            {
                state->EntityId = e.GetID();
                scene->MarkDirty(true);
            }
        };
        return entry;
    }

    static EditorUndoEntry MakeEntityHierarchy(EEntityHierarchyUndoAction action, TERef<Scene> scene,
                                               EntityID entityID, const TEString &name = "Entity",
                                               const TETransform &transform = TETransform(),
                                               TERef<EditorEntityUndoState> *outState = nullptr)
    {
        auto state = CreateRef<EditorEntityUndoState>();
        state->EntityId = entityID;
        state->Name = name;
        state->Transform = transform;
        if (scene && action == EEntityHierarchyUndoAction::Delete && entityID != NullEntity)
        {
            Entity existing(entityID, &scene->GetEntityManager());
            if (existing.IsValid())
            {
                if (auto *tag = existing.GetComponent<TagComponent>())
                    state->Name = tag->Tag;
                if (auto *tc = existing.GetComponent<TransformComponent>())
                    state->Transform = tc->Transform;
                SceneSerializer::SerializeEntityToString(scene.get(), existing, state->Snapshot);
            }
        }
        if (outState)
            *outState = state;

        EditorUndoEntry entry;
        entry.Label = (action == EEntityHierarchyUndoAction::Create) ? ("Create Entity '" + state->Name + "'")
                                                                     : ("Delete Entity '" + state->Name + "'");
        entry.DoFn = [action, scene, state]()
        {
            if (!scene)
                return;
            if (action == EEntityHierarchyUndoAction::Create)
            {
                if (!state->Snapshot.IsEmpty())
                {
                    Entity restored =
                        SceneSerializer::DeserializeEntityFromString(scene.get(), state->Snapshot, state->EntityId);
                    if (restored.IsValid())
                    {
                        state->EntityId = restored.GetID();
                        scene->MarkDirty(true);
                        return;
                    }
                }
                Entity e = scene->CreateEntity(state->Name);
                state->EntityId = e.GetID();
                if (auto *tc = e.GetComponent<TransformComponent>())
                    tc->Transform = state->Transform;
                SceneSerializer::SerializeEntityToString(scene.get(), e, state->Snapshot);
            }
            else
            {
                Entity e(state->EntityId, &scene->GetEntityManager());
                if (e.IsValid())
                {
                    if (auto *tag = e.GetComponent<TagComponent>())
                        state->Name = tag->Tag;
                    if (auto *tc = e.GetComponent<TransformComponent>())
                        state->Transform = tc->Transform;
                    SceneSerializer::SerializeEntityToString(scene.get(), e, state->Snapshot);
                    scene->DestroyEntity(e);
                }
            }
            scene->MarkDirty(true);
        };
        entry.UndoFn = [action, scene, state]()
        {
            if (!scene)
                return;
            if (action == EEntityHierarchyUndoAction::Create)
            {
                Entity e(state->EntityId, &scene->GetEntityManager());
                if (e.IsValid())
                {
                    SceneSerializer::SerializeEntityToString(scene.get(), e, state->Snapshot);
                    scene->DestroyEntity(e);
                }
            }
            else
            {
                if (!state->Snapshot.IsEmpty())
                {
                    Entity restored =
                        SceneSerializer::DeserializeEntityFromString(scene.get(), state->Snapshot, state->EntityId);
                    if (restored.IsValid())
                    {
                        state->EntityId = restored.GetID();
                        scene->MarkDirty(true);
                        return;
                    }
                }
                Entity e = scene->CreateEntity(state->Name);
                state->EntityId = e.GetID();
                if (auto *tc = e.GetComponent<TransformComponent>())
                    tc->Transform = state->Transform;
            }
            scene->MarkDirty(true);
        };
        return entry;
    }

    template <typename T>
    static EditorUndoEntry MakeChangeAssetTexture(TERef<T> asset, AssetHandle oldHandle, AssetHandle newHandle,
                                                  const TEString &assetPath = "")
    {
        EditorUndoEntry entry;
        entry.Label = "Change " + (asset ? asset->GetName() : TEString("Asset")) + " Texture";
        entry.MergeKey = MixKey(0x5445585455524503ull, reinterpret_cast<uintptr_t>(asset.get()));
        entry.DoFn = [asset, newHandle, assetPath]()
        {
            if (asset)
            {
                asset->SetTextureHandle(newHandle);
                if (!assetPath.empty())
                    AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        };
        entry.UndoFn = [asset, oldHandle, assetPath]()
        {
            if (asset)
            {
                asset->SetTextureHandle(oldHandle);
                if (!assetPath.empty())
                    AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        };
        return entry;
    }
};

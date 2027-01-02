#include "PreRequisites.h"
#include "AssetRegistry.hpp"
#include "Editor/DragDrop/DragDropTypes.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/History/EditorUndoActions.hpp"
#include "Layers/EditorLayer.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "EntityManager.hpp"
#include "SpriteComponent.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

// =============================================================================
// Decentralized POD DragDropRules (Replaces 5 Legacy IDragDropHandler Subclasses)
// =============================================================================

static DragDropRule BuildSceneViewportDropRule()
{
    DragDropRule r;
    r.RuleId = "Standard.SceneViewportDrop";
    r.PayloadType = TE_DND_ASSET_PATH;
    r.TargetContext = DragDropTargetContext::Viewport;
    r.Priority = 20;
    r.CanDropCtxFn = [](const void *, const void *payloadPtr) -> bool
    {
        if (!payloadPtr)
            return false;
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        if (!payload.IsType(TE_DND_ASSET_PATH))
            return false;
        const TEString path = payload.AsString();
        return EditorDragDropSystem::ValidateExtension(path, ".teasset") &&
               AssetRegistry::MatchesAssetType(path, "Scene");
    };
    r.TooltipCtxFn = [](const void *, const void *payloadPtr) -> TEString
    {
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        return "Open Scene: " + payload.AsString().GetFilename();
    };
    r.OnDropCtxFn = [](const void *ctxPtr, const void *payloadPtr) -> bool
    {
        if (!ctxPtr || !payloadPtr)
            return false;
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        if (!context.Editor)
            return false;

        const TEString path = payload.AsString();
        TE_CORE_INFO("SceneViewportDropRule: Loading scene from drop '{0}'", path);

        auto loadSceneAction = [editor = context.Editor, path]()
        {
            auto newScene = CreateRef<Scene>();
            SceneSerializer serializer(newScene);
            if (serializer.Deserialize(path))
            {
                newScene->SetName(path.GetStem());
                newScene->SetAssetPath(path);
                editor->SetActiveScene(newScene);
                editor->ClearSelection();
                newScene->RegisterAsSavable();
            }
            else
            {
                TE_CORE_ERROR("SceneViewportDropRule: Failed to deserialize scene '{0}'", path);
            }
        };

        auto activeScene = context.Editor->GetActiveScene();
        if (activeScene && activeScene->IsDirty())
            EditorWorld::RequestSavePromptWithAction(loadSceneAction);
        else
            loadSceneAction();
        return true;
    };
    return r;
}

static DragDropRule BuildSprite2DViewportDropRule()
{
    DragDropRule r;
    r.RuleId = "Standard.Sprite2DViewportDrop";
    r.PayloadType = TE_DND_ASSET_PATH;
    r.TargetContext = DragDropTargetContext::Viewport;
    r.Priority = 10;
    r.CanDropCtxFn = [](const void *, const void *payloadPtr) -> bool
    {
        if (!payloadPtr)
            return false;
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        if (!payload.IsType(TE_DND_ASSET_PATH))
            return false;
        const TEString path = payload.AsString();
        if (path.GetExtension().Equals(".teasset", ESearchCase::IgnoreCase))
            return AssetRegistry::MatchesAssetType(path, "Sprite") ||
                   AssetRegistry::MatchesAssetType(path, "Texture2D");
        return EditorDragDropSystem::ValidateExtension(path, ".png,.jpg,.jpeg,.tga,.bmp");
    };
    r.TooltipCtxFn = [](const void *, const void *payloadPtr) -> TEString
    {
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        return "Spawn Sprite: " + payload.AsString().GetFilename();
    };
    r.OnDropCtxFn = [](const void *ctxPtr, const void *payloadPtr) -> bool
    {
        if (!ctxPtr || !payloadPtr)
            return false;
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        auto scene = context.ActiveScene;
        if (!scene)
            return false;

        const TEString path = payload.AsString();
        TEString entityName = path.GetStem();
        if (entityName.empty())
            entityName = "Sprite";

        Entity entity = scene->CreateEntity(entityName);
        if (!entity.IsValid())
            return false;

        if (auto *sprite = entity.AddComponent<SpriteComponent>())
            sprite->TexturePath = path;

        if (context.Editor && entity.HasComponent<TransformComponent>())
        {
            auto &transform = entity.GetTransform();
            TEVector camPos = context.Editor->GetCameraPosition();
            transform.Position = TEVector(camPos.x, camPos.y, 0.0f);
        }

        if (context.Editor)
            context.Editor->SelectEntity(entity);
        return true;
    };
    return r;
}

static DragDropRule BuildHierarchyReparentDropRule()
{
    DragDropRule r;
    r.RuleId = "Standard.HierarchyReparentDrop";
    r.PayloadType = "*";
    r.TargetContext = DragDropTargetContext::SceneHierarchy;
    r.Priority = 10;
    r.CanDropCtxFn = [](const void *ctxPtr, const void *payloadPtr) -> bool
    {
        if (!ctxPtr || !payloadPtr)
            return false;
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        if (!payload.IsType(TE_DND_ENTITY_ID) && !payload.IsType(TE_DND_ENTITY_LIST))
            return false;

        auto scene = context.ActiveScene;
        if (!scene)
            return false;

        const uint64_t targetEntityId = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(context.TargetUserData));
        if (payload.IsType(TE_DND_ENTITY_ID))
        {
            const uint64_t draggedId = payload.AsEntityID();
            if (draggedId == 0 || draggedId == targetEntityId)
                return false;
            if (targetEntityId != 0 && EditorDragDropSystem::IsDescendantOf(scene, targetEntityId, draggedId))
                return false;
        }
        else if (payload.IsType(TE_DND_ENTITY_LIST))
        {
            auto entityList = payload.AsEntityIDArray();
            for (size_t i = 0; i < entityList.Size(); ++i)
            {
                const uint64_t draggedId = entityList[i];
                if (draggedId == 0 || draggedId == targetEntityId)
                    return false;
                if (targetEntityId != 0 && EditorDragDropSystem::IsDescendantOf(scene, targetEntityId, draggedId))
                    return false;
            }
        }
        return true;
    };
    r.TooltipCtxFn = [](const void *ctxPtr, const void *) -> TEString
    {
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const uint64_t targetEntityId = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(context.TargetUserData));
        return (targetEntityId == 0) ? TEString("Move to Scene Root")
                                     : (TEString("Parent under Entity ") + TEString::FromInt((int)targetEntityId));
    };
    r.OnDropCtxFn = [](const void *ctxPtr, const void *payloadPtr) -> bool
    {
        if (!ctxPtr || !payloadPtr)
            return false;
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        auto scene = context.ActiveScene;
        if (!scene)
            return false;

        EntityManager &em = scene->GetEntityManager();
        const uint64_t targetEntityId = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(context.TargetUserData));
        auto entityList = payload.AsEntityIDArray();
        Entity target = targetEntityId != 0 ? Entity(targetEntityId, &em) : Entity();

        TEArray<EditorUndoEntry> reparentEntries;
        for (size_t i = 0; i < entityList.Size(); ++i)
        {
            const uint64_t draggedId = entityList[i];
            if (!em.IsValid(draggedId) || draggedId == targetEntityId)
                continue;
            EntityID oldParent = NullEntity;
            if (auto *tc = em.GetComponent<TransformComponent>(draggedId))
                oldParent = tc->Parent;
            if (oldParent == targetEntityId)
                continue;
            TEString name;
            if (auto *tag = em.GetComponent<TagComponent>(draggedId))
                name = tag->Tag;
            reparentEntries.Add(
                EditorUndoActions::MakeReparentEntity(scene, draggedId, oldParent, targetEntityId, name));
        }
        if (reparentEntries.Num() == 1)
            EditorWorld::GetUndoHistory().PushAndExecute(TEMove(reparentEntries[0]));
        else if (reparentEntries.Num() > 1)
            EditorWorld::GetUndoHistory().PushAndExecute(EditorUndoActions::MakeBatch(
                "Reparent " + TEString::FromUInt64(reparentEntries.Num()) + " Entities", TEMove(reparentEntries)));
        return true;
    };
    return r;
}

static DragDropRule BuildOSFileImportDropRule()
{
    DragDropRule r;
    r.RuleId = "Standard.OSFileImportDrop";
    r.PayloadType = TE_DND_OS_FILES;
    r.TargetContext = DragDropTargetContext::ContentBrowser;
    r.Priority = 10;
    r.CanDropCtxFn = [](const void *, const void *payloadPtr) -> bool
    {
        if (!payloadPtr)
            return false;
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        return payload.IsType(TE_DND_OS_FILES) && !payload.AsPathArray().IsEmpty();
    };
    r.TooltipCtxFn = [](const void *, const void *payloadPtr) -> TEString
    {
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        return "Import " + TEString::FromInt((int)payload.AsPathArray().Size()) + " file(s)";
    };
    r.OnDropCtxFn = [](const void *ctxPtr, const void *payloadPtr) -> bool
    {
        if (!ctxPtr || !payloadPtr)
            return false;
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        auto paths = payload.AsPathArray();
        if (paths.IsEmpty())
            return false;

        TEString targetFolder = context.TargetUserData ? *TECast<const TEString *>(context.TargetUserData) : TEString();
        if (targetFolder.empty() || !TEFileSystem::Exists(targetFolder))
            targetFolder = "Assets";

        for (size_t i = 0; i < paths.Size(); ++i)
        {
            const TEString &src = paths[i];
            if (!TEFileSystem::Exists(src))
                continue;
            const TEString dest = targetFolder / src.GetFilename();
            TEFileSystem::CopyFile(src, dest, true);
        }
        return true;
    };
    return r;
}

static DragDropRule BuildFolderAssetMoveDropRule()
{
    DragDropRule r;
    r.RuleId = "Standard.FolderAssetMoveDrop";
    r.PayloadType = "*";
    r.TargetContext = DragDropTargetContext::ContentBrowserFolder;
    r.Priority = 15;
    r.CanDropCtxFn = [](const void *ctxPtr, const void *payloadPtr) -> bool
    {
        if (!ctxPtr || !payloadPtr)
            return false;
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        if (!payload.IsType(TE_DND_ASSET_PATH) && !payload.IsType(TE_DND_CONTENT_BROWSER_ITEMS) &&
            !payload.IsType(TE_DND_OS_FILES))
            return false;
        if (!context.TargetUserData)
            return false;

        const TEString &targetFolder = *TECast<const TEString *>(context.TargetUserData);
        if (targetFolder.empty() || !TEFileSystem::Exists(targetFolder) || !TEFileSystem::IsDirectory(targetFolder))
            return false;

        if (payload.IsType(TE_DND_ASSET_PATH))
        {
            const TEString srcPath = payload.AsString();
            if (srcPath.empty() || srcPath == targetFolder)
                return false;
            if (srcPath.GetParentPath() == targetFolder)
                return false;
            if (targetFolder.StartsWith(srcPath))
                return false;
        }
        return true;
    };
    r.TooltipCtxFn = [](const void *ctxPtr, const void *) -> TEString
    {
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const TEString targetFolder =
            context.TargetUserData ? *TECast<const TEString *>(context.TargetUserData) : TEString();
        return "Move into " + targetFolder.GetFilename();
    };
    r.OnDropCtxFn = [](const void *ctxPtr, const void *payloadPtr) -> bool
    {
        if (!ctxPtr || !payloadPtr)
            return false;
        const auto &context = *TECast<const DragDropContext *>(ctxPtr);
        const auto &payload = *TECast<const DragDropPayload *>(payloadPtr);
        if (!context.TargetUserData)
            return false;

        const TEString &targetFolder = *TECast<const TEString *>(context.TargetUserData);
        if (targetFolder.empty() || !TEFileSystem::Exists(targetFolder))
            return false;

        TEArray<TEString> pathsToMove;
        if (payload.IsType(TE_DND_ASSET_PATH))
            pathsToMove.Add(payload.AsString());
        else if (payload.IsType(TE_DND_CONTENT_BROWSER_ITEMS) || payload.IsType(TE_DND_OS_FILES))
            pathsToMove = payload.AsPathArray();

        for (size_t i = 0; i < pathsToMove.Size(); ++i)
        {
            const TEString &src = pathsToMove[i];
            if (!TEFileSystem::Exists(src))
                continue;
            const TEString dest = targetFolder / src.GetFilename();
            if (src == dest)
                continue;

            if (TEFileSystem::IsDirectory(src))
            {
                TEFileSystem::CreateDirectories(dest);
                auto files = TEFileSystem::GetFiles(src, "", true);
                for (const auto &f : files)
                {
                    TEString rel = f.Mid(src.Length());
                    while (rel.StartsWith("/") || rel.StartsWith("\\"))
                        rel = rel.Mid(1);
                    const TEString subDest = dest / rel;
                    TEFileSystem::CreateDirectories(subDest.GetParentPath());
                    TEFileSystem::CopyFile(f, subDest, true);
                }
                TEFileSystem::RemoveAll(src);
            }
            else
            {
                TEFileSystem::CopyFile(src, dest, true);
                TEFileSystem::Remove(src);
            }
        }
        return true;
    };
    return r;
}

TE_API void RegisterStandardDragDropRules()
{
    EditorWorld::RegisterDragDropRule(BuildSceneViewportDropRule());
    EditorWorld::RegisterDragDropRule(BuildSprite2DViewportDropRule());
    EditorWorld::RegisterDragDropRule(BuildHierarchyReparentDropRule());
    EditorWorld::RegisterDragDropRule(BuildOSFileImportDropRule());
    EditorWorld::RegisterDragDropRule(BuildFolderAssetMoveDropRule());
}

TE_REGISTER_DRAG_DROP_RULE(SceneViewportDrop, BuildSceneViewportDropRule)
TE_REGISTER_DRAG_DROP_RULE(Sprite2DViewportDrop, BuildSprite2DViewportDropRule)
TE_REGISTER_DRAG_DROP_RULE(HierarchyReparentDrop, BuildHierarchyReparentDropRule)
TE_REGISTER_DRAG_DROP_RULE(OSFileImportDrop, BuildOSFileImportDropRule)
TE_REGISTER_DRAG_DROP_RULE(FolderAssetMoveDrop, BuildFolderAssetMoveDropRule)

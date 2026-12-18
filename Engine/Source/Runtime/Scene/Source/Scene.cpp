#include "PreRequisites.h"
#include "Scene.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "PhysicsWorld.hpp"
#include "RigidBodyComponent.hpp"
#include "ComponentRegistry.hpp"
#include "MovementComponentBase.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "InputSystem.hpp"
#include "Utils/TEFileSystem.hpp"
#include "ECS/SystemScheduler.hpp"
#include "ECS/ScriptComponent.hpp"

#include "Project/Project.hpp"
#include "EditorSaveManager.hpp"
#include "EditorUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "SweepLine2DComponent.hpp"
#include "RigidBody2DComponent.hpp"
#include "UIWidget.hpp"
#include "Renderer2D.hpp"
#include "PlayerCameraComponent.hpp"
#include "GameplayUtils.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"

void Scene::MarkDirty(bool dirty)
{
    Asset::MarkDirty(dirty);
    try
    {
        EditorSaveManager::RegisterSavable(shared_from_this());
    }
    catch (...)
    {
    }
}

bool Scene::Save()
{
    TEString path = GetAssetPath();
    if (path.empty())
    {
        // New / Untitled scene -> Prompt in-engine visual file browser dialog
        EditorUtils::OpenFileBrowser("Save Scene As", "Save", GetName(), ".tescene", true,
                                     [self = shared_from_this()](const TEString &chosenPath)
                                     {
                                         self->SetAssetPath(chosenPath);
                                         self->SetName(chosenPath.GetStem());
                                         SceneSerializer serializer(self);
                                         if (serializer.Serialize(chosenPath))
                                         {
                                             self->MarkDirty(false);
                                             EditorSaveManager::RegisterSavable(self);
                                             TE_CORE_INFO("Scene saved to: {0}", chosenPath);

                                             if (Project::GetActive())
                                             {
                                                 TEString projDir = Project::GetProjectDirectory();
                                                 TEString relPath = chosenPath;
                                                 if (!projDir.empty() && chosenPath.StartsWith(projDir))
                                                 {
                                                     relPath = chosenPath.Mid(projDir.Length());
                                                     while (relPath.StartsWith("/") || relPath.StartsWith("\\"))
                                                     {
                                                         relPath = relPath.Mid(1);
                                                     }
                                                 }
                                                 Project::GetActiveConfig().StartScene = relPath;
                                                 TEString projFile =
                                                     projDir / (Project::GetActiveConfig().Name + ".teproj");
                                                 Project::SaveActive(projFile);
                                             }
                                         }
                                         else
                                         {
                                             TE_CORE_ERROR("Failed to serialize scene to: {0}", chosenPath);
                                         }
                                     });
        return true;
    }
    else
    {
        // Loaded scene -> Save in-place
        SceneSerializer serializer(shared_from_this());
        if (serializer.Serialize(path))
        {
            MarkDirty(false);
            TE_CORE_INFO("Scene saved in-place to: {0}", path);
            return true;
        }
        else
        {
            TE_CORE_ERROR("Failed to serialize scene in-place to: {0}", path);
            return false;
        }
    }
}

Scene::Scene() : m_Name("Untitled Scene"), m_Handle(0)
{
    SetIcon("Resources/Editor/Icons/Assets/Core/SceneIcon.png", {64.0f, 64.0f}, ".tescene");
    for (const auto &pair : ComponentRegistry::Get().GetComponents())
    {
        auto factory = pair.second.Factory;
        m_EntityManager.RegisterComponentFactory(pair.first, [this, factory](EntityID id) -> TComponent *
                                                 { return factory(&this->m_EntityManager, id); });
    }
}

Scene::Scene(const TEString &name) : m_Name(name), m_Handle(0)
{
    SetIcon("Resources/Editor/Icons/Assets/Core/SceneIcon.png", {64.0f, 64.0f}, ".tescene");
    for (const auto &pair : ComponentRegistry::Get().GetComponents())
    {
        auto factory = pair.second.Factory;
        m_EntityManager.RegisterComponentFactory(pair.first, [this, factory](EntityID id) -> TComponent *
                                                 { return factory(&this->m_EntityManager, id); });
    }
}

Entity Scene::CreateEntity(const TEString &name)
{
    Entity entity = m_EntityManager.CreateEntityWith<TagComponent, TransformComponent>();

    auto *tag = entity.GetComponent<TagComponent>();
    if (tag)
    {
        tag->Tag = name;
    }

    MarkDirty(true);
    return entity;
}

Entity Scene::CreateEntityWithID(EntityID id, const TEString &name)
{
    Entity entity = m_EntityManager.CreateEntityWithID(id);
    auto *tag = m_EntityManager.AddComponent<TagComponent>(entity.GetID());
    if (tag)
    {
        tag->Tag = name.IsEmpty() ? "Entity" : name;
    }
    m_EntityManager.AddComponent<TransformComponent>(entity.GetID());

    MarkDirty(true);
    return entity;
}

void Scene::DestroyEntity(Entity entity)
{
    m_EntityManager.DestroyEntity(entity);
    MarkDirty(true);
}

void Scene::SetParent(Entity child, Entity parent)
{
    MarkDirty(true);
    auto *childTransform = m_EntityManager.GetComponent<TransformComponent>(child);
    if (!childTransform)
        return;

    // Remove from old parent
    if (childTransform->Parent != 0)
    {
        auto *oldParentTransform = m_EntityManager.GetComponent<TransformComponent>(Entity(childTransform->Parent));
        if (oldParentTransform)
        {
            auto &children = oldParentTransform->Children;
            for (size_t i = 0; i < children.Num(); ++i)
            {
                if (children[i] == child.GetID())
                {
                    children.RemoveAt(i);
                    break;
                }
            }
        }
    }

    childTransform->Parent = parent.GetID();

    // Add to new parent
    if (parent.GetID() != 0)
    {
        auto *parentTransform = m_EntityManager.GetComponent<TransformComponent>(parent);
        if (parentTransform)
        {
            parentTransform->Children.Add(child.GetID());
        }
    }
}

void Scene::ReorderChild(Entity parent, Entity child, size_t newIndex)
{
    if (!parent.IsValid())
        return;
    auto *parentTc = m_EntityManager.GetComponent<TransformComponent>(parent);
    if (!parentTc)
        return;

    auto &children = parentTc->Children;
    int currentIndex = -1;
    for (size_t i = 0; i < children.Num(); ++i)
    {
        if (children[i] == child.GetID())
        {
            currentIndex = (int)i;
            break;
        }
    }
    if (currentIndex == -1)
        return;

    EntityID childId = child.GetID();
    children.RemoveAt((size_t)currentIndex);
    if (newIndex >= children.Num())
    {
        children.Add(childId);
    }
    else
    {
        children.Insert(newIndex, childId);
    }
    MarkDirty(true);
}

void Scene::ReorderEntity(Entity entityToMove, Entity targetEntity, bool insertAfter)
{
    if (!entityToMove.IsValid() || !targetEntity.IsValid() || entityToMove == targetEntity)
        return;

    auto *moveTc = m_EntityManager.GetComponent<TransformComponent>(entityToMove);
    auto *targetTc = m_EntityManager.GetComponent<TransformComponent>(targetEntity);
    if (!moveTc || !targetTc)
        return;

    // Both entities are children of the same parent
    if (moveTc->Parent == targetTc->Parent && moveTc->Parent != 0)
    {
        Entity parent(moveTc->Parent, &m_EntityManager);
        auto *parentTc = m_EntityManager.GetComponent<TransformComponent>(parent);
        if (parentTc)
        {
            int targetIdx = -1;
            for (size_t i = 0; i < parentTc->Children.Num(); ++i)
            {
                if (parentTc->Children[i] == targetEntity.GetID())
                {
                    targetIdx = (int)i;
                    break;
                }
            }
            if (targetIdx != -1)
            {
                size_t destIdx = insertAfter ? (size_t)(targetIdx + 1) : (size_t)targetIdx;
                ReorderChild(parent, entityToMove, destIdx);
            }
        }
    }
    else if (moveTc->Parent != targetTc->Parent)
    {
        // Reparent first to match target's parent
        Entity targetParent = targetTc->Parent != 0 ? Entity(targetTc->Parent, &m_EntityManager) : Entity();
        SetParent(entityToMove, targetParent);

        if (targetParent.IsValid())
        {
            auto *parentTc = m_EntityManager.GetComponent<TransformComponent>(targetParent);
            if (parentTc)
            {
                int targetIdx = -1;
                for (size_t i = 0; i < parentTc->Children.Num(); ++i)
                {
                    if (parentTc->Children[i] == targetEntity.GetID())
                    {
                        targetIdx = (int)i;
                        break;
                    }
                }
                if (targetIdx != -1)
                {
                    size_t destIdx = insertAfter ? (size_t)(targetIdx + 1) : (size_t)targetIdx;
                    ReorderChild(targetParent, entityToMove, destIdx);
                }
            }
        }
    }
    MarkDirty(true);
}

void Scene::OnContentBrowserCreate(const TEString &path)
{
    TEString baseName = "NewScene";
    TEString finalPath = path / (baseName + ".tescene");
    int counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".tescene");
    }

    auto newScene = CreateRef<Scene>();
    SceneSerializer serializer(newScene);
    if (serializer.Serialize(finalPath))
    {
        TE_CORE_INFO("Created New Scene at {0}", finalPath);
    }
}

class ComponentRegistry &Scene::GetGlobalComponentRegistry() { return ComponentRegistry::Get(); }

void Scene::OnRuntimeStart()
{
    m_IsRuntimeRunning = true;
    m_PhysicsWorld = CreateRef<PhysicsWorld>();

    const auto &aliveEntities = m_EntityManager.GetAliveEntities();
    for (EntityID id : aliveEntities)
    {
        Entity entity(id, &m_EntityManager);
        auto *transform = entity.GetComponent<TransformComponent>();
        auto *rb = entity.GetComponent<RigidBodyComponent>();
        if (transform && rb)
        {
            rb->Body.m_VeloxEntityID = static_cast<uint32_t>(id);
            rb->Body.Position = {transform->Transform.Position.x, transform->Transform.Position.y};
            m_PhysicsWorld->AddBody(&rb->Body);
        }

        auto *rb2d = entity.GetComponent<RigidBody2DComponent>();
        if (transform && rb2d)
        {
            rb2d->SyncToPhysics(m_PhysicsWorld.get());
            m_PhysicsWorld->AddBody(&rb2d->GetInternalBody());
        }

        // Initialize and dispatch ready to component scripts
        auto comps = m_EntityManager.GetAllComponents(id);
        for (auto *comp : comps)
        {
            if (comp)
            {
                comp->InitScripts(id, shared_from_this());
                comp->DispatchScriptReady();
            }
        }
    }

    // 1. Run Embedded Scene Script (if scene has an embedded script)
    if (HasEmbeddedScript())
    {
        TScriptAsset tempScript(m_EmbeddedScriptSource);
        if (tempScript.ASTValid)
        {
            TScriptInstance sceneScriptInst;
            sceneScriptInst.Interpreter.LoadProgram(tempScript.CachedAST);
            sceneScriptInst.Interpreter.BindEntity(0, shared_from_this());
            sceneScriptInst.DispatchReady();
        }
    }
    else
    {
        // 2. Fallback: Auto-detect and run matching Scene Script (<SceneName>.tscript) if present on disk
        TEString scenePath = GetAssetPath();
        if (!scenePath.IsEmpty())
        {
            int dotIdx = scenePath.FindLast(".");
            TEString tscriptPath = (dotIdx != -1 ? scenePath.Left(dotIdx) : scenePath) + ".tscript";
            if (TEFileSystem::Exists(tscriptPath))
            {
                AssetHandle handle = AssetManager::LoadAsset(tscriptPath);
                auto scriptAsset = AssetManager::GetAsset<TScriptAsset>(handle);
                if (scriptAsset)
                {
                    if (!scriptAsset->ASTValid)
                        scriptAsset->Recompile();
                    if (scriptAsset->ASTValid)
                    {
                        TScriptInstance sceneScriptInst;
                        sceneScriptInst.ScriptHandle = scriptAsset->GetHandle();
                        sceneScriptInst.Interpreter.LoadProgram(scriptAsset->CachedAST);
                        sceneScriptInst.Interpreter.BindEntity(0, shared_from_this());
                        sceneScriptInst.DispatchReady();
                    }
                }
            }
        }
    }
}

void Scene::OnRuntimeStop()
{
    m_IsRuntimeRunning = false;
    const auto &aliveEntities = m_EntityManager.GetAliveEntities();
    for (EntityID id : aliveEntities)
    {
        auto comps = m_EntityManager.GetAllComponents(id);
        for (auto *comp : comps)
        {
            if (comp)
            {
                comp->DispatchScriptDestroy();
            }
        }
    }

    UIWidget::ClearViewportWidgets();
    m_PhysicsWorld.reset();
}

void Scene::OnUpdateRuntime(float dt)
{
    const auto &aliveEntities = m_EntityManager.GetAliveEntities();

    // 1. PrePhysics Phase
    SystemScheduler::Execute(ESystemPhase::PrePhysics, m_EntityManager, dt);

    if (m_PhysicsWorld)
    {
        for (EntityID id : aliveEntities)
        {
            Entity entity(id, &m_EntityManager);
            auto *rb2d = entity.GetComponent<RigidBody2DComponent>();
            if (rb2d && rb2d->GetRigidBodyType() == ERigidBodyType2D::Kinematic)
            {
                rb2d->SyncToPhysics(m_PhysicsWorld.get());
            }
        }

        m_PhysicsWorld->Step(dt);

        // 2. PostPhysics Phase
        for (EntityID id : aliveEntities)
        {
            Entity entity(id, &m_EntityManager);
            auto *rb2d = entity.GetComponent<RigidBody2DComponent>();
            if (rb2d && rb2d->GetRigidBodyType() == ERigidBodyType2D::Dynamic)
            {
                rb2d->SyncFromPhysics(m_PhysicsWorld.get());
            }

            auto *sweep = entity.GetComponent<SweepLine2DComponent>();
            if (sweep)
            {
                sweep->PerformSweep(this);
            }
        }
    }

    SystemScheduler::Execute(ESystemPhase::PostPhysics, m_EntityManager, dt);

    // 3. Viewport UI Widgets
    UIWidget::UpdateViewportWidgets(dt);

    // 4. Logic Phase (Systems)
    SystemScheduler::Execute(ESystemPhase::Logic, m_EntityManager, dt);

    // Dispatch component ticks and script updates
    for (EntityID id : aliveEntities)
    {
        auto comps = m_EntityManager.GetAllComponents(id);
        for (auto *comp : comps)
        {
            if (comp)
            {
                comp->Tick(dt);
                comp->DispatchScriptUpdate(dt);
            }
        }
    }

    // Tick matching Scene Script if present
    TEString scenePath = GetAssetPath();
    if (!scenePath.IsEmpty())
    {
        int dotIdx = scenePath.FindLast(".");
        TEString tscriptPath = (dotIdx != -1 ? scenePath.Left(dotIdx) : scenePath) + ".tscript";
        if (TEFileSystem::Exists(tscriptPath))
        {
            AssetHandle handle = AssetManager::LoadAsset(tscriptPath);
            auto scriptAsset = AssetManager::GetAsset<TScriptAsset>(handle);
            if (scriptAsset && scriptAsset->ASTValid)
            {
                TScriptInstance sceneScriptInst;
                sceneScriptInst.ScriptHandle = scriptAsset->GetHandle();
                sceneScriptInst.Interpreter.LoadProgram(scriptAsset->CachedAST);
                sceneScriptInst.Interpreter.BindEntity(0, shared_from_this());
                sceneScriptInst.DispatchUpdate(dt);
            }
        }
    }
}

void Scene::OnRenderRuntime(Renderer2D *renderer, uint32_t viewportWidth, uint32_t viewportHeight)
{
    if (!renderer)
        return;

    // 1. Resolve View-Projection Matrix from Primary Camera or Center-Origin Fallback
    TEMatrix4 viewProjection(1.0f);
    bool foundCamera = false;

    const auto &aliveEntities = m_EntityManager.GetAliveEntities();
    for (EntityID id : aliveEntities)
    {
        Entity entity(id, &m_EntityManager);
        auto *cam = entity.GetComponent<PlayerCameraComponent>();
        if (cam)
        {
            auto *tc = entity.GetComponent<TransformComponent>();
            TEVector worldPos(0.0f, 0.0f, 0.0f);
            if (tc)
            {
                worldPos = tc->Transform.Position;
            }

            float aspect = (viewportHeight > 0) ? (static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight)) : (16.0f / 9.0f);
            TEMatrix4 proj = cam->CalculateProjection(aspect);
            TEMatrix4 view = cam->CalculateView(worldPos);
            viewProjection = proj * view;
            foundCamera = true;
            break;
        }
    }

    if (!foundCamera)
    {
        for (EntityID id : aliveEntities)
        {
            Entity entity(id, &m_EntityManager);
            auto *tag = entity.GetComponent<TagComponent>();
            auto *tc = entity.GetComponent<TransformComponent>();
            if (tag && tc && tag->Tag.Contains("Camera", ESearchCase::IgnoreCase))
            {
                float orthoSize = 5.0f;
                float aspect = (viewportHeight > 0) ? (static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight)) : (16.0f / 9.0f);
                float halfWidth = orthoSize * aspect;
                float halfHeight = orthoSize;

                TEMatrix4 proj = TEMatrix4::Ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, -1000.0f, 1000.0f);
                TEMatrix4 view = TEMatrix4::Translate(TEMatrix4(1.0f), TEVector(-tc->Transform.Position.x, -tc->Transform.Position.y, 0.0f));
                viewProjection = proj * view;
                foundCamera = true;
                break;
            }
        }
    }

    if (!foundCamera)
    {
        // Default 2D pixel-space orthographic projection (centered at origin)
        float halfW = static_cast<float>(viewportWidth > 0 ? viewportWidth : 1280) * 0.5f;
        float halfH = static_cast<float>(viewportHeight > 0 ? viewportHeight : 720) * 0.5f;
        viewProjection = TEMatrix4::Ortho(-halfW, halfW, -halfH, halfH, -1.0f, 1.0f);
    }

    // 2. Begin 2D Batch Render Pass
    renderer->BeginFrame(viewProjection);

    // 3. Render all alive entities with renderable components
    for (EntityID id : aliveEntities)
    {
        Entity entity(id, &m_EntityManager);
        auto *tc = entity.GetComponent<TransformComponent>();
        TEMatrix4 worldTransform(1.0f);
        if (tc)
        {
            worldTransform = GameplayUtils::ResolveWorldTransform(m_EntityManager, entity, tc);
        }

        auto comps = m_EntityManager.GetAllComponents(id);
        for (auto *comp : comps)
        {
            if (comp)
            {
                comp->OnRender(renderer, worldTransform, nullptr);
            }
        }
    }

    // 4. End and Flush 2D Batch
    renderer->EndFrame();
    renderer->Flush();
}

TERef<Scene> Scene::Copy(TERef<Scene> other)
{
    if (!other)
        return nullptr;

    auto newScene = CreateRef<Scene>(other->GetName());
    newScene->SetHandle(other->GetHandle());
    newScene->SetAssetPath(other->GetAssetPath());

    // In-memory string serialization - Zero disk writes / No temp files
    SceneSerializer serializer(other);
    TEString sceneData;
    if (serializer.SerializeToString(sceneData))
    {
        SceneSerializer deserializer(newScene);
        deserializer.DeserializeFromString(sceneData);
    }

    newScene->MarkDirty(false);
    return newScene;
}

TE_REGISTER_ASSET(Scene);

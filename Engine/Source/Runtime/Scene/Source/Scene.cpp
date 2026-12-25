#include "PreRequisites.h"
#include "Scene.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "PhysicsWorld.hpp"
#include "ComponentRegistry.hpp"
#include "MovementComponentBase.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "InputSystem.hpp"
#include "Utils/TEFileSystem.hpp"
#include "ECS/SystemScheduler.hpp"
#include "ECS/ScriptComponent.hpp"
#include "Time/Instrumentor.hpp"
#include "NetworkManager.hpp"

#include "Project/Project.hpp"
#include "EditorSaveManager.hpp"
#include "EditorUtils.hpp"
#include "SweepLine2DComponent.hpp"
#include "RigidBody2DComponent.hpp"
#include "StaticBody2DComponent.hpp"
#include "CharacterBody2DComponent.hpp"
#include "Area2DComponent.hpp"
#include "UIWidget.hpp"
#include "UIWidgetComponent.hpp"
#include "Renderer2D.hpp"
#include "PlayerCameraComponent.hpp"
#include "AmbientLightComponent.hpp"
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
        EditorUtils::OpenFileBrowser("Save Scene As", "Save", GetName(), ".teasset", true,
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
    SetIcon("Resources/Editor/Icons/Assets/Core/SceneIcon.png", {64.0f, 64.0f}, ".teasset");
    for (const auto &pair : ComponentRegistry::Get().GetComponents())
    {
        auto factory = pair.second.Factory;
        m_EntityManager.RegisterComponentFactory(pair.first, [this, factory](EntityID id) -> TComponent *
                                                 { return factory(&this->m_EntityManager, id); });
    }
}

Scene::Scene(const TEString &name) : m_Name(name), m_Handle(0)
{
    SetIcon("Resources/Editor/Icons/Assets/Core/SceneIcon.png", {64.0f, 64.0f}, ".teasset");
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
    TEString finalPath = path / (baseName + ".teasset");
    int counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    auto newScene = CreateRef<Scene>();
    SceneSerializer serializer(newScene);
    if (serializer.Serialize(finalPath))
    {
        TE_CORE_INFO("Created New Scene at {0}", finalPath);
    }
}

ComponentRegistry &ComponentRegistry::Get()
{
    static ComponentRegistry instance;
    return instance;
}

class ComponentRegistry &Scene::GetGlobalComponentRegistry() { return ComponentRegistry::Get(); }

void Scene::OnRuntimeStart()
{
    m_IsRuntimeRunning = true;
    m_PhysicsWorld = CreateRef<PhysicsWorld>();
    m_SceneScriptInstance.reset();
    UIWidget::ClearViewportWidgets();

    const auto &aliveEntities = m_EntityManager.GetAliveEntities();
    for (EntityID id : aliveEntities)
    {
        Entity entity(id, &m_EntityManager);
        auto *transform = entity.GetComponent<TransformComponent>();

        // Ensure enabled StaticBody2D entities always have a static RigidBody2D registered
        auto *staticBody = entity.GetComponent<StaticBody2DComponent>();
        if (staticBody && staticBody->Enabled)
        {
            auto *rb2d = entity.GetComponent<RigidBody2DComponent>();
            if (!rb2d)
            {
                rb2d = entity.AddComponent<RigidBody2DComponent>();
            }
            if (rb2d)
            {
                rb2d->SetRigidBodyType(ERigidBodyType2D::Static);
                rb2d->Mass = 0.0f;
            }
        }

        auto *rb2d = entity.GetComponent<RigidBody2DComponent>();
        if (transform && rb2d)
        {
            rb2d->SyncToPhysics(m_PhysicsWorld.get());
            m_PhysicsWorld->AddBody(&rb2d->GetInternalBody());
        }

        auto *uiWidgetComp = entity.GetComponent<UIWidgetComponent>();
        if (uiWidgetComp && uiWidgetComp->Visible)
        {
            if (!uiWidgetComp->GetWidget() && !uiWidgetComp->UIAssetPath.IsEmpty())
            {
                uiWidgetComp->LoadFromUIAsset(uiWidgetComp->UIAssetPath);
            }
            if (auto widget = uiWidgetComp->GetWidget())
            {
                widget->AddToViewport();
            }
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

    // 1. Cache and run Embedded Scene Script (if scene has an embedded script)
    if (HasEmbeddedScript())
    {
        TScriptAsset tempScript(m_EmbeddedScriptSource);
        if (tempScript.ASTValid)
        {
            m_SceneScriptInstance = CreateScope<TScriptInstance>();
            m_SceneScriptInstance->Interpreter.LoadProgram(tempScript.CachedAST);
            m_SceneScriptInstance->Interpreter.BindEntity(0, shared_from_this());
            m_SceneScriptInstance->DispatchReady();
        }
    }
    else
    {
        // 2. Fallback: Auto-detect, cache, and run matching Scene Script (<SceneName>.teasset) once
        TEString scenePath = GetAssetPath();
        if (!scenePath.IsEmpty())
        {
            int dotIdx = scenePath.FindLast(".");
            TEString tscriptPath = (dotIdx != -1 ? scenePath.Left(dotIdx) : scenePath) + ".teasset";
            if (TEFileSystem::Exists(tscriptPath) &&
                AssetManager::ParseTeAssetLine1Type(tscriptPath).Equals("TScript", ESearchCase::IgnoreCase))
            {
                AssetHandle handle = AssetManager::LoadAsset(tscriptPath);
                auto scriptAsset = AssetManager::GetAsset<TScriptAsset>(handle);
                if (scriptAsset)
                {
                    if (!scriptAsset->ASTValid)
                        scriptAsset->Recompile();
                    if (scriptAsset->ASTValid)
                    {
                        m_SceneScriptInstance = CreateScope<TScriptInstance>();
                        m_SceneScriptInstance->ScriptHandle = scriptAsset->GetHandle();
                        m_SceneScriptInstance->Interpreter.LoadProgram(scriptAsset->CachedAST);
                        m_SceneScriptInstance->Interpreter.BindEntity(0, shared_from_this());
                        m_SceneScriptInstance->DispatchReady();
                    }
                }
            }
        }
    }

    // Configure deterministic 60 Hz fixed-timestep driver via Ticker
    constexpr float kFixedDeltaTime = 1.0f / 60.0f;
    m_FixedTicker = Ticker(
        [this](float &fixedDt, float)
        {
            const auto &entities = m_EntityManager.GetAliveEntities();

            if (m_PhysicsWorld)
            {
                // Sync kinematic bodies -> Velox
                for (EntityID id : entities)
                {
                    Entity entity(id, &m_EntityManager);
                    auto *rb2d = entity.GetComponent<RigidBody2DComponent>();
                    if (rb2d && rb2d->GetRigidBodyType() == ERigidBodyType2D::Kinematic)
                    {
                        rb2d->SyncToPhysics(m_PhysicsWorld.get());
                    }
                }

                // Step Velox simulation at deterministic fixed timestep
                m_PhysicsWorld->Step(fixedDt);

                // Sync dynamic bodies (Pos + Rot) <- Velox, resolve CharacterBody2D & Area2D overlaps
                for (EntityID id : entities)
                {
                    Entity entity(id, &m_EntityManager);
                    auto *rb2d = entity.GetComponent<RigidBody2DComponent>();
                    if (rb2d && rb2d->GetRigidBodyType() == ERigidBodyType2D::Dynamic)
                    {
                        rb2d->SyncFromPhysics(m_PhysicsWorld.get());
                    }

                    auto *charBody = entity.GetComponent<CharacterBody2DComponent>();
                    if (charBody)
                    {
                        charBody->MoveAndSlide(fixedDt, m_PhysicsWorld.get());
                    }

                    auto *area = entity.GetComponent<Area2DComponent>();
                    if (area && area->MonitoringEnabled)
                    {
                        TEMatrix4 worldMat = GameplayUtils::ResolveWorldTransform(m_EntityManager, entity, area);
                        area->OnUpdateShape(worldMat);
                        TEVector2 center = {worldMat[3].x, worldMat[3].y};
                        TEVector2 halfExtents = {area->Size.x * 0.5f, area->Size.y * 0.5f};
                        TEArray<uint64_t> rawOverlaps = m_PhysicsWorld->OverlapBox(center, halfExtents, id);
                        TEArray<EntityID> overlaps;
                        overlaps.Reserve(rawOverlaps.Num());
                        for (size_t i = 0; i < rawOverlaps.Num(); ++i)
                        {
                            overlaps.Add(static_cast<EntityID>(rawOverlaps[i]));
                        }
                        area->UpdateOverlaps(overlaps);
                    }
                }
            }

            if (m_NetworkManager)
            {
                m_NetworkManager->OnFixedTick(fixedDt);
            }

            TickerManager::Get().TickPhase(ETickPhase::FixedPhysics, fixedDt);
        },
        kFixedDeltaTime, ETickMode::FixedStep);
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

    if (m_SceneScriptInstance)
    {
        m_SceneScriptInstance->DispatchDestroy();
        m_SceneScriptInstance.reset();
    }

    m_FixedTicker.Reset();
    UIWidget::ClearViewportWidgets();
    m_PhysicsWorld.reset();
}

void Scene::OnUpdateRuntime(float dt)
{
    TE_PROFILE_CATEGORY("ECS", "Scene::OnUpdateRuntime");
    const auto &aliveEntities = m_EntityManager.GetAliveEntities();
    Instrumentor::Get().RecordEntityCount(TECast<uint32>(aliveEntities.size()));

    // 1. Input Phase
    {
        TE_PROFILE_CATEGORY("ECS", "Phase::Input");
        InputSystem::Get().Update(dt);
        TickerManager::Get().TickPhase(ETickPhase::Input, dt);
    }

    // 2. PrePhysics Phase
    {
        TE_PROFILE_CATEGORY("ECS", "Phase::PrePhysics");
        SystemScheduler::Execute(ESystemPhase::PrePhysics, m_EntityManager, dt);
        TickerManager::Get().TickPhase(ETickPhase::PrePhysics, dt);
    }

    // 3. FixedPhysics Phase (60 Hz deterministic Ticker accumulator)
    {
        TE_PROFILE_CATEGORY("Physics", "Phase::FixedPhysics");
        m_FixedTicker.UpdateFixed(dt, 8);
    }

    // 4. PostPhysics Phase
    {
        TE_PROFILE_CATEGORY("ECS", "Phase::PostPhysics");
        if (m_PhysicsWorld)
        {
            for (EntityID id : aliveEntities)
            {
                Entity entity(id, &m_EntityManager);
                auto *sweep = entity.GetComponent<SweepLine2DComponent>();
                if (sweep)
                {
                    sweep->PerformSweep(this);
                }
            }
        }
        SystemScheduler::Execute(ESystemPhase::PostPhysics, m_EntityManager, dt);
        TickerManager::Get().TickPhase(ETickPhase::PostPhysics, dt);
    }

    // 5. Logic Phase (Single authoritative path via Ticker-backed SystemScheduler)
    {
        TE_PROFILE_CATEGORY("ECS", "Phase::Logic");
        SystemScheduler::Execute(ESystemPhase::Logic, m_EntityManager, dt);
        TickerManager::Get().TickPhase(ETickPhase::Logic, dt);
    }

    // 6. PostLogic Phase (Cached Scene Script & Viewport UI Widgets)
    {
        TE_PROFILE_CATEGORY("Script", "Phase::PostLogic");
        if (m_SceneScriptInstance)
        {
            m_SceneScriptInstance->DispatchUpdate(dt);
        }
        UIWidget::UpdateViewportWidgets(dt);
        TickerManager::Get().TickPhase(ETickPhase::PostLogic, dt);
    }
}

void Scene::OnRenderRuntime(Renderer2D *renderer, uint32_t viewportWidth, uint32_t viewportHeight)
{
    TE_PROFILE_CATEGORY("Render", "Scene::OnRenderRuntime");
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

            float aspect = (viewportHeight > 0)
                               ? (static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight))
                               : (16.0f / 9.0f);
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
                float aspect = (viewportHeight > 0)
                                   ? (static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight))
                                   : (16.0f / 9.0f);
                float halfWidth = orthoSize * aspect;
                float halfHeight = orthoSize;

                TEMatrix4 proj = TEMatrix4::Ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, -1000.0f, 1000.0f);
                TEMatrix4 view = TEMatrix4::Translate(
                    TEMatrix4(1.0f), TEVector(-tc->Transform.Position.x, -tc->Transform.Position.y, 0.0f));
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

    // 3. Apply scene ambient light if present, then render all alive entities
    for (EntityID id : aliveEntities)
    {
        Entity entity(id, &m_EntityManager);
        if (auto *amb = entity.GetComponent<AmbientLightComponent>())
        {
            renderer->SetAmbientGradient(amb->SkyColor, amb->HorizonColor, amb->GroundColor, amb->Intensity,
                                         amb->HorizonHeight, amb->HorizonSpread);
            break;
        }
    }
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

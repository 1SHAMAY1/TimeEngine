#include "PreRequisites.h"
#include "Scene.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "PhysicsWorld.hpp"
#include "ComponentRegistry.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "InputRouting.hpp"
#include "Utils/TEFileSystem.hpp"
#include "ECS/Query.hpp"
#include "ECS/SystemScheduler.hpp"
#include "ECS/ScriptComponent.hpp"
#include "Time/Instrumentor.hpp"
#include "NetworkManager.hpp"

#include "Project/Project.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "SweepLine2DComponent.hpp"
#include "RigidBody2DComponent.hpp"
#include "StaticBody2DComponent.hpp"
#include "CharacterBody2DComponent.hpp"
#include "Area2DComponent.hpp"
#include "UIWidgetComponent.hpp"
#include "UI/UISystems.hpp"
#include "Renderer2D.hpp"
#include "PlayerCameraComponent.hpp"
#include "AmbientLightComponent.hpp"
#include "AudioListenerComponent.hpp"
#include "AudioSource2DComponent.hpp"
#include "GameplayUtils.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"

void Scene::RegisterAsSavable()
{
    try
    {
        TEWeakRef<Scene> weakSelf = weak_from_this();
        if (weakSelf.expired())
            return;
        EditorSavableComponent sav;
        sav.Id = "ActiveScene";
        sav.DisplayName = GetDisplayName();
        sav.Type = "Scene";
        sav.Path = m_AssetPath;
        sav.Dirty = m_IsDirty;
        sav.IsDirtyFn = [weakSelf]() -> bool
        {
            if (auto s = weakSelf.lock())
                return s->IsDirty();
            return false;
        };
        sav.SetDirtyFn = [weakSelf](bool d)
        {
            if (auto s = weakSelf.lock())
                s->m_IsDirty = d;
        };
        sav.SaveFn = [weakSelf]() -> bool
        {
            if (auto s = weakSelf.lock())
                return s->Save();
            return false;
        };
        EditorWorld::RegisterSavable(sav);
    }
    catch (...)
    {
    }
}

void Scene::MarkDirty(bool dirty)
{
    if (m_IsDirty == dirty)
        return;
    m_IsDirty = dirty;
    if (!dirty)
        return;
    RegisterAsSavable();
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
                                             self->RegisterAsSavable();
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
    m_SystemScheduler.CopyFromGlobalRegistry();
}

Scene::Scene(const TEString &name) : m_Name(name), m_Handle(0)
{
    m_SystemScheduler.CopyFromGlobalRegistry();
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
    TETransformHierarchyUnlinkChild(m_EntityManager, entity.GetID());
    m_EntityManager.DestroyEntity(entity);
    MarkDirty(true);
}

void Scene::SetParent(Entity child, Entity parent)
{
    MarkDirty(true);
    TETransformHierarchyLinkChild(m_EntityManager, parent.GetID(), child.GetID());
}

void Scene::ReorderChild(Entity parent, Entity child, size_t newIndex)
{
    if (!parent.IsValid())
        return;
    TETransformHierarchyReorderChild(m_EntityManager, parent.GetID(), child.GetID(), newIndex);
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

    auto findChildIndex = [&](EntityID parentID, EntityID needle) -> int32
    {
        TEArray<EntityID> children;
        TETransformHierarchyCollectChildren(m_EntityManager, parentID, children);
        for (size_t i = 0; i < children.Num(); ++i)
        {
            if (children[i] == needle)
                return TECast<int32>(i);
        }
        return -1;
    };

    // Both entities are children of the same parent
    if (moveTc->Parent == targetTc->Parent && moveTc->Parent != 0)
    {
        Entity parent(moveTc->Parent, &m_EntityManager);
        int32 targetIdx = findChildIndex(parent.GetID(), targetEntity.GetID());
        if (targetIdx != -1)
        {
            size_t destIdx = insertAfter ? TECast<size_t>(targetIdx + 1) : TECast<size_t>(targetIdx);
            ReorderChild(parent, entityToMove, destIdx);
        }
    }
    else if (moveTc->Parent != targetTc->Parent)
    {
        // Reparent first to match target's parent
        Entity targetParent = targetTc->Parent != 0 ? Entity(targetTc->Parent, &m_EntityManager) : Entity();
        SetParent(entityToMove, targetParent);

        if (targetParent.IsValid())
        {
            int32 targetIdx = findChildIndex(targetParent.GetID(), targetEntity.GetID());
            if (targetIdx != -1)
            {
                size_t destIdx = insertAfter ? TECast<size_t>(targetIdx + 1) : TECast<size_t>(targetIdx);
                ReorderChild(targetParent, entityToMove, destIdx);
            }
        }
    }
    MarkDirty(true);
}

void Scene::CreateDefaultOnDisk(const TEString &path)
{
    TEString baseName = "NewScene";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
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

    TEArray<EntityID> aliveEntities;
    aliveEntities.Reserve(m_EntityManager.GetAliveCount());
    m_EntityManager.ForEachAliveEntity([&](EntityID id) { aliveEntities.Add(id); });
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
            rb2d->SetVeloxEntityID(0);
            rb2d->SyncToPhysics(m_PhysicsWorld.get(), &m_EntityManager, id);
        }

        auto *uiWidgetComp = entity.GetComponent<UIWidgetComponent>();
        if (uiWidgetComp && uiWidgetComp->Visible && !uiWidgetComp->UIAssetPath.IsEmpty())
        {
            uiWidgetComp->EnsureSpawned(m_EntityManager, id);
        }

        // Initialize and dispatch ready to entity ScriptComponent
        if (auto *sc = m_EntityManager.GetComponent<ScriptComponent>(id))
        {
            sc->InitScripts(id, shared_from_this());
            sc->DispatchReady();
        }
    }

    // Sync active AudioListener before launching PlayOnStart spatial sources
    {
        ComponentQuery<AudioListenerComponent> listenerQuery(m_EntityManager);
        listenerQuery.ForEach([this](EntityID id, AudioListenerComponent &listener)
                              { listener.Tick(0.0f, &m_EntityManager, id); });

        ComponentQuery<AudioSource2DComponent> audioQuery(m_EntityManager);
        audioQuery.ForEach(
            [this](EntityID id, AudioSource2DComponent &source)
            {
                if (source.PlayOnStart && !source.HasFiredPlayOnStart())
                {
                    source.MarkPlayOnStartFired();
                    source.Play(AudioPlayMode::Async, &m_EntityManager, id);
                }
            });
    }

    // 1. Cache and run Embedded Scene Script (if scene has an embedded script)
    if (HasEmbeddedScript())
    {
        TScriptAsset tempScript(m_EmbeddedScriptSource);
        if (tempScript.ASTValid)
        {
            m_SceneScriptInstance = CreateScope<TScriptInstance>();
            m_SceneScriptInstance->Interpreter.LoadProgram(tempScript.GetSharedAST());
            m_SceneScriptInstance->Interpreter.BindEntity(0, shared_from_this());
            m_SceneScriptInstance->DispatchReady();
        }
    }

    // Register deterministic Physics & PostPhysics DAG systems on the scene scheduler
    {
        auto &sched = m_SystemScheduler;
        sched.UnregisterLocal("TransformPropagationPrePhysics");
        sched.UnregisterLocal("TransformPropagationPostPhysics");
        sched.UnregisterLocal("PhysicsSyncPreSystem");
        sched.UnregisterLocal("PhysicsStepSystem");
        sched.UnregisterLocal("PhysicsSyncPostSystem");
        sched.UnregisterLocal("CharacterBodySystem");
        sched.UnregisterLocal("AreaOverlapSystem");
        sched.UnregisterLocal("SweepLineSystem");

        SystemDescriptor xformPre;
        xformPre.Name = "TransformPropagationPrePhysics";
        xformPre.Phase = ESystemPhase::PrePhysics;
        xformPre.bRunOnMainThread = true;
        xformPre.Func = [](EntityManager &em, float) { TETransformHierarchyPropagateWorldTransforms(em); };
        sched.RegisterLocal(xformPre);

        SystemDescriptor xformPost;
        xformPost.Name = "TransformPropagationPostPhysics";
        xformPost.Phase = ESystemPhase::PostPhysics;
        xformPost.bRunOnMainThread = true;
        xformPost.Func = [](EntityManager &em, float) { TETransformHierarchyPropagateWorldTransforms(em); };
        sched.RegisterLocal(xformPost);

        SystemDescriptor preSync;
        preSync.Name = "PhysicsSyncPreSystem";
        preSync.Phase = ESystemPhase::Physics;
        preSync.bRunOnMainThread = true;
        preSync.Func = [this](EntityManager &em, float)
        {
            if (!m_PhysicsWorld)
                return;
            ComponentQuery<RigidBody2DComponent> query(em);
            query.ForEach(
                [this, &em](EntityID id, RigidBody2DComponent &rb2d)
                {
                    if (rb2d.GetRigidBodyType() == ERigidBodyType2D::Kinematic ||
                        (rb2d.GetRigidBodyType() == ERigidBodyType2D::Dynamic &&
                         (rb2d.PendingForce.x != 0.0f || rb2d.PendingForce.y != 0.0f)))
                    {
                        rb2d.SyncToPhysics(m_PhysicsWorld.get(), &em, id);
                    }
                });
        };
        sched.RegisterLocal(preSync);

        SystemDescriptor stepSys;
        stepSys.Name = "PhysicsStepSystem";
        stepSys.Phase = ESystemPhase::Physics;
        stepSys.bRunOnMainThread = true;
        stepSys.RunAfter.Add("PhysicsSyncPreSystem");
        stepSys.Func = [this](EntityManager &, float fixedDt)
        {
            if (m_PhysicsWorld)
                m_PhysicsWorld->Step(fixedDt);
        };
        sched.RegisterLocal(stepSys);

        SystemDescriptor postSync;
        postSync.Name = "PhysicsSyncPostSystem";
        postSync.Phase = ESystemPhase::Physics;
        postSync.bRunOnMainThread = true;
        postSync.RunAfter.Add("PhysicsStepSystem");
        postSync.Func = [this](EntityManager &em, float)
        {
            if (!m_PhysicsWorld)
                return;
            ComponentQuery<RigidBody2DComponent> query(em);
            query.ForEach(
                [this, &em](EntityID id, RigidBody2DComponent &rb2d)
                {
                    if (rb2d.GetRigidBodyType() == ERigidBodyType2D::Dynamic)
                        rb2d.SyncFromPhysics(m_PhysicsWorld.get(), &em, id);
                });
        };
        sched.RegisterLocal(postSync);

        SystemDescriptor charSys;
        charSys.Name = "CharacterBodySystem";
        charSys.Phase = ESystemPhase::Physics;
        charSys.bRunOnMainThread = true;
        charSys.RunAfter.Add("PhysicsSyncPostSystem");
        charSys.Func = [this](EntityManager &em, float fixedDt)
        {
            if (!m_PhysicsWorld)
                return;
            ComponentQuery<CharacterBody2DComponent> query(em);
            query.ForEach([this, &em, fixedDt](EntityID id, CharacterBody2DComponent &charBody)
                          { charBody.MoveAndSlide(fixedDt, m_PhysicsWorld.get(), &em, id); });
        };
        sched.RegisterLocal(charSys);

        SystemDescriptor areaSys;
        areaSys.Name = "AreaOverlapSystem";
        areaSys.Phase = ESystemPhase::Physics;
        areaSys.bRunOnMainThread = true;
        areaSys.RunAfter.Add("CharacterBodySystem");
        areaSys.Func = [this](EntityManager &em, float)
        {
            if (!m_PhysicsWorld)
                return;
            ComponentQuery<Area2DComponent> query(em);
            query.ForEach(
                [this, &em](EntityID id, Area2DComponent &area)
                {
                    if (!area.MonitoringEnabled)
                        return;
                    Entity entity(id, &em);
                    TEMatrix4 worldMat = GameplayUtils::ResolveWorldTransform(em, entity);
                    area.OnUpdateShape(worldMat);
                    TEVector2 center = {worldMat[3].x, worldMat[3].y};
                    TEVector2 halfExtents = {area.Size.x * 0.5f, area.Size.y * 0.5f};
                    TEArray<uint64_t> rawOverlaps = m_PhysicsWorld->OverlapBox(center, halfExtents, id);
                    TEArray<EntityID> overlaps;
                    overlaps.Reserve(rawOverlaps.Num());
                    for (size_t i = 0; i < rawOverlaps.Num(); ++i)
                    {
                        overlaps.Add(static_cast<EntityID>(rawOverlaps[i]));
                    }
                    area.UpdateOverlaps(overlaps, id);
                });
        };
        sched.RegisterLocal(areaSys);

        SystemDescriptor sweepSys;
        sweepSys.Name = "SweepLineSystem";
        sweepSys.Phase = ESystemPhase::PostPhysics;
        sweepSys.bRunOnMainThread = true;
        sweepSys.Func = [this](EntityManager &em, float)
        {
            if (!m_PhysicsWorld)
                return;
            ComponentQuery<SweepLine2DComponent> sweepQuery(em);
            sweepQuery.ForEach([this](EntityID id, SweepLine2DComponent &sweep) { sweep.PerformSweep(this, id); });
        };
        sched.RegisterLocal(sweepSys);
    }

    // Configure deterministic 60 Hz fixed-timestep driver via Ticker
    constexpr float kFixedDeltaTime = 1.0f / 60.0f;
    m_FixedTicker = Ticker(
        [this](float &fixedDt, float)
        {
            m_SystemScheduler.ExecutePhase(ESystemPhase::Physics, m_EntityManager, fixedDt);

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
    {
        ComponentQuery<AudioSource2DComponent> audioQuery(m_EntityManager);
        audioQuery.ForEach(
            [](EntityID, AudioSource2DComponent &source)
            {
                source.Stop();
                source.ResetPlayOnStart();
            });
    }
    ComponentQuery<ScriptComponent> scriptQuery(m_EntityManager);
    scriptQuery.ForEach([](EntityID, ScriptComponent &sc) { sc.DispatchDestroy(); });

    if (m_SceneScriptInstance)
    {
        m_SceneScriptInstance->DispatchDestroy();
        m_SceneScriptInstance.reset();
    }

    m_FixedTicker.Reset();
    TEArray<EntityID> uiWidgetOwners;
    ComponentQuery<UIWidgetComponent> uiWidgetQuery(m_EntityManager);
    uiWidgetQuery.ForEach([&uiWidgetOwners](EntityID id, UIWidgetComponent &) { uiWidgetOwners.Add(id); });
    for (size_t i = 0; i < uiWidgetOwners.Num(); ++i)
    {
        if (auto *wc = m_EntityManager.GetComponent<UIWidgetComponent>(uiWidgetOwners[i]))
            wc->Despawn(m_EntityManager);
    }
    UISystemPipeline::ResetRuntimeState();
    m_PhysicsWorld.reset();
}

void Scene::OnUpdateRuntime(float dt)
{
    TE_PROFILE_CATEGORY("ECS", "Scene::OnUpdateRuntime");
    Instrumentor::Get().RecordEntityCount(TECast<uint32>(m_EntityManager.GetAliveCount()));

    // 1. Input Phase
    {
        TE_PROFILE_CATEGORY("ECS", "Phase::Input");
        InputRouting::UpdateMappings(dt, &m_EntityManager);
        m_SystemScheduler.ExecutePhase(ESystemPhase::Input, m_EntityManager, dt);
        TickerManager::Get().TickPhase(ETickPhase::Input, dt);
    }

    // 2. PrePhysics Phase
    {
        TE_PROFILE_CATEGORY("ECS", "Phase::PrePhysics");
        m_SystemScheduler.ExecutePhase(ESystemPhase::PrePhysics, m_EntityManager, dt);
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
        m_SystemScheduler.ExecutePhase(ESystemPhase::PostPhysics, m_EntityManager, dt);
        TickerManager::Get().TickPhase(ETickPhase::PostPhysics, dt);
    }

    // 5. Logic Phase (Single authoritative path via Ticker-backed SystemScheduler)
    {
        TE_PROFILE_CATEGORY("ECS", "Phase::Logic");
        m_SystemScheduler.ExecutePhase(ESystemPhase::Logic, m_EntityManager, dt);
        ComponentRegistry::Get().TickComponents(m_EntityManager, dt, false);
        TickerManager::Get().TickPhase(ETickPhase::Logic, dt);
    }

    // 6. PostLogic Phase (Cached Scene Script & Viewport UI Widgets)
    {
        TE_PROFILE_CATEGORY("Script", "Phase::PostLogic");
        if (m_SceneScriptInstance)
        {
            m_SceneScriptInstance->DispatchUpdate(dt);
        }
        UISystemPipeline::Tick(*this, dt);
        TickerManager::Get().TickPhase(ETickPhase::PostLogic, dt);
    }
}

void Scene::OnUpdateEditor(float dt)
{
    TE_PROFILE_CATEGORY("ECS", "Scene::OnUpdateEditor");
    ComponentRegistry::Get().TickComponents(m_EntityManager, dt, true);
}

void Scene::ExtractRenderFrame(uint32_t viewportWidth, uint32_t viewportHeight)
{
    TE_PROFILE_CATEGORY("Render", "Scene::ExtractRenderFrame");

    // 1. Resolve View-Projection Matrix from Primary Camera or Center-Origin Fallback on MainThread
    TEMatrix4 viewProjection(1.0f);
    bool foundCamera = false;

    ComponentQuery<PlayerCameraComponent> camQuery(m_EntityManager);
    camQuery.ForEach(
        [&](EntityID id, PlayerCameraComponent &cam)
        {
            if (foundCamera)
                return;

            auto *tc = m_EntityManager.GetComponent<TransformComponent>(id);
            TEVector worldPos(0.0f, 0.0f, 0.0f);
            if (tc)
            {
                worldPos = tc->Transform.Position;
            }

            float aspect = (viewportHeight > 0)
                               ? (static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight))
                               : (16.0f / 9.0f);
            TEMatrix4 proj = cam.CalculateProjection(aspect);
            TEMatrix4 view = cam.CalculateView(worldPos);
            viewProjection = proj * view;
            foundCamera = true;
        });

    if (!foundCamera)
    {
        // Default 2D pixel-space orthographic projection (centered at origin)
        float halfW = static_cast<float>(viewportWidth > 0 ? viewportWidth : 1280) * 0.5f;
        float halfH = static_cast<float>(viewportHeight > 0 ? viewportHeight : 720) * 0.5f;
        viewProjection = TEMatrix4::Ortho(-halfW, halfW, -halfH, halfH, -1.0f, 1.0f);
    }

    // 2. Extract into double-buffered RenderWorld and swap so RenderThread only reads an immutable snapshot
    m_ExtractedViewProjection = viewProjection;
    m_RenderWorld.ExtractFrom(m_EntityManager);
    m_RenderWorld.SwapBuffers();
    m_HasExtractedFrame = true;
}

void Scene::OnRenderRuntime(Renderer2D *renderer, uint32_t viewportWidth, uint32_t viewportHeight)
{
    TE_PROFILE_CATEGORY("Render", "Scene::OnRenderRuntime");
    if (!renderer)
        return;

    if (!m_HasExtractedFrame)
    {
        ExtractRenderFrame(viewportWidth, viewportHeight);
    }

    renderer->BeginFrame(m_ExtractedViewProjection);
    renderer->SubmitRenderWorld(m_RenderWorld.GetReadFrame());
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

static AssetTypeDescriptor MakeSceneAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "Scene";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<Scene>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Core/SceneIcon.png";
    desc.DefaultHoverDescription = "TimeEngine Scene Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto scene = CreateRef<Scene>(path.GetStem());
        scene->SetHandle(h);
        scene->SetAssetPath(path);
        SceneSerializer ser(scene);
        if (!ser.Deserialize(path))
            return false;
        w.SetPayloadRef<Scene>(h, scene);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto scene = w.GetPayloadRef<Scene>(h);
        if (!scene)
            return false;
        SceneSerializer ser(scene);
        return ser.Serialize(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcScene = w.GetPayloadRef<Scene>(src);
        if (!srcScene)
            return false;
        auto copy = Scene::Copy(srcScene);
        if (!copy)
            return false;
        copy->SetHandle(dst);
        w.SetPayloadRef<Scene>(dst, copy);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto scene = CreateRef<Scene>(name.IsEmpty() ? "Untitled Scene" : name);
        scene->SetHandle(h);
        w.SetPayloadRef<Scene>(h, scene);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        Scene::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(Scene, MakeSceneAssetDescriptor())

#pragma once
#include "PreRequisites.h"
#include "UI/UIComponents.hpp"

class Scene;
class EntityManager;
class UIMaterialRenderer;

/// Pure-ECS Gameplay UI Systems running on TimeHUD (zero TimeGUI, zero TEViewModel, zero UIWidget).
/// Runs identically in Editor PIE (surface-clipped) and Standalone Packaged Runtime (fullscreen).

class TE_API UIBindingSystem
{
public:
    static HUDDataValue ApplyBindingOp(const HUDBindingComponent &bind, const HUDDataValue &rawVal);
    static void EvaluateBinding(EntityManager &em, uint64_t targetEntity, HUDBindingComponent &bind);
    static void PushDataStoreToLayout(const HUDDataStoreComponent &store, TimeHUDLayout &layout, bool dirtyOnly = true);
    static void Update(EntityManager &em);
};

class TE_API UILayoutSystem
{
public:
    static float ComputeCanvasScale(const HUDCanvasComponent &canvas, const UIRect &viewportRect);
    static void Update(EntityManager &em, const UIRect &viewportRect);
};

class TE_API UIAnimSystem
{
public:
    static void Update(EntityManager &em, TimeHUDAnim &animTable, float dt, uint64_t frameIndex);
};

class TE_API UINavSystem
{
public:
    static void Update(EntityManager &em, TimeHUDNav &nav);
    static uint64_t Navigate(EntityManager &em, TimeHUDNav &nav, TimeHUDNavDir dir);

    /// Pure-ECS modal screen stack operating on HUDCanvasComponent::ScreenStack
    static void PushScreen(EntityManager &em, uint64_t hostCanvasEntity, uint64_t screenEntity);
    static uint64_t PopScreen(EntityManager &em, uint64_t hostCanvasEntity);
    static uint64_t GetActiveScreen(const EntityManager &em, uint64_t hostCanvasEntity);
    static size_t GetScreenStackDepth(const EntityManager &em, uint64_t hostCanvasEntity);
    static void ClearScreenStack(EntityManager &em, uint64_t hostCanvasEntity);
};

class TE_API HUDScriptSystem
{
public:
    static void Tick(EntityManager &em, float dt, TERef<Scene> scene = nullptr);
    static void DispatchButtonClick(EntityManager &em, uint64_t buttonEntity, const TEString &action);
    static void ResetEntity(uint64_t entityId);
    static void ClearRuntimeState();
};

class TE_API UIRenderSystem
{
public:
    static void Render(EntityManager &em, const UIRect &viewportRect, TimeHUDScene &sharedScene, TimeHUDNav &nav,
                       float elapsedTimeSeconds, bool interactive = true);
};

/// Single entry-point pipeline invoked by Scene::OnUpdateRuntime, RuntimeLayer, and GameViewport.
class TE_API UISystemPipeline
{
public:
    static void Tick(Scene &scene, float dt);
    static void Render(Scene &scene, const UIRect &viewportRect);
    static void TickAndRender(Scene &scene, float dt, const UIRect &viewportRect);
    /// Drains retired GPU objects, queued texture/font uploads, offscreen MD_UI material draws,
    /// and deferred TimeHUDScene GPU sync strictly on RenderThread.
    /// Returns true if any UI resource became ready or refreshed and UI should redraw.
    static bool FlushRenderThreadWork(uint32_t viewportW = 0, uint32_t viewportH = 0);
    static TimeHUDNav &GetNav();
    static TimeHUDScene &GetSharedHUDScene();
    static void ClearAssetCaches();
    static void ResetRuntimeState();
};

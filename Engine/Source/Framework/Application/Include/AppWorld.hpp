#pragma once

#include "PreRequisites.h"
#include "Events/Event.h"
#include "InputRouting.hpp"
#include "Time/Timestep.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEString.hpp"

class TickerManager;
class SceneManager;
class GameManager;
class AnimationSubsystem;
class NavigationMesh2D;

/// Pure-ECS POD descriptor representing a top-level application screen or overlay
/// (replaces legacy Layer inheritance and LayerStack).
struct TE_API AppScreenComponent
{
    TEString Id;
    int32 Priority = 0;
    bool IsOverlay = false;
    bool Active = true;

    TEFunction<void()> OnAttachFn;
    TEFunction<void()> OnDetachFn;
    TEFunction<void(Timestep)> OnUpdateFn;
    TEFunction<void()> OnExtractRenderWorldFn;
    TEFunction<void()> OnRenderFn;
    TEFunction<void()> OnTimeGUIRenderFn;
    TEFunction<void(Event &)> OnEventFn;
};

/// Decentralized factory descriptor allowing engine modules, games, or plugins to
/// register reusable application screens without touching core Application code.
struct TE_API AppScreenFactoryDesc
{
    TEString Id;
    TEFunction<AppScreenComponent()> CreateFn;
};

/// Pure-ECS AppWorld owning active application screens (priority-sorted) and
/// core runtime subsystem resources (input routing, ticker, scene/game/anim/nav).
class TE_API AppWorld
{
public:
    AppWorld();
    ~AppWorld();
    AppWorld(const AppWorld &) = delete;
    AppWorld &operator=(const AppWorld &) = delete;

    static AppWorld &Get();

    // Decentralized screen factory registry
    static void RegisterScreenFactory(const TEString &id, TEFunction<AppScreenComponent()> createFn);
    static void UnregisterScreenFactory(const TEString &id);
    static bool HasScreenFactory(const TEString &id);
    static const TEArray<AppScreenFactoryDesc> &GetScreenFactories();

    bool PushRegisteredScreen(const TEString &id);
    bool QueueRegisteredScreen(const TEString &id);

    // Priority-sorted live screen stack (regular screens first, overlays on top)
    void PushScreen(AppScreenComponent screen);
    bool PopScreen(const TEString &id);
    void QueueAddScreen(AppScreenComponent screen);
    void QueueRemoveScreen(const TEString &id);
    bool HasPendingMutations() const;
    bool FlushPendingMutations();

    bool HasScreen(const TEString &id) const;
    AppScreenComponent *FindScreen(const TEString &id);
    const TEArray<AppScreenComponent> &GetScreens() const { return m_Screens; }
    void ClearScreens();

    // Frame & event execution systems
    void DispatchEvent(Event &e);
    void UpdateScreens(Timestep ts);
    void ExtractRenderWorlds();
    void RenderScreens();
    void RenderTimeGUIScreens();

    // Deterministic world-owned runtime resource lifecycle
    void BindActiveResources();
    void ShutdownResources();

    InputStateComponent &GetInputState() { return m_InputState; }
    const InputStateComponent &GetInputState() const { return m_InputState; }
    TickerManager &GetTicker();
    SceneManager &GetSceneManager();
    GameManager &GetGameManager();
    AnimationSubsystem &GetAnimationSubsystem();
    NavigationMesh2D &GetNavMesh2D();

private:
    void SortScreens();

    TEArray<AppScreenComponent> m_Screens;
    TEArray<AppScreenComponent> m_PendingAdds;
    TEArray<TEString> m_PendingRemovals;

    InputStateComponent m_InputState;
    TEScope<TickerManager> m_TickerManager;
    TEScope<SceneManager> m_SceneManager;
    TEScope<GameManager> m_GameManager;
    TEScope<AnimationSubsystem> m_AnimationSubsystem;
    TEScope<NavigationMesh2D> m_NavMesh2D;
    bool m_ResourcesBound = false;
};

#define TE_REGISTER_APP_SCREEN(UniqueTag, ScreenId, CreateFnExpr)                                                      \
    static bool TE_CONCAT(s_TEAppScreenReg_, UniqueTag) = []()                                                         \
    {                                                                                                                  \
        AppWorld::RegisterScreenFactory(ScreenId, CreateFnExpr);                                                       \
        return true;                                                                                                   \
    }();

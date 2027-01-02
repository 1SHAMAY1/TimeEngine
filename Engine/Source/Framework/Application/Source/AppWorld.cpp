#include "PreRequisites.h"
#include "AppWorld.hpp"
#include "Time/Ticker.hpp"
#include "SceneManager.hpp"
#include "GameManager.hpp"
#include "AnimationSubsystem.hpp"
#include "Navigation/NavigationMesh2D.hpp"

static TEArray<AppScreenFactoryDesc> &GetScreenFactoryList()
{
    static TEArray<AppScreenFactoryDesc> s_Factories;
    return s_Factories;
}

AppWorld::AppWorld() = default;

AppWorld::~AppWorld()
{
    ClearScreens();
    ShutdownResources();
}

AppWorld &AppWorld::Get()
{
    static AppWorld s_Instance;
    return s_Instance;
}

void AppWorld::RegisterScreenFactory(const TEString &id, TEFunction<AppScreenComponent()> createFn)
{
    if (id.IsEmpty() || !createFn)
        return;

    auto &factories = GetScreenFactoryList();
    for (size_t i = 0; i < factories.Num(); ++i)
    {
        if (factories[i].Id == id)
        {
            factories[i].CreateFn = TEMove(createFn);
            return;
        }
    }

    AppScreenFactoryDesc desc;
    desc.Id = id;
    desc.CreateFn = TEMove(createFn);
    factories.Add(TEMove(desc));
}

void AppWorld::UnregisterScreenFactory(const TEString &id)
{
    auto &factories = GetScreenFactoryList();
    for (size_t i = 0; i < factories.Num(); ++i)
    {
        if (factories[i].Id == id)
        {
            factories.RemoveAt(i);
            return;
        }
    }
}

bool AppWorld::HasScreenFactory(const TEString &id)
{
    const auto &factories = GetScreenFactoryList();
    for (size_t i = 0; i < factories.Num(); ++i)
    {
        if (factories[i].Id == id)
            return true;
    }
    return false;
}

const TEArray<AppScreenFactoryDesc> &AppWorld::GetScreenFactories() { return GetScreenFactoryList(); }

bool AppWorld::PushRegisteredScreen(const TEString &id)
{
    const auto &factories = GetScreenFactoryList();
    for (size_t i = 0; i < factories.Num(); ++i)
    {
        if (factories[i].Id == id && factories[i].CreateFn)
        {
            AppScreenComponent screen = factories[i].CreateFn();
            if (screen.Id.IsEmpty())
                screen.Id = id;
            PushScreen(TEMove(screen));
            return true;
        }
    }
    return false;
}

bool AppWorld::QueueRegisteredScreen(const TEString &id)
{
    const auto &factories = GetScreenFactoryList();
    for (size_t i = 0; i < factories.Num(); ++i)
    {
        if (factories[i].Id == id && factories[i].CreateFn)
        {
            AppScreenComponent screen = factories[i].CreateFn();
            if (screen.Id.IsEmpty())
                screen.Id = id;
            QueueAddScreen(TEMove(screen));
            return true;
        }
    }
    return false;
}

void AppWorld::SortScreens()
{
    m_Screens.StableSortBy(
        [](const AppScreenComponent &a, const AppScreenComponent &b)
        {
            if (a.IsOverlay != b.IsOverlay)
                return !a.IsOverlay && b.IsOverlay;
            return a.Priority < b.Priority;
        });
}

void AppWorld::PushScreen(AppScreenComponent screen)
{
    if (screen.Id.IsEmpty())
        return;

    const TEString screenId = screen.Id;
    TEFunction<void()> onAttach = screen.OnAttachFn;

    // Replace existing screen with identical Id cleanly
    PopScreen(screenId);

    m_Screens.Add(TEMove(screen));
    SortScreens();

    if (onAttach)
        onAttach();
}

bool AppWorld::PopScreen(const TEString &id)
{
    for (size_t i = 0; i < m_Screens.Num(); ++i)
    {
        if (m_Screens[i].Id == id)
        {
            AppScreenComponent removed = TEMove(m_Screens[i]);
            m_Screens.RemoveAt(i);
            if (removed.OnDetachFn)
                removed.OnDetachFn();
            return true;
        }
    }
    return false;
}

void AppWorld::QueueAddScreen(AppScreenComponent screen)
{
    if (screen.Id.IsEmpty())
        return;
    m_PendingAdds.Add(TEMove(screen));
}

void AppWorld::QueueRemoveScreen(const TEString &id)
{
    if (id.IsEmpty())
        return;
    for (size_t i = 0; i < m_PendingRemovals.Num(); ++i)
    {
        if (m_PendingRemovals[i] == id)
            return;
    }
    m_PendingRemovals.Add(id);
}

bool AppWorld::HasPendingMutations() const { return !m_PendingRemovals.IsEmpty() || !m_PendingAdds.IsEmpty(); }

bool AppWorld::FlushPendingMutations()
{
    if (!HasPendingMutations())
        return false;

    TEArray<TEString> removals = TEMove(m_PendingRemovals);
    m_PendingRemovals.Clear();
    for (size_t i = 0; i < removals.Num(); ++i)
        PopScreen(removals[i]);

    TEArray<AppScreenComponent> adds = TEMove(m_PendingAdds);
    m_PendingAdds.Clear();
    for (size_t i = 0; i < adds.Num(); ++i)
        PushScreen(TEMove(adds[i]));

    return true;
}

bool AppWorld::HasScreen(const TEString &id) const
{
    for (size_t i = 0; i < m_Screens.Num(); ++i)
    {
        if (m_Screens[i].Id == id)
            return true;
    }
    return false;
}

AppScreenComponent *AppWorld::FindScreen(const TEString &id)
{
    for (size_t i = 0; i < m_Screens.Num(); ++i)
    {
        if (m_Screens[i].Id == id)
            return &m_Screens[i];
    }
    return nullptr;
}

void AppWorld::ClearScreens()
{
    m_PendingAdds.Clear();
    m_PendingRemovals.Clear();

    // Detach in reverse order (overlays first, then primary screens)
    while (!m_Screens.IsEmpty())
    {
        AppScreenComponent top = TEMove(m_Screens.Back());
        m_Screens.PopBack();
        if (top.OnDetachFn)
            top.OnDetachFn();
    }
}

void AppWorld::DispatchEvent(Event &e)
{
    for (size_t i = m_Screens.Num(); i > 0; --i)
    {
        if (e.Handled())
            break;
        AppScreenComponent &screen = m_Screens[i - 1];
        if (screen.Active && screen.OnEventFn)
            screen.OnEventFn(e);
    }
}

void AppWorld::UpdateScreens(Timestep ts)
{
    for (size_t i = 0; i < m_Screens.Num(); ++i)
    {
        AppScreenComponent &screen = m_Screens[i];
        if (screen.Active && screen.OnUpdateFn)
            screen.OnUpdateFn(ts);
    }
}

void AppWorld::ExtractRenderWorlds()
{
    for (size_t i = 0; i < m_Screens.Num(); ++i)
    {
        AppScreenComponent &screen = m_Screens[i];
        if (screen.Active && screen.OnExtractRenderWorldFn)
            screen.OnExtractRenderWorldFn();
    }
}

void AppWorld::RenderScreens()
{
    for (size_t i = 0; i < m_Screens.Num(); ++i)
    {
        AppScreenComponent &screen = m_Screens[i];
        if (screen.Active && screen.OnRenderFn)
            screen.OnRenderFn();
    }
}

void AppWorld::RenderTimeGUIScreens()
{
    for (size_t i = 0; i < m_Screens.Num(); ++i)
    {
        AppScreenComponent &screen = m_Screens[i];
        if (screen.Active && screen.OnTimeGUIRenderFn)
            screen.OnTimeGUIRenderFn();
    }
}

void AppWorld::BindActiveResources()
{
    if (!m_TickerManager)
        m_TickerManager = CreateScope<TickerManager>();
    if (!m_SceneManager)
        m_SceneManager = CreateScope<SceneManager>();
    if (!m_GameManager)
        m_GameManager = CreateScope<GameManager>();
    if (!m_AnimationSubsystem)
        m_AnimationSubsystem = CreateScope<AnimationSubsystem>();
    if (!m_NavMesh2D)
        m_NavMesh2D = CreateScope<NavigationMesh2D>();

    InputRouting::SetActiveState(&m_InputState);
    TickerManager::SetActiveInstance(m_TickerManager.get());
    SceneManager::SetActiveInstance(m_SceneManager.get());
    GameManager::SetActiveInstance(m_GameManager.get());
    AnimationSubsystem::SetActiveInstance(m_AnimationSubsystem.get());
    NavigationMesh2D::SetActiveInstance(m_NavMesh2D.get());
    m_ResourcesBound = true;
}

void AppWorld::ShutdownResources()
{
    if (m_AnimationSubsystem)
        m_AnimationSubsystem->Shutdown();
    if (m_SceneManager)
        m_SceneManager->UnloadAllScenes();
    if (m_TickerManager)
        m_TickerManager->Clear();
    InputRouting::Reset(m_InputState);

    if (m_ResourcesBound)
    {
        NavigationMesh2D::SetActiveInstance(nullptr);
        AnimationSubsystem::SetActiveInstance(nullptr);
        GameManager::SetActiveInstance(nullptr);
        SceneManager::SetActiveInstance(nullptr);
        TickerManager::SetActiveInstance(nullptr);
        InputRouting::SetActiveState(nullptr);
        m_ResourcesBound = false;
    }

    m_NavMesh2D.reset();
    m_AnimationSubsystem.reset();
    m_GameManager.reset();
    m_SceneManager.reset();
    m_TickerManager.reset();
}

TickerManager &AppWorld::GetTicker()
{
    if (!m_TickerManager)
        m_TickerManager = CreateScope<TickerManager>();
    return *m_TickerManager;
}

SceneManager &AppWorld::GetSceneManager()
{
    if (!m_SceneManager)
        m_SceneManager = CreateScope<SceneManager>();
    return *m_SceneManager;
}

GameManager &AppWorld::GetGameManager()
{
    if (!m_GameManager)
        m_GameManager = CreateScope<GameManager>();
    return *m_GameManager;
}

AnimationSubsystem &AppWorld::GetAnimationSubsystem()
{
    if (!m_AnimationSubsystem)
        m_AnimationSubsystem = CreateScope<AnimationSubsystem>();
    return *m_AnimationSubsystem;
}

NavigationMesh2D &AppWorld::GetNavMesh2D()
{
    if (!m_NavMesh2D)
        m_NavMesh2D = CreateScope<NavigationMesh2D>();
    return *m_NavMesh2D;
}

#include "PreRequisites.h"
#include "AppWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorLayoutManager.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "VCSManager.hpp"
#include "LocalHistoryManager.hpp"
#include "MultiplayerPIELauncher.hpp"
#include "Time/Ticker.hpp"
#include "SceneManager.hpp"
#include "GameManager.hpp"
#include "AnimationSubsystem.hpp"
#include "Navigation/NavigationMesh2D.hpp"
#include "Events/KeyEvent.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(AppWorld, PriorityAndOverlayOrdering)
{
    AppWorld world;
    TEArray<TEString> updateOrder;
    TEArray<TEString> detachOrder;

    auto makeScreen = [&](const TEString &id, int32 prio, bool overlay)
    {
        AppScreenComponent s;
        s.Id = id;
        s.Priority = prio;
        s.IsOverlay = overlay;
        s.OnUpdateFn = [&, id](Timestep) { updateOrder.Add(id); };
        s.OnDetachFn = [&, id]() { detachOrder.Add(id); };
        return s;
    };

    world.PushScreen(makeScreen("OverlayHigh", 1000, true));
    world.PushScreen(makeScreen("MainLate", 20, false));
    world.PushScreen(makeScreen("OverlayLow", 10, true));
    world.PushScreen(makeScreen("MainEarly", 0, false));

    world.UpdateScreens(Timestep(0.016f));
    TE_CHECK_EQ(updateOrder.Num(), 4u);
    TE_CHECK_EQ(updateOrder[0], "MainEarly");
    TE_CHECK_EQ(updateOrder[1], "MainLate");
    TE_CHECK_EQ(updateOrder[2], "OverlayLow");
    TE_CHECK_EQ(updateOrder[3], "OverlayHigh");

    world.ClearScreens();
    TE_CHECK_EQ(detachOrder.Num(), 4u);
    TE_CHECK_EQ(detachOrder[0], "OverlayHigh");
    TE_CHECK_EQ(detachOrder[1], "OverlayLow");
    TE_CHECK_EQ(detachOrder[2], "MainLate");
    TE_CHECK_EQ(detachOrder[3], "MainEarly");
}

TE_TEST_CASE(AppWorld, ReverseEventDispatchAndShortCircuit)
{
    AppWorld world;
    TEArray<TEString> received;

    AppScreenComponent base;
    base.Id = "Base";
    base.Priority = 0;
    base.OnEventFn = [&](Event &) { received.Add("Base"); };

    AppScreenComponent overlay;
    overlay.Id = "Overlay";
    overlay.IsOverlay = true;
    overlay.Priority = 100;
    overlay.OnEventFn = [&](Event &e)
    {
        received.Add("Overlay");
        EventDispatcher dispatcher(e);
        dispatcher.Dispatch<KeyPressedEvent>([](KeyPressedEvent &) { return true; });
    };

    world.PushScreen(TEMove(base));
    world.PushScreen(TEMove(overlay));

    KeyPressedEvent ev(Key::Space, 0);
    world.DispatchEvent(ev);

    TE_CHECK(ev.Handled());
    TE_CHECK_EQ(received.Num(), 1u);
    TE_CHECK_EQ(received[0], "Overlay");
}

TE_TEST_CASE(AppWorld, DeferredQueueMutationsAndFactories)
{
    AppWorld world;
    int attachCount = 0;
    int detachCount = 0;

    AppWorld::RegisterScreenFactory("UnitTest_DecentralizedScreen",
                                    [&]()
                                    {
                                        AppScreenComponent s;
                                        s.Id = "UnitTest_DecentralizedScreen";
                                        s.Priority = 5;
                                        s.OnAttachFn = [&]() { ++attachCount; };
                                        s.OnDetachFn = [&]() { ++detachCount; };
                                        return s;
                                    });

    TE_CHECK(AppWorld::HasScreenFactory("UnitTest_DecentralizedScreen"));
    TE_CHECK(world.QueueRegisteredScreen("UnitTest_DecentralizedScreen"));
    TE_CHECK(!world.HasScreen("UnitTest_DecentralizedScreen"));
    TE_CHECK(world.HasPendingMutations());

    TE_CHECK(world.FlushPendingMutations());
    TE_CHECK(world.HasScreen("UnitTest_DecentralizedScreen"));
    TE_CHECK_EQ(attachCount, 1);

    world.QueueRemoveScreen("UnitTest_DecentralizedScreen");
    TE_CHECK(world.HasScreen("UnitTest_DecentralizedScreen"));
    TE_CHECK(world.FlushPendingMutations());
    TE_CHECK(!world.HasScreen("UnitTest_DecentralizedScreen"));
    TE_CHECK_EQ(detachCount, 1);

    AppWorld::UnregisterScreenFactory("UnitTest_DecentralizedScreen");
    TE_CHECK(!AppWorld::HasScreenFactory("UnitTest_DecentralizedScreen"));
}

TE_TEST_CASE(AppWorld, WorldResourceOwnershipBindingAndShutdown)
{
    AppWorld world;
    world.BindActiveResources();

    TE_CHECK(&InputRouting::GetState() == &world.GetInputState());
    TE_CHECK(&TickerManager::Get() == &world.GetTicker());
    TE_CHECK(&SceneManager::Get() == &world.GetSceneManager());
    TE_CHECK(&GameManager::Get() == &world.GetGameManager());
    TE_CHECK(&AnimationSubsystem::Get() == &world.GetAnimationSubsystem());
    TE_CHECK(&NavigationMesh2D::Get() == &world.GetNavMesh2D());

    EditorWorld::BindActiveResources();
    TE_CHECK(&EditorLayoutManager::Get() == &EditorWorld::GetLayout());
    TE_CHECK(&UIIconAtlas::Get() == &EditorWorld::GetIconAtlas());
    TE_CHECK(&VCSManager::Get() == &EditorWorld::GetVCS());
    TE_CHECK(&LocalHistoryManager::Get() == &EditorWorld::GetLocalHistory());
    TE_CHECK(&MultiplayerPIELauncher::Get() == &EditorWorld::GetPIELauncher());

    EditorWorld::ShutdownResources();
    world.ShutdownResources();

    // After shutdown, Get() cleanly resolves to standalone fallback instances
    TE_CHECK(&InputRouting::GetState() != &world.GetInputState());
}

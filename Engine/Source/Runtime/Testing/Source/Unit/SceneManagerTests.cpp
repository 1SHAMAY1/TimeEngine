#include "PreRequisites.h"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(SceneManagerSystem, SceneManager_CreateAndSwitchScenes)
{
    auto &sm = SceneManager::Get();
    sm.UnloadAllScenes();
    TE_CHECK_EQ(sm.GetLoadedSceneCount(), 0u);
    TE_CHECK(sm.GetActiveScene() == nullptr);

    auto result1 = sm.CreateNewScene("Level_01", SceneLoadMode::Single);
    TE_CHECK(result1.HasValue());
    TE_CHECK_EQ(sm.GetLoadedSceneCount(), 1u);
    TE_CHECK(sm.GetActiveScene() != nullptr);
    TE_CHECK_EQ(sm.GetActiveScene()->GetName(), "Level_01");

    auto result2 = sm.CreateNewScene("Level_02", SceneLoadMode::Single);
    TE_CHECK(result2.HasValue());
    TE_CHECK_EQ(sm.GetLoadedSceneCount(), 1u); // Previous unloaded in Single mode
    TE_CHECK(sm.GetActiveScene() != nullptr);
    TE_CHECK_EQ(sm.GetActiveScene()->GetName(), "Level_02");

    sm.UnloadAllScenes();
    TE_CHECK_EQ(sm.GetLoadedSceneCount(), 0u);
    TE_CHECK(sm.GetActiveScene() == nullptr);
}

TE_TEST_CASE(SceneManagerSystem, SceneManager_AdditiveScenes)
{
    auto &sm = SceneManager::Get();
    sm.UnloadAllScenes();

    auto resMain = sm.CreateNewScene("MainLevel", SceneLoadMode::Single);
    TE_CHECK(resMain.HasValue());
    TE_CHECK_EQ(sm.GetLoadedSceneCount(), 1u);
    TE_CHECK_EQ(sm.GetActiveScene()->GetName(), "MainLevel");

    auto resUI = sm.CreateNewScene("UIScene", SceneLoadMode::Additive);
    TE_CHECK(resUI.HasValue());
    TE_CHECK_EQ(sm.GetLoadedSceneCount(), 2u);
    // Active scene remains MainLevel
    TE_CHECK_EQ(sm.GetActiveScene()->GetName(), "MainLevel");

    TE_CHECK(sm.IsSceneLoaded("MainLevel"));
    TE_CHECK(sm.IsSceneLoaded("UIScene"));
    TE_CHECK(!sm.IsSceneLoaded("NonExistentScene"));

    bool unloadedUI = sm.UnloadScene("UIScene");
    TE_CHECK(unloadedUI);
    TE_CHECK_EQ(sm.GetLoadedSceneCount(), 1u);
    TE_CHECK(!sm.IsSceneLoaded("UIScene"));

    sm.UnloadAllScenes();
}

TE_TEST_CASE(SceneManagerSystem, SceneManager_Transitions)
{
    auto &sm = SceneManager::Get();
    sm.UnloadAllScenes();

    bool transitionDone = false;
    SceneTransitionType completedType = SceneTransitionType::None;
    sm.OnTransitionCompleted = [&](SceneTransitionType type)
    {
        transitionDone = true;
        completedType = type;
    };

    sm.StartTransition(SceneTransitionType::Fade, 1.0f);
    TE_CHECK(sm.IsTransitioning());
    TE_CHECK_EQ(static_cast<int>(sm.GetCurrentTransitionType()), static_cast<int>(SceneTransitionType::Fade));
    TE_CHECK_EQ(sm.GetTransitionProgress(), 0.0f);

    // Update halfway (0.5s)
    sm.Update(0.5f);
    TE_CHECK(sm.IsTransitioning());
    TE_CHECK(sm.GetTransitionProgress() >= 0.49f && sm.GetTransitionProgress() <= 0.51f);
    TE_CHECK(sm.GetTransitionAlpha() >= 0.95f); // Peak alpha at midpoint

    // Update past end (0.6s -> total 1.1s)
    sm.Update(0.6f);
    TE_CHECK(!sm.IsTransitioning());
    TE_CHECK(transitionDone);
    TE_CHECK_EQ(static_cast<int>(completedType), static_cast<int>(SceneTransitionType::Fade));

    sm.OnTransitionCompleted = nullptr;
}

TE_TEST_CASE(SceneManagerSystem, SceneManager_ReflectionBindings)
{
    auto &registry = TEReflectionRegistry::Get();

    auto *createFn = registry.FindFunction("SceneManager.CreateSceneByName");
    TE_CHECK(createFn != nullptr);

    auto *unloadAllFn = registry.FindFunction("SceneManager.CloseAllScenes");
    TE_CHECK(unloadAllFn != nullptr);

    auto *getActiveNameFn = registry.FindFunction("SceneManager.GetActiveSceneName");
    TE_CHECK(getActiveNameFn != nullptr);

    auto *isLoadedFn = registry.FindFunction("SceneManager.IsSceneOpen");
    TE_CHECK(isLoadedFn != nullptr);

    auto *getCountFn = registry.FindFunction("SceneManager.GetLoadedCount");
    TE_CHECK(getCountFn != nullptr);

    // Call through reflection
    (*unloadAllFn)(TEArray<TScriptValue>());
    TE_CHECK_EQ(static_cast<int>((*getCountFn)(TEArray<TScriptValue>()).AsNumber()), 0);

    TEArray<TScriptValue> createArgs;
    createArgs.Add(TScriptValue::String("ReflectedScene"));
    createArgs.Add(TScriptValue::Number(static_cast<double>(SceneLoadMode::Single)));
    TScriptValue res = (*createFn)(createArgs);
    TE_CHECK(res.AsBool());

    TScriptValue activeName = (*getActiveNameFn)(TEArray<TScriptValue>());
    TE_CHECK_EQ(activeName.AsString(), "ReflectedScene");

    TEArray<TScriptValue> checkArgs;
    checkArgs.Add(TScriptValue::String("ReflectedScene"));
    TScriptValue isLoaded = (*isLoadedFn)(checkArgs);
    TE_CHECK(isLoaded.AsBool());

    (*unloadAllFn)(TEArray<TScriptValue>());
}

TE_TEST_CASE(SceneManagerSystem, SceneManager_TransitionAlphaAndCurves)
{
    SceneTransition transition;
    transition.Type = SceneTransitionType::Fade;
    transition.Duration = 2.0f;
    transition.ElapsedTime = 0.0f;
    transition.IsActive = true;

    // Start (0s / 2s -> 0.0 progress -> 0.0 alpha)
    TE_CHECK_EQ(transition.GetProgress(), 0.0f);
    TE_CHECK_EQ(transition.GetAlpha(), 0.0f);

    // Quarterway (0.5s / 2s -> 0.25 progress -> 0.5 alpha)
    transition.ElapsedTime = 0.5f;
    TE_CHECK_EQ(transition.GetProgress(), 0.25f);
    TE_CHECK_EQ(transition.GetAlpha(), 0.5f);

    // Midpoint (1.0s / 2s -> 0.5 progress -> 1.0 peak alpha)
    transition.ElapsedTime = 1.0f;
    TE_CHECK_EQ(transition.GetProgress(), 0.5f);
    TE_CHECK_EQ(transition.GetAlpha(), 1.0f);

    // Three-quarters (1.5s / 2s -> 0.75 progress -> 0.5 alpha fading out)
    transition.ElapsedTime = 1.5f;
    TE_CHECK_EQ(transition.GetProgress(), 0.75f);
    TE_CHECK_EQ(transition.GetAlpha(), 0.5f);

    // Complete (2.0s / 2s -> 1.0 progress -> 0.0 alpha)
    transition.ElapsedTime = 2.0f;
    TE_CHECK_EQ(transition.GetProgress(), 1.0f);
    TE_CHECK_EQ(transition.GetAlpha(), 0.0f);
}

TE_TEST_CASE(SceneManagerSystem, SceneManager_EventDelegates)
{
    auto &sm = SceneManager::Get();
    sm.UnloadAllScenes();

    bool sceneLoadedCalled = false;
    bool sceneUnloadedCalled = false;
    bool activeSceneChangedCalled = false;

    sm.OnSceneLoaded = [&](const TERef<Scene> &s)
    {
        if (s && s->GetName() == "DelegateTestScene")
        {
            sceneLoadedCalled = true;
        }
    };

    sm.OnSceneUnloaded = [&](const TERef<Scene> &s)
    {
        if (s && s->GetName() == "DelegateTestScene")
        {
            sceneUnloadedCalled = true;
        }
    };

    sm.OnActiveSceneChanged = [&](const TERef<Scene> &oldS, const TERef<Scene> &newS)
    {
        if (newS && newS->GetName() == "DelegateTestScene")
        {
            activeSceneChangedCalled = true;
        }
    };

    auto res = sm.CreateNewScene("DelegateTestScene", SceneLoadMode::Single);
    TE_CHECK(res.HasValue());
    TE_CHECK(sceneLoadedCalled);
    TE_CHECK(activeSceneChangedCalled);

    sm.UnloadAllScenes();
    TE_CHECK(sceneUnloadedCalled);

    // Clean up delegate assignments
    sm.OnSceneLoaded = nullptr;
    sm.OnSceneUnloaded = nullptr;
    sm.OnActiveSceneChanged = nullptr;
}

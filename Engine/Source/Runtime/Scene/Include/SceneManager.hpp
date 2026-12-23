#pragma once
#include "PreRequisites.h"
#include "Scene.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEResult.hpp"
#include "MathUtils.hpp"

enum class SceneLoadMode
{
    Single = 0,
    Additive = 1
};

enum class SceneTransitionType
{
    None = 0,
    Fade = 1,
    Crossfade = 2,
    Wipe = 3
};

struct SceneTransition
{
    SceneTransitionType Type = SceneTransitionType::None;
    float Duration = 0.0f;
    float ElapsedTime = 0.0f;
    TEString TargetScenePath;
    SceneLoadMode TargetLoadMode = SceneLoadMode::Single;
    bool IsActive = false;
    bool MidpointTriggered = false;

    float GetProgress() const
    {
        if (Duration <= 0.0f)
            return 1.0f;
        return Clamp(ElapsedTime / Duration, 0.0f, 1.0f);
    }

    float GetAlpha() const
    {
        float p = GetProgress();
        // Triangle curve for fade in/out (0 -> 1 -> 0)
        if (p <= 0.5f)
            return p * 2.0f;
        else
            return (1.0f - p) * 2.0f;
    }
};

TE_CLASS()
class TE_API SceneManager
{
public:
    static SceneManager &Get();

    // ── Instance & Core Scene Management ──────────────────────────────────
    TEResult<TERef<Scene>, TEString> LoadScene(const TEString &filepath, SceneLoadMode mode = SceneLoadMode::Single);
    TEResult<TERef<Scene>, TEString> CreateNewScene(const TEString &name = "Untitled",
                                                    SceneLoadMode mode = SceneLoadMode::Single);
    bool UnloadScene(const TEString &filepath);
    bool UnloadScene(const TERef<Scene> &scene);
    void UnloadAllScenes();

    TERef<Scene> GetActiveScene() const { return m_ActiveScene; }
    void SetActiveScene(const TERef<Scene> &scene);

    const TEArray<TERef<Scene>> &GetLoadedScenes() const { return m_LoadedScenes; }
    size_t GetLoadedSceneCount() const { return m_LoadedScenes.Size(); }
    bool IsSceneLoaded(const TEString &filepath) const;
    TERef<Scene> FindLoadedScene(const TEString &filepath) const;

    void StartTransition(SceneTransitionType type, float duration, const TEString &targetScenePath = "",
                         SceneLoadMode targetMode = SceneLoadMode::Single);
    void Update(float deltaTime);

    bool IsTransitioning() const { return m_CurrentTransition.IsActive; }
    float GetTransitionProgress() const { return m_CurrentTransition.GetProgress(); }
    float GetTransitionAlpha() const { return m_CurrentTransition.GetAlpha(); }
    SceneTransitionType GetCurrentTransitionType() const { return m_CurrentTransition.Type; }
    const SceneTransition &GetCurrentTransition() const { return m_CurrentTransition; }

    // ── Static Function Library Shortcuts ────────────────────────────────
    static TEResult<TERef<Scene>, TEString> OpenScene(const TEString &filepath,
                                                      SceneLoadMode mode = SceneLoadMode::Single)
    {
        return Get().LoadScene(filepath, mode);
    }

    static TEResult<TERef<Scene>, TEString> NewScene(const TEString &name = "Untitled",
                                                     SceneLoadMode mode = SceneLoadMode::Single)
    {
        return Get().CreateNewScene(name, mode);
    }

    TE_FUNCTION(Static, Public)
    static bool CloseScene(const TEString &filepath) { return Get().UnloadScene(filepath); }

    TE_FUNCTION(Static, Public)
    static void CloseAllScenes() { Get().UnloadAllScenes(); }

    static TERef<Scene> GetCurrentScene() { return Get().GetActiveScene(); }

    static void SetCurrentScene(const TERef<Scene> &scene) { Get().SetActiveScene(scene); }

    TE_FUNCTION(Static, Public)
    static bool IsSceneOpen(const TEString &filepath) { return Get().IsSceneLoaded(filepath); }

    static void SwitchSceneWithTransition(SceneTransitionType type, float duration,
                                          const TEString &targetScenePath = "",
                                          SceneLoadMode targetMode = SceneLoadMode::Single)
    {
        Get().StartTransition(type, duration, targetScenePath, targetMode);
    }

    TE_FUNCTION(Static, Public)
    static bool IsTransitionActive() { return Get().IsTransitioning(); }

    TE_FUNCTION(Static, Public)
    static float GetCurrentTransitionProgress() { return Get().GetTransitionProgress(); }

    TE_FUNCTION(Static, Public)
    static float GetCurrentTransitionAlpha() { return Get().GetTransitionAlpha(); }

    TE_FUNCTION(Static, Public)
    static bool LoadSceneByName(const TEString &filepath, int mode = 0)
    {
        return Get().LoadScene(filepath, static_cast<SceneLoadMode>(mode)).HasValue();
    }

    TE_FUNCTION(Static, Public)
    static bool CreateSceneByName(const TEString &name = "Untitled", int mode = 0)
    {
        return Get().CreateNewScene(name, static_cast<SceneLoadMode>(mode)).HasValue();
    }

    TE_FUNCTION(Static, Public)
    static TEString GetActiveSceneName()
    {
        auto active = Get().GetActiveScene();
        return active ? active->GetName() : TEString("");
    }

    TE_FUNCTION(Static, Public)
    static size_t GetLoadedCount() { return Get().GetLoadedScenes().Size(); }

    TE_FUNCTION(Static, Public)
    static void TriggerTransition(int type, float duration, const TEString &targetScenePath = "", int targetMode = 0)
    {
        Get().StartTransition(static_cast<SceneTransitionType>(type), duration, targetScenePath,
                              static_cast<SceneLoadMode>(targetMode));
    }

    // ── Event Callbacks ──────────────────────────────────────────────────
    TEFunction<void(const TEString &)> OnBeginLoadingScene;
    TEFunction<void(float, const TEString &)> OnLoadingProgress;
    TEFunction<void(const TERef<Scene> &)> OnSceneLoaded;
    TEFunction<void(const TERef<Scene> &)> OnSceneUnloaded;
    TEFunction<void(const TERef<Scene> &, const TERef<Scene> &)> OnActiveSceneChanged;
    TEFunction<void(SceneTransitionType)> OnTransitionCompleted;

private:
    SceneManager() = default;
    ~SceneManager() = default;
    SceneManager(const SceneManager &) = delete;
    SceneManager &operator=(const SceneManager &) = delete;

    TERef<Scene> m_ActiveScene;
    TEArray<TERef<Scene>> m_LoadedScenes;
    SceneTransition m_CurrentTransition;
};

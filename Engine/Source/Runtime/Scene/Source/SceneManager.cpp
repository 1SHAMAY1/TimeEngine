#include "PreRequisites.h"
#include "SceneManager.hpp"
#include "SceneSerializer.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"
#include "Log.h"

SceneManager &SceneManager::Get()
{
    static SceneManager instance;
    return instance;
}

TEResult<TERef<Scene>, TEString> SceneManager::LoadScene(const TEString &filepath, SceneLoadMode mode)
{
    if (!TEFileSystem::Exists(filepath))
    {
        return TEResult<TERef<Scene>, TEString>(TEString("Scene file does not exist: " + filepath));
    }

    if (OnBeginLoadingScene)
    {
        OnBeginLoadingScene(filepath);
    }
    if (OnLoadingProgress)
    {
        OnLoadingProgress(0.1f, "Opening scene file");
    }

    TEString sceneName = filepath.GetFilename();
    auto newScene = CreateRef<Scene>(sceneName);
    newScene->SetAssetPath(filepath);

    if (OnLoadingProgress)
    {
        OnLoadingProgress(0.4f, "Deserializing entities and components");
    }

    SceneSerializer serializer(newScene);
    if (!serializer.Deserialize(filepath))
    {
        return TEResult<TERef<Scene>, TEString>(TEString("Failed to deserialize scene from: " + filepath));
    }

    if (mode == SceneLoadMode::Single)
    {
        UnloadAllScenes();
        m_LoadedScenes.Add(newScene);
        SetActiveScene(newScene);
    }
    else
    {
        m_LoadedScenes.Add(newScene);
        if (!m_ActiveScene)
        {
            SetActiveScene(newScene);
        }
    }

    if (OnLoadingProgress)
    {
        OnLoadingProgress(1.0f, "Scene loaded");
    }

    if (OnSceneLoaded)
    {
        OnSceneLoaded(newScene);
    }

    TE_CORE_INFO("SceneManager: Loaded scene '{0}' (Mode: {1})", filepath.c_str(),
                 mode == SceneLoadMode::Single ? "Single" : "Additive");

    return TEResult<TERef<Scene>, TEString>(newScene);
}

TEResult<TERef<Scene>, TEString> SceneManager::CreateNewScene(const TEString &name, SceneLoadMode mode)
{
    auto newScene = CreateRef<Scene>(name.empty() ? "Untitled" : name);

    if (mode == SceneLoadMode::Single)
    {
        UnloadAllScenes();
        m_LoadedScenes.Add(newScene);
        SetActiveScene(newScene);
    }
    else
    {
        m_LoadedScenes.Add(newScene);
        if (!m_ActiveScene)
        {
            SetActiveScene(newScene);
        }
    }

    if (OnSceneLoaded)
    {
        OnSceneLoaded(newScene);
    }

    return TEResult<TERef<Scene>, TEString>(newScene);
}

bool SceneManager::UnloadScene(const TEString &filepath)
{
    for (size_t i = 0; i < m_LoadedScenes.Size(); ++i)
    {
        if (m_LoadedScenes[i] && (m_LoadedScenes[i]->GetAssetPath() == filepath || m_LoadedScenes[i]->GetName() == filepath))
        {
            auto sceneToUnload = m_LoadedScenes[i];
            m_LoadedScenes.RemoveAt(i);

            if (m_ActiveScene == sceneToUnload)
            {
                auto oldScene = m_ActiveScene;
                m_ActiveScene = m_LoadedScenes.IsEmpty() ? nullptr : m_LoadedScenes[0];
                if (OnActiveSceneChanged)
                {
                    OnActiveSceneChanged(oldScene, m_ActiveScene);
                }
            }

            if (OnSceneUnloaded)
            {
                OnSceneUnloaded(sceneToUnload);
            }

            TE_CORE_INFO("SceneManager: Unloaded scene '{0}'", filepath.c_str());
            return true;
        }
    }
    return false;
}

bool SceneManager::UnloadScene(const TERef<Scene> &scene)
{
    if (!scene)
        return false;

    for (size_t i = 0; i < m_LoadedScenes.Size(); ++i)
    {
        if (m_LoadedScenes[i] == scene)
        {
            m_LoadedScenes.RemoveAt(i);

            if (m_ActiveScene == scene)
            {
                auto oldScene = m_ActiveScene;
                m_ActiveScene = m_LoadedScenes.IsEmpty() ? nullptr : m_LoadedScenes[0];
                if (OnActiveSceneChanged)
                {
                    OnActiveSceneChanged(oldScene, m_ActiveScene);
                }
            }

            if (OnSceneUnloaded)
            {
                OnSceneUnloaded(scene);
            }

            TE_CORE_INFO("SceneManager: Unloaded scene '{0}'", scene->GetName().c_str());
            return true;
        }
    }
    return false;
}

void SceneManager::UnloadAllScenes()
{
    auto scenesToUnload = m_LoadedScenes;
    m_LoadedScenes.Clear();
    auto oldActive = m_ActiveScene;
    m_ActiveScene = nullptr;

    for (auto &s : scenesToUnload)
    {
        if (OnSceneUnloaded && s)
        {
            OnSceneUnloaded(s);
        }
    }

    if (oldActive && OnActiveSceneChanged)
    {
        OnActiveSceneChanged(oldActive, nullptr);
    }
}

void SceneManager::SetActiveScene(const TERef<Scene> &scene)
{
    if (m_ActiveScene != scene)
    {
        auto oldScene = m_ActiveScene;
        m_ActiveScene = scene;
        if (OnActiveSceneChanged)
        {
            OnActiveSceneChanged(oldScene, m_ActiveScene);
        }
    }
}

bool SceneManager::IsSceneLoaded(const TEString &filepath) const
{
    return FindLoadedScene(filepath) != nullptr;
}

TERef<Scene> SceneManager::FindLoadedScene(const TEString &filepath) const
{
    for (const auto &scene : m_LoadedScenes)
    {
        if (scene && (scene->GetAssetPath() == filepath || scene->GetName() == filepath))
        {
            return scene;
        }
    }
    return nullptr;
}

void SceneManager::StartTransition(SceneTransitionType type, float duration, const TEString &targetScenePath, SceneLoadMode targetMode)
{
    m_CurrentTransition.Type = type;
    m_CurrentTransition.Duration = duration > 0.0f ? duration : 0.001f;
    m_CurrentTransition.ElapsedTime = 0.0f;
    m_CurrentTransition.TargetScenePath = targetScenePath;
    m_CurrentTransition.TargetLoadMode = targetMode;
    m_CurrentTransition.IsActive = true;
    m_CurrentTransition.MidpointTriggered = false;

    TE_CORE_INFO("SceneManager: Started transition (Type: {0}, Duration: {1}s, Target: '{2}')",
                 static_cast<int>(type), duration, targetScenePath.c_str());
}

void SceneManager::Update(float deltaTime)
{
    if (!m_CurrentTransition.IsActive)
        return;

    m_CurrentTransition.ElapsedTime += deltaTime;

    // At midpoint (50%), load the target scene if specified
    if (!m_CurrentTransition.MidpointTriggered && m_CurrentTransition.ElapsedTime >= (m_CurrentTransition.Duration * 0.5f))
    {
        m_CurrentTransition.MidpointTriggered = true;
        if (!m_CurrentTransition.TargetScenePath.empty())
        {
            LoadScene(m_CurrentTransition.TargetScenePath, m_CurrentTransition.TargetLoadMode);
        }
    }

    if (m_CurrentTransition.ElapsedTime >= m_CurrentTransition.Duration)
    {
        auto completedType = m_CurrentTransition.Type;
        m_CurrentTransition.IsActive = false;
        m_CurrentTransition.ElapsedTime = m_CurrentTransition.Duration;

        if (OnTransitionCompleted)
        {
            OnTransitionCompleted(completedType);
        }

        TE_CORE_INFO("SceneManager: Transition completed.");
    }
}

// -----------------------------------------------------------------------------
// Declarative Function Auto-Registrations via TE_FUNCTION
// -----------------------------------------------------------------------------
TE_FUNCTION("SceneManager.LoadScene", &SceneManager::LoadSceneByName)
TE_FUNCTION("SceneManager.CreateNewScene", &SceneManager::CreateSceneByName)
TE_FUNCTION("SceneManager.UnloadScene", &SceneManager::CloseScene)
TE_FUNCTION("SceneManager.UnloadAllScenes", &SceneManager::CloseAllScenes)
TE_FUNCTION("SceneManager.GetActiveSceneName", &SceneManager::GetActiveSceneName)
TE_FUNCTION("SceneManager.IsSceneLoaded", &SceneManager::IsSceneOpen)
TE_FUNCTION("SceneManager.GetLoadedSceneCount", &SceneManager::GetLoadedCount)
TE_FUNCTION("SceneManager.StartTransition", &SceneManager::TriggerTransition)
TE_FUNCTION("SceneManager.IsTransitioning", &SceneManager::IsTransitionActive)
TE_FUNCTION("SceneManager.GetTransitionProgress", &SceneManager::GetCurrentTransitionProgress)
TE_FUNCTION("SceneManager.GetTransitionAlpha", &SceneManager::GetCurrentTransitionAlpha)

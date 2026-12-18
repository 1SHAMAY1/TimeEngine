#include "PreRequisites.h"
#include "EditorMode.hpp"
#include "Threading/Threading.hpp"
#include "TimeGUI.hpp"

static TEMutex s_EditorModeRegistryMutex;

EditorModeRegistry &EditorModeRegistry::Instance()
{
    static EditorModeRegistry instance;
    return instance;
}

void EditorModeRegistry::RegisterModeInternal(TEScope<EditorMode> mode)
{
    if (mode)
    {
        TELockGuard<TEMutex> lock(s_EditorModeRegistryMutex);
        Instance().m_Modes.Add(TEMove(mode));
    }
}

void EditorModeRegistry::UnregisterMode(const TEString &name)
{
    auto &instance = Instance();
    if (instance.m_ActiveMode && instance.m_ActiveMode->GetName() == name)
    {
        instance.m_ActiveMode->OnExit();
        instance.m_ActiveMode = nullptr;
    }

    for (size_t i = 0; i < instance.m_Modes.Num();)
    {
        if (instance.m_Modes[i] && instance.m_Modes[i]->GetName() == name)
        {
            instance.m_Modes.RemoveAt(i);
        }
        else
        {
            ++i;
        }
    }
}

void EditorModeRegistry::SetActiveMode(const TEString &name)
{
    auto &instance = Instance();
    if (instance.m_ActiveMode && instance.m_ActiveMode->GetName() == name)
        return;

    for (auto &mode : instance.m_Modes)
    {
        if (mode && mode->GetName() == name)
        {
            if (instance.m_ActiveMode)
                instance.m_ActiveMode->OnExit();
            instance.m_ActiveMode = mode.get();
            if (instance.m_ActiveMode && instance.m_ActiveMode->WantsFullscreenWorkspace())
            {
                TimeGUI::DockBuilderDockWindow(instance.m_ActiveMode->GetWorkspaceWindowName(),
                                               TimeGUI::GetID("MyDockSpace"));
            }
            instance.m_ActiveMode->OnEnter();
            return;
        }
    }
}

EditorMode *EditorModeRegistry::GetActiveMode() { return Instance().m_ActiveMode; }

const TEArray<TEScope<EditorMode>> &EditorModeRegistry::GetModes() { return Instance().m_Modes; }

void EditorModeRegistry::Clear()
{
    auto &instance = Instance();
    if (instance.m_ActiveMode)
    {
        instance.m_ActiveMode->OnExit();
        instance.m_ActiveMode = nullptr;
    }
    instance.m_Modes.Clear();
}

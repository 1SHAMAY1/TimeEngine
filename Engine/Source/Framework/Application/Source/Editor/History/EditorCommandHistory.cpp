#include "PreRequisites.h"
#include "Editor/History/EditorCommandHistory.hpp"

EditorCommandHistory &EditorCommandHistory::Get()
{
    static EditorCommandHistory s_Instance;
    return s_Instance;
}

void EditorCommandHistory::ExecuteCommand(TERef<IEditorCommand> command)
{
    if (!command)
        return;

    // Check if command can merge with top command (e.g. continuous drag)
    if (m_CurrentIndex > 0 && m_CurrentIndex <= m_Commands.Num())
    {
        auto &lastCmd = m_Commands[m_CurrentIndex - 1];
        if (lastCmd && lastCmd->CanMergeWith(command.get()))
        {
            lastCmd->MergeWith(command.get());
            command->Execute();
            if (OnHistoryChanged)
                OnHistoryChanged();
            return;
        }
    }

    // Truncate redo history beyond current index
    if (m_CurrentIndex < m_Commands.Num())
    {
        m_Commands.Resize(m_CurrentIndex);
    }

    // Execute the command
    command->Execute();
    m_Commands.Add(command);
    m_CurrentIndex++;

    // Enforce history depth limit
    if (m_Commands.Num() > m_MaxDepth)
    {
        m_Commands.RemoveAt(0);
        m_CurrentIndex--;
    }

    if (OnHistoryChanged)
        OnHistoryChanged();
}

bool EditorCommandHistory::Undo()
{
    if (!CanUndo())
        return false;

    m_CurrentIndex--;
    m_Commands[m_CurrentIndex]->Undo();

    if (OnHistoryChanged)
        OnHistoryChanged();

    return true;
}

bool EditorCommandHistory::Redo()
{
    if (!CanRedo())
        return false;

    m_Commands[m_CurrentIndex]->Redo();
    m_CurrentIndex++;

    if (OnHistoryChanged)
        OnHistoryChanged();

    return true;
}

bool EditorCommandHistory::CanUndo() const
{
    return m_CurrentIndex > 0;
}

bool EditorCommandHistory::CanRedo() const
{
    return m_CurrentIndex < m_Commands.Num();
}

void EditorCommandHistory::JumpToIndex(size_t targetIndex)
{
    if (targetIndex > m_Commands.Num())
        targetIndex = m_Commands.Num();

    while (m_CurrentIndex > targetIndex)
    {
        Undo();
    }
    while (m_CurrentIndex < targetIndex)
    {
        Redo();
    }
}

void EditorCommandHistory::Clear()
{
    m_Commands.Clear();
    m_CurrentIndex = 0;

    if (OnHistoryChanged)
        OnHistoryChanged();
}

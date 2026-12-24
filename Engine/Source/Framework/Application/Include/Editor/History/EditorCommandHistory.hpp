#pragma once
#include "PreRequisites.h"
#include "Editor/History/IEditorCommand.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEFunction.hpp"

class TE_API EditorCommandHistory
{
public:
    static EditorCommandHistory &Get();

    void ExecuteCommand(TERef<IEditorCommand> command);
    bool Undo();
    bool Redo();

    bool CanUndo() const;
    bool CanRedo() const;

    void JumpToIndex(size_t index);
    void Clear();

    size_t GetCurrentIndex() const { return m_CurrentIndex; }
    size_t GetCommandCount() const { return m_Commands.Num(); }
    const TEArray<TERef<IEditorCommand>> &GetCommands() const { return m_Commands; }

    void SetMaxHistoryDepth(size_t maxDepth) { m_MaxDepth = maxDepth; }
    size_t GetMaxHistoryDepth() const { return m_MaxDepth; }

    TEFunction<void()> OnHistoryChanged;

private:
    EditorCommandHistory() = default;

    TEArray<TERef<IEditorCommand>> m_Commands;
    size_t m_CurrentIndex = 0; // Index in command list (0 means nothing executed, 1 means command[0] executed)
    size_t m_MaxDepth = 100;
};

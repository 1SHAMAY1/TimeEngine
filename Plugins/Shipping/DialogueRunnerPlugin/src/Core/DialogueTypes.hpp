#pragma once

#include "Core.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "Reflection/TEReflection.hpp"
#include <cstdint>

enum class EDialogueLifecycleState : uint8_t
{
    Idle = 0,
    Running,
    Paused,
    Finished,
    Stopped
};

TE_STRUCT()
struct TE_API DialogueAuthor
{
    GENERATED_STRUCT_BODY(DialogueAuthor)

    TE_PROPERTY(DisplayName = "Author ID", Category = "Author")
    uint64_t AuthorID = 0;

    TE_PROPERTY(DisplayName = "Display Name", Category = "Author")
    TEString DisplayName;

    TE_PROPERTY(DisplayName = "Tag", Category = "Author")
    TEString Tag;

    TE_PROPERTY(DisplayName = "Color (ARGB)", Category = "Author")
    uint32_t ColorARGB = 0xFF54A0FF;
};

TE_STRUCT()
struct TE_API DialogueBranch
{
    GENERATED_STRUCT_BODY(DialogueBranch)

    TE_PROPERTY(DisplayName = "Branch ID", Category = "Branch")
    uint64_t BranchID = 0;

    TE_PROPERTY(DisplayName = "Label", Category = "Branch")
    TEString Label;

    TE_PROPERTY(DisplayName = "Input Action", Category = "Input")
    TEString InputAction;

    TE_PROPERTY(DisplayName = "Target State ID", Category = "Branch")
    uint64_t TargetStateID = 0;

    TE_PROPERTY(DisplayName = "Condition TScript", Category = "TScript")
    TEString ConditionTScript;

    TE_PROPERTY(DisplayName = "OnSelect TScript", Category = "TScript")
    TEString OnSelectTScript;
};

TE_STRUCT()
struct TE_API DialogueState
{
    GENERATED_STRUCT_BODY(DialogueState)

    TE_PROPERTY(DisplayName = "State ID", Category = "State")
    uint64_t StateID = 0;

    TE_PROPERTY(DisplayName = "Author ID", Category = "State")
    uint64_t AuthorID = 0;

    TE_PROPERTY(DisplayName = "Dialogue Text", Category = "State")
    TEString Text;

    TE_PROPERTY(DisplayName = "OnEnter TScript", Category = "TScript")
    TEString OnEnterTScript;

    TE_PROPERTY(DisplayName = "OnExit TScript", Category = "TScript")
    TEString OnExitTScript;

    TE_PROPERTY(DisplayName = "Branches", Category = "Branching")
    TEArray<DialogueBranch> Branches;
};

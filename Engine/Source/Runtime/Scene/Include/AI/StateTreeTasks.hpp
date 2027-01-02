#pragma once

#include "PreRequisites.h"
#include "AI/StateTreeNodes.hpp"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"

// Pure reflected POD task parameter structs (zero virtuals, zero IStateTask hierarchy).
// All built-in tasks self-register into StateTreeNodeRegistry in StateTreeTasks.cpp;
// game C++ modules and plugins register additional tasks via TE_REGISTER_STATETREE_TASK
// or StateTreeNodeRegistry::RegisterTask without modifying engine code.

// 1. Move to position task (via NavigationAgent2DComponent)
TE_STRUCT()
struct TE_API STMoveToPositionTask
{
    GENERATED_BODY(STMoveToPositionTask)

    TE_PROPERTY(DisplayName = "Target Position")
    TEVector2 TargetPosition = {0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Patrol Mode")
    bool bPatrolMode = false;
};

// 2. Move to entity task
TE_STRUCT()
struct TE_API STMoveToEntityTask
{
    GENERATED_BODY(STMoveToEntityTask)

    TE_PROPERTY(DisplayName = "Target Entity ID")
    uint64_t TargetEntityID = 0;

    TE_PROPERTY(DisplayName = "Target Entity Name")
    TEString TargetEntityName = "";
};

// 3. Play animation task
TE_STRUCT()
struct TE_API STPlayAnimationTask
{
    GENERATED_BODY(STPlayAnimationTask)

    TE_PROPERTY(DisplayName = "Clip Name")
    TEString ClipName = "idle";
};

// 4. Wait task
TE_STRUCT()
struct TE_API STWaitTask
{
    GENERATED_BODY(STWaitTask)

    TE_PROPERTY(DisplayName = "Duration", ClampMin = 0.0)
    float Duration = 1.0f;

    float Elapsed = 0.0f;
};

// 5. Look at task
TE_STRUCT()
struct TE_API STLookAtTask
{
    GENERATED_BODY(STLookAtTask)

    TE_PROPERTY(DisplayName = "Target Entity ID")
    uint64_t TargetEntityID = 0;
};

// 6. Play sound task
TE_STRUCT()
struct TE_API STPlaySoundTask
{
    GENERATED_BODY(STPlaySoundTask)

    TE_PROPERTY(DisplayName = "Sound Clip")
    TEString SoundClip = "";
};

// 7. Execute TScript task
TE_STRUCT()
struct TE_API STExecuteTScriptTask
{
    GENERATED_BODY(STExecuteTScriptTask)

    TE_PROPERTY(DisplayName = "Script Path")
    TEString ScriptPath = "";

    TE_PROPERTY(DisplayName = "Function Name")
    TEString FunctionName = "tick_task";
};

// 8. Set tag task
TE_STRUCT()
struct TE_API STSetTagTask
{
    GENERATED_BODY(STSetTagTask)

    TE_PROPERTY(DisplayName = "Add Tag")
    TEString AddTag = "";

    TE_PROPERTY(DisplayName = "Remove Tag")
    TEString RemoveTag = "";
};

// 9. Debug print log task
TE_STRUCT()
struct TE_API STDebugLogTask
{
    GENERATED_BODY(STDebugLogTask)

    TE_PROPERTY(DisplayName = "Message")
    TEString Message = "StateTree Debug Log";
};

TE_API TEArray<TEString> GetRegisteredStateTaskTypes();
TE_API StateTreeTaskInstance CreateStateTaskByType(const TEString &typeName);

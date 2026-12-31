#pragma once

#include "PreRequisites.h"
#include "AI/StateTreeNodes.hpp"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"

// Pure reflected POD condition parameter structs (zero virtuals, zero IStateCondition hierarchy).
// All built-in conditions self-register into StateTreeNodeRegistry in StateTreeConditions.cpp;
// game C++ modules and plugins register custom conditions via TE_REGISTER_STATETREE_CONDITION
// or StateTreeNodeRegistry::RegisterCondition without modifying engine code.

// 1. Distance condition
TE_STRUCT()
struct TE_API STDistanceCondition
{
    GENERATED_BODY(STDistanceCondition)

    TE_PROPERTY(DisplayName = "Target Entity Name")
    TEString TargetEntityName = "Player";

    TE_PROPERTY(DisplayName = "Target Entity ID")
    uint64_t TargetEntityID = 0;

    TE_PROPERTY(DisplayName = "Min Distance", ClampMin = 0.0)
    float MinDistance = 0.0f;

    TE_PROPERTY(DisplayName = "Max Distance", ClampMin = 0.0)
    float MaxDistance = 1000000.0f;
};

// 2. Health condition
TE_STRUCT()
struct TE_API STHealthCondition
{
    GENERATED_BODY(STHealthCondition)

    TE_PROPERTY(DisplayName = "Min Health")
    float MinHealth = 0.0f;

    TE_PROPERTY(DisplayName = "Max Health")
    float MaxHealth = 1000.0f;
};

// 3. Has tag condition
TE_STRUCT()
struct TE_API STHasTagCondition
{
    GENERATED_BODY(STHasTagCondition)

    TE_PROPERTY(DisplayName = "Tag Path")
    TEString TagPath = "";

    TE_PROPERTY(DisplayName = "Check Target Entity")
    bool bTargetEntity = false;
};

// 4. Has line of sight condition
TE_STRUCT()
struct TE_API STHasLineOfSightCondition
{
    GENERATED_BODY(STHasLineOfSightCondition)

    TE_PROPERTY(DisplayName = "Target Entity Name")
    TEString TargetEntityName = "Player";

    TE_PROPERTY(DisplayName = "Target Entity ID")
    uint64_t TargetEntityID = 0;
};

// 5. Timer condition
TE_STRUCT()
struct TE_API STTimerCondition
{
    GENERATED_BODY(STTimerCondition)

    TE_PROPERTY(DisplayName = "Required Duration", ClampMin = 0.0)
    float RequiredDuration = 1.0f;
};

// 6. TScript condition
TE_STRUCT()
struct TE_API STTScriptCondition
{
    GENERATED_BODY(STTScriptCondition)

    TE_PROPERTY(DisplayName = "Function Name")
    TEString FunctionName = "can_transition";
};

TE_API TEArray<TEString> GetRegisteredStateConditionTypes();
TE_API StateTreeConditionInstance CreateStateConditionByType(const TEString &typeName);

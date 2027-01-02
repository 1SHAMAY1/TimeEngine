#pragma once

#include "PreRequisites.h"
#include "InputAction.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

// Custom Input Binding codes including Keyboard, Mouse Buttons, and Mouse Axes
enum class EInputBindingType : uint8
{
    Keyboard = 0,
    MouseButton = 1,
    MouseAxis = 2
};

struct InputModifier
{
    bool ScaleNegate = false;
    float32 Multiplier = 1.0f;
    float32 Deadzone = 0.05f;
};

struct ActionKeyMapping
{
    InputAction Action;
    EInputBindingType BindingType = EInputBindingType::Keyboard;
    uint32 Code = 0; // KeyCode or MouseCode or MouseAxisIndex (0: Mouse X, 1: Mouse Y, 2: Mouse Scroll)
    bool IsRemappable = true;
    InputModifier Modifier;
};

// Pure-data InputMappingContext asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API InputMappingContext
{
    GENERATED_BODY(InputMappingContext)

    TE_PROPERTY(DisplayName = "Context Name")
    TEString ContextName = "NewInputMappingContext";

    TEArray<ActionKeyMapping> Mappings;

    InputMappingContext() = default;
    explicit InputMappingContext(const TEString &name) : ContextName(name) {}

    void AddMapping(const ActionKeyMapping &mapping) { Mappings.Add(mapping); }
    void RemoveMapping(size_t index) { Mappings.RemoveAt(index); }

    bool SaveToFile(const TEString &filepath) const { return SaveToFile(*this, filepath); }
    bool LoadFromFile(const TEString &filepath) { return LoadFromFile(*this, filepath); }

    static bool SaveToFile(const InputMappingContext &asset, const TEString &filepath);
    static bool LoadFromFile(InputMappingContext &outAsset, const TEString &filepath);
};

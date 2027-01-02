#pragma once

#include "ComponentRegistry.hpp"
#include "GameplayTagContainer.hpp"
#include "GameplayTagWidgets.hpp"

class GameplayTagComponent
{
public:
    GameplayTagContainer Container;

    GameplayTagComponent() = default;

    inline static const TEStringView StaticClassName = "GameplayTagComponent";

    // Query tag hierarchy
    bool HasTag(const TEString &tagString) const { return Container.HasTag(tagString); }

    bool has_tag(const TEString &tagString) const { return HasTag(tagString); }

    bool HasTagExact(const TEString &tagString) const { return Container.HasTagExact(tagString); }

    void AddTag(const TEString &tagString) { Container.AddTag(tagString); }

    void RemoveTag(const TEString &tagString) { Container.RemoveTag(tagString); }

    void OnDrawInspector() { DrawGameplayTagContainerWidget("Gameplay Tags", Container); }
};

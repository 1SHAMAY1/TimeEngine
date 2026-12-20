#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"

class DialogueComponent : public TComponent
{
public:
    GENERATED_BODY(DialogueComponent)

    TE_PROPERTY(TEString, StoryAssetPath, "Story Asset Path", "")
    TE_PROPERTY(TEString, InitialKnot, "Initial Knot / Entry", "")
    TE_PROPERTY(TEString, SpeakerName, "Speaker Name", "NPC")
    TE_PROPERTY(bool, bAutoTrigger, "Auto Trigger On Proximity", false)
    TE_PROPERTY(float, InteractionDistance, "Interaction Distance", 3.0f)
    TE_PROPERTY(bool, bIsActive, "Is Active", true)

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(DialogueComponent, "Dialogue Component")
TE_REGISTER_PROPERTY(DialogueComponent, TEString, StoryAssetPath, "Story Asset Path")
TE_REGISTER_PROPERTY(DialogueComponent, TEString, InitialKnot, "Initial Knot / Entry")
TE_REGISTER_PROPERTY(DialogueComponent, TEString, SpeakerName, "Speaker Name")
TE_REGISTER_PROPERTY(DialogueComponent, bool, bAutoTrigger, "Auto Trigger On Proximity")
TE_REGISTER_PROPERTY(DialogueComponent, float, InteractionDistance, "Interaction Distance")
TE_REGISTER_PROPERTY(DialogueComponent, bool, bIsActive, "Is Active")
#endif

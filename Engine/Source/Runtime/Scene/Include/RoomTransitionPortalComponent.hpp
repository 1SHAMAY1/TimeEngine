#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "SceneManager.hpp"
#include "EngineTypes/TEString.hpp"

class TE_API RoomTransitionPortalComponent : public TComponent
{
public:
    GENERATED_BODY(RoomTransitionPortalComponent)

    T_PROPERTY(TEString, TargetRoomID, "Target Room ID", "")
    T_PROPERTY(TEString, TargetScenePath, "Target Scene Path", "")
    T_PROPERTY(TEString, TargetSpawnTag, "Target Spawn Tag", "Default")
    T_PROPERTY(int, TransitionTypeIndex, "Transition Type (0=None,1=Fade,2=Cross,3=Wipe)", 1)
    T_PROPERTY(float, TransitionDuration, "Transition Duration (s)", 0.35f)
    T_PROPERTY(bool, bRequireInteract, "Require Interact", false)

    RoomTransitionPortalComponent() = default;
    virtual ~RoomTransitionPortalComponent() override = default;

    SceneTransitionType GetTransitionType() const
    {
        switch (TransitionTypeIndex)
        {
        case 1: return SceneTransitionType::Fade;
        case 2: return SceneTransitionType::Crossfade;
        case 3: return SceneTransitionType::Wipe;
        default: return SceneTransitionType::None;
        }
    }

    bool IsConfigured() const
    {
        return !TargetRoomID.IsEmpty() || !TargetScenePath.IsEmpty();
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(RoomTransitionPortalComponent, "Room Transition Portal")
T_REGISTER_PROPERTY(RoomTransitionPortalComponent, TEString, TargetRoomID, "Target Room ID")
T_REGISTER_PROPERTY(RoomTransitionPortalComponent, TEString, TargetScenePath, "Target Scene Path")
T_REGISTER_PROPERTY(RoomTransitionPortalComponent, TEString, TargetSpawnTag, "Target Spawn Tag")
T_REGISTER_PROPERTY(RoomTransitionPortalComponent, int, TransitionTypeIndex, "Transition Type")
T_REGISTER_PROPERTY(RoomTransitionPortalComponent, float, TransitionDuration, "Transition Duration (s)")
T_REGISTER_PROPERTY(RoomTransitionPortalComponent, bool, bRequireInteract, "Require Interact")
T_REGISTER_PRESET(RoomTransitionPortalComponent, "Room Portal", "World",
                  [](EntityID id, EntityManager *em) { em->AddComponent<RoomTransitionPortalComponent>(id); })
#endif

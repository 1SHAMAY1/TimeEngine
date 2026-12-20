#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

class TE_API RoomVolumeComponent : public TComponent
{
public:
    GENERATED_BODY(RoomVolumeComponent)

    T_PROPERTY(TEString, RoomID, "Room ID", "room_01")
    T_PROPERTY(TEString, BiomeTag, "Biome Tag", "Default")
    T_PROPERTY(TEString, MusicCue, "Music Cue", "")
    T_PROPERTY(TEVector2, MinBounds, "Min Bounds", TEVector2(-16.0f, -16.0f))
    T_PROPERTY(TEVector2, MaxBounds, "Max Bounds", TEVector2(16.0f, 16.0f))
    T_PROPERTY(bool, bOverrideCameraBounds, "Override Camera Bounds", true)

    TEArray<TEString> AdjacentRoomIDs;

    RoomVolumeComponent() = default;
    virtual ~RoomVolumeComponent() override = default;

    bool ContainsPoint(const TEVector2 &worldPos) const
    {
        return worldPos.x >= MinBounds.x && worldPos.x <= MaxBounds.x &&
               worldPos.y >= MinBounds.y && worldPos.y <= MaxBounds.y;
    }

    TEVector2 GetCenter() const
    {
        return TEVector2((MinBounds.x + MaxBounds.x) * 0.5f, (MinBounds.y + MaxBounds.y) * 0.5f);
    }

    TEVector2 GetSize() const
    {
        return TEVector2(MaxBounds.x - MinBounds.x, MaxBounds.y - MinBounds.y);
    }

    void AddAdjacentRoom(const TEString &roomID)
    {
        if (roomID.IsEmpty())
            return;
        for (const auto &existing : AdjacentRoomIDs)
        {
            if (existing == roomID)
                return;
        }
        AdjacentRoomIDs.Add(roomID);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(RoomVolumeComponent, "Room Volume Component")
T_REGISTER_PROPERTY(RoomVolumeComponent, TEString, RoomID, "Room ID")
T_REGISTER_PROPERTY(RoomVolumeComponent, TEString, BiomeTag, "Biome Tag")
T_REGISTER_PROPERTY(RoomVolumeComponent, TEString, MusicCue, "Music Cue")
T_REGISTER_PROPERTY(RoomVolumeComponent, TEVector2, MinBounds, "Min Bounds")
T_REGISTER_PROPERTY(RoomVolumeComponent, TEVector2, MaxBounds, "Max Bounds")
T_REGISTER_PROPERTY(RoomVolumeComponent, bool, bOverrideCameraBounds, "Override Camera Bounds")
T_REGISTER_PRESET(RoomVolumeComponent, "Room Volume", "World",
                  [](EntityID id, EntityManager *em) { em->AddComponent<RoomVolumeComponent>(id); })
#endif

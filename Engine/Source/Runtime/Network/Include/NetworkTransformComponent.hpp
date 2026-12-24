#pragma once

#include "PreRequisites.h"
#include "TComponent.hpp"
#include "MathUtils.hpp"
#include "BitStream.hpp"

struct TransformSnapshot
{
    uint32_t Tick = 0;
    float Timestamp = 0.0f;
    TEVector2 Position2D = {0.0f, 0.0f};
    TEVector Position3D = {0.0f, 0.0f, 0.0f};
    float RotationAngle = 0.0f;
    TEVector2 Velocity2D = {0.0f, 0.0f};
};

class TE_API NetworkTransformComponent : public TComponent
{
public:
    TEVector2 Position2D = {0.0f, 0.0f};
    float RotationAngle = 0.0f;
    TEVector2 Velocity2D = {0.0f, 0.0f};

    bool Is3DMode = false;
    TEVector Position3D = {0.0f, 0.0f, 0.0f};

    TEArray<TransformSnapshot> SnapshotBuffer;
    float InterpolationBackTime = 0.1f;

    void UpdateInterpolation(float deltaTime)
    {
        if (SnapshotBuffer.Size() < 2)
            return;

        const auto &p0 = SnapshotBuffer[0];
        const auto &p1 = SnapshotBuffer[1];
        float alpha = 0.5f;
        Position2D = ::Lerp(p0.Position2D, p1.Position2D, alpha);
        RotationAngle = ::Lerp(p0.RotationAngle, p1.RotationAngle, alpha);
    }

    void Serialize(BitStreamWriter &writer) const
    {
        writer.WriteBit(Is3DMode);
        if (!Is3DMode)
        {
            writer.WriteQuantizedVector2(Position2D, TEVector2(-10000.0f, -10000.0f), TEVector2(10000.0f, 10000.0f),
                                         16);
            writer.WriteValue<float>(RotationAngle);
            writer.WriteQuantizedVector2(Velocity2D, TEVector2(-2000.0f, -2000.0f), TEVector2(2000.0f, 2000.0f), 12);
        }
        else
        {
            writer.WriteQuantizedVector3(Position3D, TEVector(-10000.0f), TEVector(10000.0f), 16);
        }
    }

    void Deserialize(BitStreamReader &reader, uint32_t currentTick)
    {
        Is3DMode = reader.ReadBit();
        TransformSnapshot snap;
        snap.Tick = currentTick;
        if (!Is3DMode)
        {
            snap.Position2D =
                reader.ReadQuantizedVector2(TEVector2(-10000.0f, -10000.0f), TEVector2(10000.0f, 10000.0f), 16);
            snap.RotationAngle = reader.ReadValue<float>();
            snap.Velocity2D =
                reader.ReadQuantizedVector2(TEVector2(-2000.0f, -2000.0f), TEVector2(2000.0f, 2000.0f), 12);
            Position2D = snap.Position2D;
            RotationAngle = snap.RotationAngle;
            Velocity2D = snap.Velocity2D;
        }
        else
        {
            snap.Position3D = reader.ReadQuantizedVector3(TEVector(-10000.0f), TEVector(10000.0f), 16);
            Position3D = snap.Position3D;
        }

        SnapshotBuffer.PushBack(snap);
        if (SnapshotBuffer.Size() > 16)
        {
            SnapshotBuffer.EraseAt(0);
        }
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
    inline static const TEString StaticClassName = "NetworkTransformComponent";
};

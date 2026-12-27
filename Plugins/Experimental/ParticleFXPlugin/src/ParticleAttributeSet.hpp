#pragma once
#include "EngineTypes/TEArray.hpp"
#include "ParticleTypes.hpp"
#include "PreRequisites.h"

// Cache-friendly DOD Structure-of-Arrays particle pool with O(1) swap-and-pop and zero per-frame heap allocs.
// Optional trail history ring buffers and PhysicsWorld body handles allocate 0 bytes unless enabled.
class ParticleAttributeSet
{
public:
    void Reserve(uint32 capacity);
    void EnableTrailHistory(uint32 maxPoints);
    void EnablePhysicsHandles(bool enable);
    void Clear();

    // Returns index of newly allocated particle, or -1 if at hard capacity
    int32 SpawnOne();
    // O(1) swap-and-pop kill (returns the displaced physics body handle via outKilledBodyID if non-null)
    void Kill(uint32 index, uint32 *outKilledBodyID = nullptr);

    // Compact per-particle trail ring buffer (0 = newest sample, count-1 = oldest sample)
    uint32 GetTrailMaxPoints() const { return m_TrailMaxPoints; }
    void InitTrail(uint32 index, float32 x, float32 y);
    void PushTrailPoint(uint32 index, float32 x, float32 y);
    uint8 GetTrailPointCount(uint32 index) const;
    bool GetTrailPoint(uint32 index, uint32 ageOffset, float32 &outX, float32 &outY) const;

    bool HasPhysicsHandles() const { return m_PhysicsEnabled; }
    uint32 GetCount() const { return m_Count; }
    uint32 GetCapacity() const { return m_Capacity; }

    // Contiguous SoA channels
    TEArray<float32> PosX;
    TEArray<float32> PosY;
    TEArray<float32> VelX;
    TEArray<float32> VelY;
    TEArray<float32> Age;
    TEArray<float32> MaxAge;
    TEArray<float32> Size;
    TEArray<float32> SizeScale;
    TEArray<float32> Rotation;
    TEArray<float32> AngularVel;
    TEArray<float32> ColorR;
    TEArray<float32> ColorG;
    TEArray<float32> ColorB;
    TEArray<float32> ColorA;
    TEArray<float32> ColorTintR;
    TEArray<float32> ColorTintG;
    TEArray<float32> ColorTintB;
    TEArray<float32> ColorTintA;
    TEArray<float32> FlipBookFrame;
    TEArray<float32> Custom0;
    TEArray<float32> Custom1;

    // Optional flat SoA trail history buffer (capacity * m_TrailMaxPoints)
    TEArray<float32> TrailX;
    TEArray<float32> TrailY;
    TEArray<uint8> TrailHead;
    TEArray<uint8> TrailCount;

    // Optional PhysicsWorld body ID handle per live particle (0 = none)
    TEArray<uint32> PhysicsBodyID;

private:
    uint32 m_Count = 0;
    uint32 m_Capacity = 0;
    uint32 m_TrailMaxPoints = 0;
    bool m_PhysicsEnabled = false;
};

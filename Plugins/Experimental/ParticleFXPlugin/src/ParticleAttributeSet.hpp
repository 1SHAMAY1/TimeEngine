#pragma once
#include "EngineTypes/TEArray.hpp"
#include "ParticleTypes.hpp"
#include "PreRequisites.h"

// Cache-friendly DOD Structure-of-Arrays particle pool with O(1) swap-and-pop and zero per-frame heap allocs
class ParticleAttributeSet
{
public:
    void Reserve(uint32 capacity);
    void Clear();

    // Returns index of newly allocated particle, or -1 if at hard capacity
    int32 SpawnOne();
    // O(1) swap-and-pop kill
    void Kill(uint32 index);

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
    TEArray<float32> Rotation;
    TEArray<float32> AngularVel;
    TEArray<float32> ColorR;
    TEArray<float32> ColorG;
    TEArray<float32> ColorB;
    TEArray<float32> ColorA;
    TEArray<float32> FlipBookFrame;
    TEArray<float32> Custom0;
    TEArray<float32> Custom1;

private:
    uint32 m_Count = 0;
    uint32 m_Capacity = 0;
};

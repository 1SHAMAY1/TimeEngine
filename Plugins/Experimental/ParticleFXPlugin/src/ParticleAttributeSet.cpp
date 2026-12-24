#include "PreRequisites.h"
#include "ParticleAttributeSet.hpp"

void ParticleAttributeSet::Reserve(uint32 capacity)
{
    if (capacity <= m_Capacity)
        return;

    m_Capacity = capacity;
    PosX.Resize(capacity);
    PosY.Resize(capacity);
    VelX.Resize(capacity);
    VelY.Resize(capacity);
    Age.Resize(capacity);
    MaxAge.Resize(capacity);
    Size.Resize(capacity);
    Rotation.Resize(capacity);
    AngularVel.Resize(capacity);
    ColorR.Resize(capacity);
    ColorG.Resize(capacity);
    ColorB.Resize(capacity);
    ColorA.Resize(capacity);
    FlipBookFrame.Resize(capacity);
    Custom0.Resize(capacity);
    Custom1.Resize(capacity);
}

void ParticleAttributeSet::Clear() { m_Count = 0; }

int32 ParticleAttributeSet::SpawnOne()
{
    if (m_Count >= m_Capacity)
        return -1;

    uint32 idx = m_Count++;
    PosX[idx] = 0.0f;
    PosY[idx] = 0.0f;
    VelX[idx] = 0.0f;
    VelY[idx] = 0.0f;
    Age[idx] = 0.0f;
    MaxAge[idx] = 1.0f;
    Size[idx] = 8.0f;
    Rotation[idx] = 0.0f;
    AngularVel[idx] = 0.0f;
    ColorR[idx] = 1.0f;
    ColorG[idx] = 1.0f;
    ColorB[idx] = 1.0f;
    ColorA[idx] = 1.0f;
    FlipBookFrame[idx] = 0.0f;
    Custom0[idx] = 0.0f;
    Custom1[idx] = 0.0f;
    return static_cast<int32>(idx);
}

void ParticleAttributeSet::Kill(uint32 index)
{
    if (index >= m_Count || m_Count == 0)
        return;

    uint32 last = m_Count - 1;
    if (index != last)
    {
        PosX[index] = PosX[last];
        PosY[index] = PosY[last];
        VelX[index] = VelX[last];
        VelY[index] = VelY[last];
        Age[index] = Age[last];
        MaxAge[index] = MaxAge[last];
        Size[index] = Size[last];
        Rotation[index] = Rotation[last];
        AngularVel[index] = AngularVel[last];
        ColorR[index] = ColorR[last];
        ColorG[index] = ColorG[last];
        ColorB[index] = ColorB[last];
        ColorA[index] = ColorA[last];
        FlipBookFrame[index] = FlipBookFrame[last];
        Custom0[index] = Custom0[last];
        Custom1[index] = Custom1[last];
    }
    m_Count--;
}

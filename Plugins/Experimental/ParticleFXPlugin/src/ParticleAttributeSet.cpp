#include "PreRequisites.h"
#include "ParticleAttributeSet.hpp"

void ParticleAttributeSet::Reserve(uint32 capacity)
{
    if (capacity <= m_Capacity)
        return;

    const uint32 oldTrailMax = m_TrailMaxPoints;
    m_Capacity = capacity;
    PosX.Resize(capacity);
    PosY.Resize(capacity);
    VelX.Resize(capacity);
    VelY.Resize(capacity);
    Age.Resize(capacity);
    MaxAge.Resize(capacity);
    Size.Resize(capacity);
    SizeScale.Resize(capacity);
    Rotation.Resize(capacity);
    AngularVel.Resize(capacity);
    ColorR.Resize(capacity);
    ColorG.Resize(capacity);
    ColorB.Resize(capacity);
    ColorA.Resize(capacity);
    ColorTintR.Resize(capacity);
    ColorTintG.Resize(capacity);
    ColorTintB.Resize(capacity);
    ColorTintA.Resize(capacity);
    FlipBookFrame.Resize(capacity);
    Custom0.Resize(capacity);
    Custom1.Resize(capacity);

    if (oldTrailMax > 0)
    {
        TrailX.Resize(capacity * oldTrailMax);
        TrailY.Resize(capacity * oldTrailMax);
        TrailHead.Resize(capacity);
        TrailCount.Resize(capacity);
    }
    if (m_PhysicsEnabled)
    {
        PhysicsBodyID.Resize(capacity);
    }
}

void ParticleAttributeSet::EnableTrailHistory(uint32 maxPoints)
{
    const uint32 clamped = maxPoints > kMaxParticleTrailPoints ? kMaxParticleTrailPoints : maxPoints;
    if (clamped == m_TrailMaxPoints)
        return;

    m_TrailMaxPoints = clamped;
    if (clamped == 0)
    {
        TrailX.Clear();
        TrailY.Clear();
        TrailHead.Clear();
        TrailCount.Clear();
        return;
    }

    if (m_Capacity > 0)
    {
        TrailX.Resize(m_Capacity * clamped);
        TrailY.Resize(m_Capacity * clamped);
        TrailHead.Resize(m_Capacity);
        TrailCount.Resize(m_Capacity);
        for (uint32 i = 0; i < m_Count; ++i)
            InitTrail(i, PosX[i], PosY[i]);
    }
}

void ParticleAttributeSet::EnablePhysicsHandles(bool enable)
{
    if (enable == m_PhysicsEnabled)
        return;

    m_PhysicsEnabled = enable;
    if (!enable)
    {
        PhysicsBodyID.Clear();
        return;
    }

    if (m_Capacity > 0)
    {
        PhysicsBodyID.Resize(m_Capacity);
        for (uint32 i = 0; i < m_Capacity; ++i)
            PhysicsBodyID[i] = 0;
    }
}

void ParticleAttributeSet::Clear() { m_Count = 0; }

void ParticleAttributeSet::InitTrail(uint32 index, float32 x, float32 y)
{
    if (m_TrailMaxPoints == 0 || index >= m_Capacity)
        return;

    const uint32 base = index * m_TrailMaxPoints;
    TrailX[base] = x;
    TrailY[base] = y;
    TrailHead[index] = 0;
    TrailCount[index] = 1;
}

void ParticleAttributeSet::PushTrailPoint(uint32 index, float32 x, float32 y)
{
    if (m_TrailMaxPoints == 0 || index >= m_Count)
        return;

    uint8 nextHead = static_cast<uint8>((static_cast<uint32>(TrailHead[index]) + 1u) % m_TrailMaxPoints);
    const uint32 slot = index * m_TrailMaxPoints + nextHead;
    TrailX[slot] = x;
    TrailY[slot] = y;
    TrailHead[index] = nextHead;
    if (TrailCount[index] < m_TrailMaxPoints)
        TrailCount[index] = static_cast<uint8>(TrailCount[index] + 1u);
}

uint8 ParticleAttributeSet::GetTrailPointCount(uint32 index) const
{
    if (m_TrailMaxPoints == 0 || index >= m_Count)
        return 0;
    return TrailCount[index];
}

bool ParticleAttributeSet::GetTrailPoint(uint32 index, uint32 ageOffset, float32 &outX, float32 &outY) const
{
    if (m_TrailMaxPoints == 0 || index >= m_Count)
        return false;
    const uint32 cnt = TrailCount[index];
    if (ageOffset >= cnt)
        return false;

    const uint32 head = TrailHead[index];
    const uint32 ringIdx = (head + m_TrailMaxPoints - ageOffset) % m_TrailMaxPoints;
    const uint32 slot = index * m_TrailMaxPoints + ringIdx;
    outX = TrailX[slot];
    outY = TrailY[slot];
    return true;
}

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
    SizeScale[idx] = 1.0f;
    Rotation[idx] = 0.0f;
    AngularVel[idx] = 0.0f;
    ColorR[idx] = 1.0f;
    ColorG[idx] = 1.0f;
    ColorB[idx] = 1.0f;
    ColorA[idx] = 1.0f;
    ColorTintR[idx] = 1.0f;
    ColorTintG[idx] = 1.0f;
    ColorTintB[idx] = 1.0f;
    ColorTintA[idx] = 1.0f;
    FlipBookFrame[idx] = 0.0f;
    Custom0[idx] = 0.0f;
    Custom1[idx] = 0.0f;
    if (m_TrailMaxPoints > 0)
    {
        TrailHead[idx] = 0;
        TrailCount[idx] = 0;
    }
    if (m_PhysicsEnabled)
    {
        PhysicsBodyID[idx] = 0;
    }
    return static_cast<int32>(idx);
}

void ParticleAttributeSet::Kill(uint32 index, uint32 *outKilledBodyID)
{
    if (index >= m_Count || m_Count == 0)
        return;

    if (outKilledBodyID)
        *outKilledBodyID = m_PhysicsEnabled ? PhysicsBodyID[index] : 0;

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
        SizeScale[index] = SizeScale[last];
        Rotation[index] = Rotation[last];
        AngularVel[index] = AngularVel[last];
        ColorR[index] = ColorR[last];
        ColorG[index] = ColorG[last];
        ColorB[index] = ColorB[last];
        ColorA[index] = ColorA[last];
        ColorTintR[index] = ColorTintR[last];
        ColorTintG[index] = ColorTintG[last];
        ColorTintB[index] = ColorTintB[last];
        ColorTintA[index] = ColorTintA[last];
        FlipBookFrame[index] = FlipBookFrame[last];
        Custom0[index] = Custom0[last];
        Custom1[index] = Custom1[last];

        if (m_TrailMaxPoints > 0)
        {
            const uint32 dstBase = index * m_TrailMaxPoints;
            const uint32 srcBase = last * m_TrailMaxPoints;
            for (uint32 k = 0; k < m_TrailMaxPoints; ++k)
            {
                TrailX[dstBase + k] = TrailX[srcBase + k];
                TrailY[dstBase + k] = TrailY[srcBase + k];
            }
            TrailHead[index] = TrailHead[last];
            TrailCount[index] = TrailCount[last];
        }
        if (m_PhysicsEnabled)
        {
            PhysicsBodyID[index] = PhysicsBodyID[last];
        }
    }
    if (m_PhysicsEnabled)
        PhysicsBodyID[last] = 0;
    m_Count--;
}

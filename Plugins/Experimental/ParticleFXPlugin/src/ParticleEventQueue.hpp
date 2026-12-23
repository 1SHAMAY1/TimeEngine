#pragma once
#include "EngineTypes/TEArray.hpp"
#include "ParticleTypes.hpp"
#include "PreRequisites.h"

class ParticleEventQueue
{
public:
    void Reserve(uint32 maxEvents) { m_Events.Reserve(maxEvents); }
    void Clear() { m_Events.Empty(); }

    void Push(const ParticleEvent &evt)
    {
        if (m_Events.Num() < m_MaxEvents)
            m_Events.Add(evt);
    }

    const TEArray<ParticleEvent> &GetEvents() const { return m_Events; }
    uint32 GetCount() const { return static_cast<uint32>(m_Events.Num()); }

private:
    TEArray<ParticleEvent> m_Events;
    uint32 m_MaxEvents = 512;
};

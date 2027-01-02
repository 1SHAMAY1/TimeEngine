#pragma once

#include "PreRequisites.h"

struct VideoFrameSlot
{
    TEArray<uint8> Pixels;
    uint32 Width = 0;
    uint32 Height = 0;
    uint32 StrideBytes = 0;
    uint64 TimestampNs = 0;
    uint64 FrameIndex = 0;
};

class TE_API VideoFrameRingBuffer
{
public:
    VideoFrameRingBuffer() = default;

    void Initialize(uint32 width, uint32 height, uint32 bytesPerPixel, uint32 slotCount)
    {
        m_Capacity = slotCount > 0 ? slotCount : 3;
        m_WriteIndex = 0;
        m_ReadIndex = 0;
        m_Count = 0;

        m_Slots.Clear();
        const uint64 slotBytes = static_cast<uint64>(width) * static_cast<uint64>(height) * bytesPerPixel;
        for (uint32 i = 0; i < m_Capacity; ++i)
        {
            VideoFrameSlot slot;
            slot.Width = width;
            slot.Height = height;
            slot.StrideBytes = width * bytesPerPixel;
            if (slotBytes > 0)
            {
                slot.Pixels.Resize(static_cast<size_t>(slotBytes));
            }
            m_Slots.Add(TEMove(slot));
        }
    }

    void Reset()
    {
        m_WriteIndex = 0;
        m_ReadIndex = 0;
        m_Count = 0;
    }

    bool IsInitialized() const { return m_Capacity > 0 && !m_Slots.IsEmpty(); }
    uint32 GetCapacity() const { return m_Capacity; }
    uint32 GetQueuedCount() const { return m_Count; }

    VideoFrameSlot *TryAcquireWriteSlot()
    {
        if (!IsInitialized() || m_Count >= m_Capacity)
        {
            return nullptr;
        }
        return &m_Slots[m_WriteIndex];
    }

    void CommitWriteSlot()
    {
        m_WriteIndex = (m_WriteIndex + 1) % m_Capacity;
        ++m_Count;
    }

    const VideoFrameSlot *TryAcquireReadSlot() const
    {
        if (!IsInitialized() || m_Count == 0)
        {
            return nullptr;
        }
        return &m_Slots[m_ReadIndex];
    }

    void ReleaseReadSlot()
    {
        m_ReadIndex = (m_ReadIndex + 1) % m_Capacity;
        --m_Count;
    }

private:
    TEArray<VideoFrameSlot> m_Slots;
    uint32 m_Capacity = 0;
    uint32 m_WriteIndex = 0;
    uint32 m_ReadIndex = 0;
    uint32 m_Count = 0;
};

#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "MathUtils.hpp"

// ============================================================================
// BitStream Writer: High-throughput bit-level serialization & quantization
// ============================================================================
class TE_API BitStreamWriter
{
public:
    BitStreamWriter(size_t initialCapacityBytes = 256)
    {
        m_Buffer.Resize(initialCapacityBytes);
        TEMemory::Zero(m_Buffer.Data(), m_Buffer.Size());
        m_BitPosition = 0;
    }

    // Writes a single bit (0 or 1)
    void WriteBit(bool bit)
    {
        size_t byteIndex = m_BitPosition / 8;
        size_t bitOffset = m_BitPosition % 8;
        if (byteIndex >= m_Buffer.Size())
        {
            size_t oldSize = m_Buffer.Size();
            size_t newSize = oldSize == 0 ? 64 : oldSize * 2;
            m_Buffer.Resize(newSize);
            TEMemory::Zero(m_Buffer.Data() + oldSize, newSize - oldSize);
        }
        if (bit)
            m_Buffer[byteIndex] |= static_cast<uint8_t>(1 << bitOffset);
        else
            m_Buffer[byteIndex] &= static_cast<uint8_t>(~(1 << bitOffset));
        m_BitPosition++;
    }

    // Writes N bits of an integer value
    void WriteBits(uint64_t value, uint32_t numBits)
    {
        for (uint32_t i = 0; i < numBits; ++i)
        {
            WriteBit(((value >> i) & 1) != 0);
        }
    }

    // Writes raw value byte-by-byte safely
    template <typename T> void WriteValue(const T &value)
    {
        const void *valPtr = &value;
        const auto *byteSeq = static_cast<const uint8_t *>(valPtr);
        for (size_t i = 0; i < sizeof(T); ++i)
        {
            for (int b = 0; b < 8; ++b)
            {
                WriteBit(((byteSeq[i] >> b) & 1) != 0);
            }
        }
    }

    // Quantized 2D Vector Compression
    void WriteQuantizedVector2(const TEVector2 &vec, const TEVector2 &minBound, const TEVector2 &maxBound,
                               uint32_t bits = 16)
    {
        float rangeX = maxBound.x - minBound.x;
        float rangeY = maxBound.y - minBound.y;
        float normX = rangeX > 0.0001f ? (vec.x - minBound.x) / rangeX : 0.0f;
        float normY = rangeY > 0.0001f ? (vec.y - minBound.y) / rangeY : 0.0f;
        uint32_t maxVal = (1 << bits) - 1;
        uint32_t quantX = static_cast<uint32_t>(::Clamp(normX, 0.0f, 1.0f) * static_cast<float>(maxVal));
        uint32_t quantY = static_cast<uint32_t>(::Clamp(normY, 0.0f, 1.0f) * static_cast<float>(maxVal));
        WriteBits(quantX, bits);
        WriteBits(quantY, bits);
    }

    // Quantized 3D Vector Compression for Future 3D
    void WriteQuantizedVector3(const TEVector &vec, const TEVector &minBound, const TEVector &maxBound,
                               uint32_t bits = 16)
    {
        float rangeX = maxBound.x - minBound.x;
        float rangeY = maxBound.y - minBound.y;
        float rangeZ = maxBound.z - minBound.z;
        float normX = rangeX > 0.0001f ? (vec.x - minBound.x) / rangeX : 0.0f;
        float normY = rangeY > 0.0001f ? (vec.y - minBound.y) / rangeY : 0.0f;
        float normZ = rangeZ > 0.0001f ? (vec.z - minBound.z) / rangeZ : 0.0f;
        uint32_t maxVal = (1 << bits) - 1;
        WriteBits(static_cast<uint32_t>(::Clamp(normX, 0.0f, 1.0f) * static_cast<float>(maxVal)), bits);
        WriteBits(static_cast<uint32_t>(::Clamp(normY, 0.0f, 1.0f) * static_cast<float>(maxVal)), bits);
        WriteBits(static_cast<uint32_t>(::Clamp(normZ, 0.0f, 1.0f) * static_cast<float>(maxVal)), bits);
    }

    // Writes TEString with uint16 length header
    void WriteString(const TEString &str)
    {
        uint16_t length = static_cast<uint16_t>(str.Length());
        WriteValue(length);
        for (size_t i = 0; i < length; ++i)
        {
            uint8_t byteCode = static_cast<uint8_t>(str[i]);
            WriteValue(byteCode);
        }
    }

    const void *GetData() const { return m_Buffer.Data(); }
    const TEArray<uint8_t> &GetBuffer() const { return m_Buffer; }
    size_t GetByteLength() const { return (m_BitPosition + 7) / 8; }
    size_t GetBitPosition() const { return m_BitPosition; }

private:
    TEArray<uint8_t> m_Buffer;
    size_t m_BitPosition = 0;
};

// ============================================================================
// BitStream Reader: Bit-level unpacking and deserialization
// ============================================================================
class TE_API BitStreamReader
{
public:
    BitStreamReader(const void *sourceBuffer, size_t lengthBytes)
        : m_Source(sourceBuffer), m_MaxBits(lengthBytes * 8), m_BitPosition(0)
    {
    }

    // Reads a single bit
    bool ReadBit()
    {
        if (m_BitPosition >= m_MaxBits || !m_Source)
            return false;
        const auto *byteSeq = static_cast<const uint8_t *>(m_Source);
        size_t byteIndex = m_BitPosition / 8;
        size_t bitOffset = m_BitPosition % 8;
        bool bit = ((byteSeq[byteIndex] >> bitOffset) & 1) != 0;
        m_BitPosition++;
        return bit;
    }

    // Reads N bits into a 64-bit integer
    uint64_t ReadBits(uint32_t numBits)
    {
        uint64_t val = 0;
        for (uint32_t i = 0; i < numBits; ++i)
        {
            if (ReadBit())
                val |= (uint64_t(1) << i);
        }
        return val;
    }

    // Reads raw value byte-by-byte safely
    template <typename T> T ReadValue()
    {
        T val{};
        void *valPtr = &val;
        auto *byteSeq = static_cast<uint8_t *>(valPtr);
        for (size_t i = 0; i < sizeof(T); ++i)
        {
            uint8_t byteVal = 0;
            for (int b = 0; b < 8; ++b)
            {
                if (ReadBit())
                    byteVal |= static_cast<uint8_t>(1 << b);
            }
            byteSeq[i] = byteVal;
        }
        return val;
    }

    // Reads quantized 2D vector
    TEVector2 ReadQuantizedVector2(const TEVector2 &minBound, const TEVector2 &maxBound, uint32_t bits = 16)
    {
        uint32_t maxVal = (1 << bits) - 1;
        uint32_t quantX = static_cast<uint32_t>(ReadBits(bits));
        uint32_t quantY = static_cast<uint32_t>(ReadBits(bits));
        float normX = static_cast<float>(quantX) / static_cast<float>(maxVal);
        float normY = static_cast<float>(quantY) / static_cast<float>(maxVal);
        return TEVector2(minBound.x + normX * (maxBound.x - minBound.x),
                         minBound.y + normY * (maxBound.y - minBound.y));
    }

    // Reads quantized 3D vector
    TEVector ReadQuantizedVector3(const TEVector &minBound, const TEVector &maxBound, uint32_t bits = 16)
    {
        uint32_t maxVal = (1 << bits) - 1;
        uint32_t quantX = static_cast<uint32_t>(ReadBits(bits));
        uint32_t quantY = static_cast<uint32_t>(ReadBits(bits));
        uint32_t quantZ = static_cast<uint32_t>(ReadBits(bits));
        float normX = static_cast<float>(quantX) / static_cast<float>(maxVal);
        float normY = static_cast<float>(quantY) / static_cast<float>(maxVal);
        float normZ = static_cast<float>(quantZ) / static_cast<float>(maxVal);
        return TEVector(minBound.x + normX * (maxBound.x - minBound.x), minBound.y + normY * (maxBound.y - minBound.y),
                        minBound.z + normZ * (maxBound.z - minBound.z));
    }

    // Reads TEString
    TEString ReadString()
    {
        uint16_t length = ReadValue<uint16_t>();
        TEString result;
        result.Reserve(length);
        for (uint16_t i = 0; i < length; ++i)
        {
            uint8_t code = ReadValue<uint8_t>();
            result.Append(static_cast<char>(code));
        }
        return result;
    }

private:
    const void *m_Source = nullptr;
    size_t m_MaxBits = 0;
    size_t m_BitPosition = 0;
};

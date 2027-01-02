#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

enum class ShaderDataType
{
    None = 0,
    Float,
    Float2,
    Float3,
    Float4,
    Mat3,
    Mat4,
    Int,
    Int2,
    Int3,
    Int4,
    Bool
};

static uint32_t ShaderDataTypeSize(ShaderDataType type)
{
    switch (type)
    {
    case ShaderDataType::Float:
        return 4;
    case ShaderDataType::Float2:
        return 4 * 2;
    case ShaderDataType::Float3:
        return 4 * 3;
    case ShaderDataType::Float4:
        return 4 * 4;
    case ShaderDataType::Mat3:
        return 4 * 3 * 3;
    case ShaderDataType::Mat4:
        return 4 * 4 * 4;
    case ShaderDataType::Int:
        return 4;
    case ShaderDataType::Int2:
        return 4 * 2;
    case ShaderDataType::Int3:
        return 4 * 3;
    case ShaderDataType::Int4:
        return 4 * 4;
    case ShaderDataType::Bool:
        return 1;
    case ShaderDataType::None:
    default:
        return 0;
    }
}

struct BufferElement
{
    TEString Name;
    ShaderDataType Type = ShaderDataType::None;
    uint32_t Size = 0;
    size_t Offset = 0;
    bool Normalized = false;
    uint32_t InstanceDivisor = 0; // 0 = per-vertex, 1 = per-instance, N = per N instances

    BufferElement() = default;

    BufferElement(ShaderDataType type, const TEString &name, bool normalized = false, uint32_t instanceDivisor = 0)
        : Name(name), Type(type), Size(ShaderDataTypeSize(type)), Offset(0), Normalized(normalized),
          InstanceDivisor(instanceDivisor)
    {
    }

    uint32_t GetComponentCount() const
    {
        switch (Type)
        {
        case ShaderDataType::Float:
            return 1;
        case ShaderDataType::Float2:
            return 2;
        case ShaderDataType::Float3:
            return 3;
        case ShaderDataType::Float4:
            return 4;
        case ShaderDataType::Mat3:
            return 3; // 3* float3
        case ShaderDataType::Mat4:
            return 4; // 4* float4
        case ShaderDataType::Int:
            return 1;
        case ShaderDataType::Int2:
            return 2;
        case ShaderDataType::Int3:
            return 3;
        case ShaderDataType::Int4:
            return 4;
        case ShaderDataType::Bool:
            return 1;
        case ShaderDataType::None:
        default:
            return 0;
        }
    }
};

class BufferLayout
{
public:
    BufferLayout() = default;

    BufferLayout(std::initializer_list<BufferElement> elements) : m_Elements(elements) { CalculateOffsetsAndStride(); }

    BufferLayout(const TEArray<BufferElement> &elements) : m_Elements(elements) { CalculateOffsetsAndStride(); }

    uint32_t GetStride() const { return m_Stride; }
    const TEArray<BufferElement> &GetElements() const { return m_Elements; }

    BufferElement *begin() { return m_Elements.begin(); }
    BufferElement *end() { return m_Elements.end(); }
    const BufferElement *begin() const { return m_Elements.begin(); }
    const BufferElement *end() const { return m_Elements.end(); }

private:
    void CalculateOffsetsAndStride()
    {
        size_t offset = 0;
        m_Stride = 0;
        for (auto &element : m_Elements)
        {
            element.Offset = offset;
            offset += element.Size;
            m_Stride += element.Size;
        }
    }

    TEArray<BufferElement> m_Elements;
    uint32_t m_Stride = 0;
};

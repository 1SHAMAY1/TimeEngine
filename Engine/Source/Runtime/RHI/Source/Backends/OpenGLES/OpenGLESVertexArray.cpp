#include "PreRequisites.h"
#include "Renderer/OpenGLES/OpenGLESVertexArray.hpp"
#include "Log.h"
#include <GLES3/gl3.h>

static GLenum ShaderDataTypeToOpenGLESBaseType(ShaderDataType type)
{
    switch (type)
    {
    case ShaderDataType::Float:
    case ShaderDataType::Float2:
    case ShaderDataType::Float3:
    case ShaderDataType::Float4:
    case ShaderDataType::Mat3:
    case ShaderDataType::Mat4:
        return GL_FLOAT;
    case ShaderDataType::Int:
    case ShaderDataType::Int2:
    case ShaderDataType::Int3:
    case ShaderDataType::Int4:
        return GL_INT;
    case ShaderDataType::Bool:
        return GL_BOOL;
    default:
        return 0;
    }
}

OpenGLESVertexArray::OpenGLESVertexArray()
{
    glGenVertexArrays(1, &m_RendererID);
    glBindVertexArray(m_RendererID);
}

OpenGLESVertexArray::~OpenGLESVertexArray()
{
    if (m_RendererID != 0)
    {
        glDeleteVertexArrays(1, &m_RendererID);
        m_RendererID = 0;
    }
}

void OpenGLESVertexArray::Bind() const { glBindVertexArray(m_RendererID); }

void OpenGLESVertexArray::Unbind() const { glBindVertexArray(0); }

void OpenGLESVertexArray::AddVertexBuffer(const TERef<VertexBuffer> &vertexBuffer)
{
    if (!vertexBuffer)
    {
        TE_CORE_ERROR("[OpenGL ES] VertexArray::AddVertexBuffer: null VertexBuffer provided!");
        return;
    }

    glBindVertexArray(m_RendererID);
    vertexBuffer->Bind();

    const auto &layout = vertexBuffer->GetLayout();
    if (layout.GetElements().IsEmpty())
    {
        TE_CORE_ERROR("[OpenGL ES] VertexArray::AddVertexBuffer: VertexBuffer has no layout attached!");
        return;
    }

    uint32_t index = m_VertexBufferIndexOffset;
    for (const auto &element : layout)
    {
        switch (element.Type)
        {
        case ShaderDataType::Float:
        case ShaderDataType::Float2:
        case ShaderDataType::Float3:
        case ShaderDataType::Float4:
            glEnableVertexAttribArray(index);
            glVertexAttribPointer(index, TECast<GLint>(element.GetComponentCount()),
                                  ShaderDataTypeToOpenGLESBaseType(element.Type),
                                  element.Normalized ? GL_TRUE : GL_FALSE, TECast<GLsizei>(layout.GetStride()),
                                  reinterpret_cast<const void *>(static_cast<uintptr_t>(element.Offset)));
            glVertexAttribDivisor(index, element.InstanceDivisor);
            index++;
            break;
        case ShaderDataType::Int:
        case ShaderDataType::Int2:
        case ShaderDataType::Int3:
        case ShaderDataType::Int4:
        case ShaderDataType::Bool:
            glEnableVertexAttribArray(index);
            glVertexAttribIPointer(index, TECast<GLint>(element.GetComponentCount()),
                                   ShaderDataTypeToOpenGLESBaseType(element.Type), TECast<GLsizei>(layout.GetStride()),
                                   reinterpret_cast<const void *>(static_cast<uintptr_t>(element.Offset)));
            glVertexAttribDivisor(index, element.InstanceDivisor);
            index++;
            break;
        case ShaderDataType::Mat3:
        case ShaderDataType::Mat4:
        {
            const uint8_t count = TECast<uint8_t>(element.GetComponentCount());
            for (uint8_t i = 0; i < count; ++i)
            {
                glEnableVertexAttribArray(index);
                glVertexAttribPointer(
                    index, count, ShaderDataTypeToOpenGLESBaseType(element.Type),
                    element.Normalized ? GL_TRUE : GL_FALSE, TECast<GLsizei>(layout.GetStride()),
                    reinterpret_cast<const void *>(static_cast<uintptr_t>(element.Offset + sizeof(float) * count * i)));
                glVertexAttribDivisor(index, element.InstanceDivisor);
                index++;
            }
            break;
        }
        default:
            break;
        }
    }

    m_VertexBufferIndexOffset = index;
    m_VertexBuffers.Add(vertexBuffer);
}

void OpenGLESVertexArray::SetIndexBuffer(const TERef<IndexBuffer> &indexBuffer)
{
    glBindVertexArray(m_RendererID);
    if (indexBuffer)
        indexBuffer->Bind();
    m_IndexBuffer = indexBuffer;
}

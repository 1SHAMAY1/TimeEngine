#include "PreRequisites.h"
#include "Renderer/OpenGL/OpenGLVertexArray.hpp"
#include "Log.h"
#include <glad/glad.h>

static GLenum ShaderDataTypeToOpenGLBaseType(ShaderDataType type)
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

OpenGLVertexArray::OpenGLVertexArray()
{
    if (glad_glGenVertexArrays)
    {
        glGenVertexArrays(1, &m_RendererID);
        if (glad_glBindVertexArray && m_RendererID != 0)
            glBindVertexArray(m_RendererID);
    }
    else
    {
        TE_CORE_ERROR("OpenGLVertexArray: glad_glGenVertexArrays is NULL! OpenGL context is missing or uninitialized.");
    }
}

OpenGLVertexArray::~OpenGLVertexArray()
{
    if (glad_glDeleteVertexArrays && m_RendererID != 0)
    {
        glDeleteVertexArrays(1, &m_RendererID);
        m_RendererID = 0;
    }
}

void OpenGLVertexArray::Bind() const
{
    if (glad_glBindVertexArray && m_RendererID != 0)
    {
        glBindVertexArray(m_RendererID);
    }
}

void OpenGLVertexArray::Unbind() const
{
    if (glad_glBindVertexArray)
    {
        glBindVertexArray(0);
    }
}

void OpenGLVertexArray::AddVertexBuffer(const TERef<VertexBuffer> &vertexBuffer)
{
    if (!vertexBuffer)
    {
        TE_CORE_ERROR("[OpenGL] VertexArray::AddVertexBuffer: null VertexBuffer provided!");
        return;
    }

    if (glad_glBindVertexArray && m_RendererID != 0)
    {
        glBindVertexArray(m_RendererID);
    }

    vertexBuffer->Bind();

    const auto &layout = vertexBuffer->GetLayout();
    if (layout.GetElements().GetSize() == 0)
    {
        TE_CORE_ERROR("[OpenGL] VertexArray::AddVertexBuffer: VertexBuffer has no layout attached!");
        return;
    }

    uint32_t index = 0;
    for (const auto &element : layout)
    {
        switch (element.Type)
        {
        case ShaderDataType::Float:
        case ShaderDataType::Float2:
        case ShaderDataType::Float3:
        case ShaderDataType::Float4:
        {
            if (glad_glEnableVertexAttribArray)
                glEnableVertexAttribArray(index);
            if (glad_glVertexAttribPointer)
            {
                glVertexAttribPointer(index,
                                      element.GetComponentCount(),
                                      ShaderDataTypeToOpenGLBaseType(element.Type),
                                      element.Normalized ? GL_TRUE : GL_FALSE,
                                      layout.GetStride(),
                                      (const void *)(uintptr_t)element.Offset);
            }
            index++;
            break;
        }
        case ShaderDataType::Int:
        case ShaderDataType::Int2:
        case ShaderDataType::Int3:
        case ShaderDataType::Int4:
        case ShaderDataType::Bool:
        {
            if (glad_glEnableVertexAttribArray)
                glEnableVertexAttribArray(index);
            if (glad_glVertexAttribIPointer)
            {
                glVertexAttribIPointer(index,
                                       element.GetComponentCount(),
                                       ShaderDataTypeToOpenGLBaseType(element.Type),
                                       layout.GetStride(),
                                       (const void *)(uintptr_t)element.Offset);
            }
            index++;
            break;
        }
        case ShaderDataType::Mat3:
        case ShaderDataType::Mat4:
        {
            uint8_t count = element.GetComponentCount();
            for (uint8_t i = 0; i < count; i++)
            {
                if (glad_glEnableVertexAttribArray)
                    glEnableVertexAttribArray(index);
                if (glad_glVertexAttribPointer)
                {
                    glVertexAttribPointer(index,
                                          count,
                                          ShaderDataTypeToOpenGLBaseType(element.Type),
                                          element.Normalized ? GL_TRUE : GL_FALSE,
                                          layout.GetStride(),
                                          (const void *)(uintptr_t)(element.Offset + sizeof(float) * count * i));
                }
                if (glad_glVertexAttribDivisor)
                    glVertexAttribDivisor(index, 1);
                index++;
            }
            break;
        }
        default:
            break;
        }
    }

    m_VertexBuffer = vertexBuffer;
}

void OpenGLVertexArray::SetIndexBuffer(const TERef<IndexBuffer> &indexBuffer)
{
    m_IndexBuffer = indexBuffer;
    if (glad_glBindVertexArray && m_RendererID != 0)
    {
        glBindVertexArray(m_RendererID);
    }
    if (indexBuffer)
    {
        indexBuffer->Bind();
    }
}

#include "PreRequisites.h"
#include "Renderer/OpenGL/OpenGLVertexBuffer.hpp"
#include "Log.h"
#include <glad/glad.h>

OpenGLVertexBuffer::OpenGLVertexBuffer(uint32_t size)
{
    if (glad_glCreateBuffers)
    {
        glCreateBuffers(1, &m_RendererID);
    }
    else if (glad_glGenBuffers)
    {
        glGenBuffers(1, &m_RendererID);
    }
    else
    {
        TE_CORE_ERROR("OpenGLVertexBuffer: glad buffer creation functions are NULL!");
        return;
    }
    glBindBuffer(GL_ARRAY_BUFFER, m_RendererID);
    glBufferData(GL_ARRAY_BUFFER, size, nullptr, GL_DYNAMIC_DRAW);
}

OpenGLVertexBuffer::OpenGLVertexBuffer(float *vertices, uint32_t size)
{
    if (glad_glCreateBuffers)
    {
        glCreateBuffers(1, &m_RendererID);
    }
    else if (glad_glGenBuffers)
    {
        glGenBuffers(1, &m_RendererID);
    }
    else
    {
        TE_CORE_ERROR("OpenGLVertexBuffer: glad buffer creation functions are NULL!");
        return;
    }
    glBindBuffer(GL_ARRAY_BUFFER, m_RendererID);
    glBufferData(GL_ARRAY_BUFFER, size, vertices, GL_STATIC_DRAW);
}

OpenGLVertexBuffer::~OpenGLVertexBuffer()
{
    if (glad_glDeleteBuffers && m_RendererID != 0)
    {
        glDeleteBuffers(1, &m_RendererID);
        m_RendererID = 0;
    }
}

void OpenGLVertexBuffer::Bind() const
{
    glBindBuffer(GL_ARRAY_BUFFER, m_RendererID);
}

void OpenGLVertexBuffer::Unbind() const
{
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void OpenGLVertexBuffer::SetData(const void *data, uint32_t size)
{
    glBindBuffer(GL_ARRAY_BUFFER, m_RendererID);
    glBufferSubData(GL_ARRAY_BUFFER, 0, size, data);
}

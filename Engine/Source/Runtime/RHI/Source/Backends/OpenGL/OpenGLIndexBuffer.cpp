#include "PreRequisites.h"
#include "Renderer/OpenGL/OpenGLIndexBuffer.hpp"
#include "Log.h"
#include <glad/glad.h>

OpenGLIndexBuffer::OpenGLIndexBuffer(uint32_t *indices, uint32_t Count) : m_Count(Count)
{
    if (glad_glGenBuffers)
    {
        glGenBuffers(1, &m_RendererID);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_RendererID);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, Count * sizeof(uint32_t), indices, GL_STATIC_DRAW);
    }
    else
    {
        TE_CORE_ERROR("OpenGLIndexBuffer: glad_glGenBuffers is NULL!");
    }
}

OpenGLIndexBuffer::~OpenGLIndexBuffer()
{
    if (glad_glDeleteBuffers && m_RendererID != 0)
    {
        glDeleteBuffers(1, &m_RendererID);
        m_RendererID = 0;
    }
}

void OpenGLIndexBuffer::Bind() const { glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_RendererID); }

void OpenGLIndexBuffer::Unbind() const { glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); }

void OpenGLIndexBuffer::SetData(uint32_t *indices, uint32_t Size) const
{
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, Size * sizeof(uint32_t), indices, GL_STATIC_DRAW);
}

uint32_t OpenGLIndexBuffer::GetCount() const { return m_Count; }

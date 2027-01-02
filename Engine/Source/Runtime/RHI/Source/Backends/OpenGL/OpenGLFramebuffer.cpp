#include "PreRequisites.h"
#include "Renderer/OpenGL/OpenGLFramebuffer.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "Log.h"
#include <glad/glad.h>

static void DeleteGLFramebufferDeferred(uint64_t handle, uint64_t /*aux*/)
{
    const uint32_t id = static_cast<uint32_t>(handle);
    if (id != 0u && glad_glDeleteFramebuffers)
        glDeleteFramebuffers(1, &id);
}

static void DeleteGLTextureDeferred(uint64_t handle, uint64_t /*aux*/)
{
    const uint32_t id = static_cast<uint32_t>(handle);
    if (id != 0u && glad_glDeleteTextures)
        glDeleteTextures(1, &id);
}

static const uint32_t s_MaxFramebufferSize = 8192;

static bool IsDepthFormat(FramebufferTextureFormat format)
{
    switch (format)
    {
    case FramebufferTextureFormat::DEPTH24STENCIL8:
        return true;
    default:
        return false;
    }
}

OpenGLFramebuffer::OpenGLFramebuffer(const FramebufferSpecification &spec)
    : m_Specification(spec), m_NeedsReallocation(true)
{
    for (auto &attachmentSpec : m_Specification.Attachments.Attachments)
    {
        if (!IsDepthFormat(attachmentSpec.TextureFormat))
            m_ColorAttachmentSpecs.Add(attachmentSpec);
        else
            m_DepthAttachmentSpec = attachmentSpec;
    }

    // Default fallback if no attachments were specified
    if (m_ColorAttachmentSpecs.GetSize() == 0 && m_DepthAttachmentSpec.TextureFormat == FramebufferTextureFormat::None)
    {
        m_ColorAttachmentSpecs.Add(FramebufferTextureFormat::RGBA8);
        m_DepthAttachmentSpec = FramebufferTextureFormat::DEPTH24STENCIL8;
    }
}

OpenGLFramebuffer::~OpenGLFramebuffer()
{
    if (m_RendererID)
    {
        RHIDeferredDestroyQueue::Enqueue(DeleteGLFramebufferDeferred, static_cast<uint64_t>(m_RendererID));
        for (uint32_t id : m_ColorAttachments)
        {
            if (id != 0u)
                RHIDeferredDestroyQueue::Enqueue(DeleteGLTextureDeferred, static_cast<uint64_t>(id));
        }
        if (m_DepthAttachment != 0u)
            RHIDeferredDestroyQueue::Enqueue(DeleteGLTextureDeferred, static_cast<uint64_t>(m_DepthAttachment));
        m_ColorAttachments.Empty();
        m_DepthAttachment = 0;
        m_RendererID = 0;
    }
}

void OpenGLFramebuffer::Invalidate()
{
    if (m_Specification.Width == 0 || m_Specification.Height == 0)
        return;

    if (!glad_glGenFramebuffers && !glad_glCreateFramebuffers)
    {
        TE_CORE_ERROR("OpenGLFramebuffer::Invalidate: glad framebuffer creation functions are NULL!");
        return;
    }

    if (m_RendererID)
    {
        RHIDeferredDestroyQueue::Enqueue(DeleteGLFramebufferDeferred, static_cast<uint64_t>(m_RendererID));
        for (uint32_t id : m_ColorAttachments)
        {
            if (id != 0u)
                RHIDeferredDestroyQueue::Enqueue(DeleteGLTextureDeferred, static_cast<uint64_t>(id));
        }
        if (m_DepthAttachment != 0u)
            RHIDeferredDestroyQueue::Enqueue(DeleteGLTextureDeferred, static_cast<uint64_t>(m_DepthAttachment));
        m_ColorAttachments.Empty();
        m_DepthAttachment = 0;
        m_RendererID = 0;
    }

    glCreateFramebuffers(1, &m_RendererID);
    glBindFramebuffer(GL_FRAMEBUFFER, m_RendererID);

    // Color attachments
    if (m_ColorAttachmentSpecs.GetSize() > 0)
    {
        for (size_t i = 0; i < m_ColorAttachmentSpecs.GetSize(); i++)
        {
            uint32_t colorAttachment = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &colorAttachment);
            glBindTexture(GL_TEXTURE_2D, colorAttachment);

            switch (m_ColorAttachmentSpecs[i].TextureFormat)
            {
            case FramebufferTextureFormat::RGBA8:
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_Specification.Width, m_Specification.Height, 0, GL_RGBA,
                             GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                break;
            case FramebufferTextureFormat::RED_INTEGER:
                glTexImage2D(GL_TEXTURE_2D, 0, GL_R32I, m_Specification.Width, m_Specification.Height, 0,
                             GL_RED_INTEGER, GL_INT, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                break;
            default:
                break;
            }

            glFramebufferTexture2D(GL_FRAMEBUFFER, (GLenum)(GL_COLOR_ATTACHMENT0 + i), GL_TEXTURE_2D, colorAttachment,
                                   0);
            m_ColorAttachments.Add(colorAttachment);
        }
    }

    // Depth attachment
    if (m_DepthAttachmentSpec.TextureFormat != FramebufferTextureFormat::None)
    {
        glCreateTextures(GL_TEXTURE_2D, 1, &m_DepthAttachment);
        glBindTexture(GL_TEXTURE_2D, m_DepthAttachment);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH24_STENCIL8, m_Specification.Width, m_Specification.Height);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, m_DepthAttachment, 0);
    }

    if (m_ColorAttachments.GetSize() > 1)
    {
        GLenum buffers[8] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3,
                             GL_COLOR_ATTACHMENT4, GL_COLOR_ATTACHMENT5, GL_COLOR_ATTACHMENT6, GL_COLOR_ATTACHMENT7};
        glDrawBuffers((GLsizei)m_ColorAttachments.GetSize(), buffers);
    }
    else if (m_ColorAttachments.GetSize() == 0)
    {
        glDrawBuffer(GL_NONE);
    }

    const GLenum fbStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (fbStatus != GL_FRAMEBUFFER_COMPLETE)
    {
        const GLenum glErr = glGetError();
        TE_CORE_ERROR("Framebuffer is incomplete! status=0x{0:x} glErr=0x{1:x} fbo={2} ({3}x{4})",
                      static_cast<uint32_t>(fbStatus), static_cast<uint32_t>(glErr), m_RendererID,
                      m_Specification.Width, m_Specification.Height);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void OpenGLFramebuffer::Bind()
{
    if (m_NeedsReallocation)
    {
        Invalidate();
        m_NeedsReallocation = false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_RendererID);
    glViewport(0, 0, m_Specification.Width, m_Specification.Height);
}

void OpenGLFramebuffer::Unbind() { glBindFramebuffer(GL_FRAMEBUFFER, 0); }

void OpenGLFramebuffer::Resize(uint32_t width, uint32_t height)
{
    if (width == 0 || height == 0 || width > s_MaxFramebufferSize || height > s_MaxFramebufferSize)
    {
        TE_CORE_WARN("Attempted to resize framebuffer to {0}, {1}", width, height);
        return;
    }

    if (m_Specification.Width == width && m_Specification.Height == height)
        return;

    m_Specification.Width = width;
    m_Specification.Height = height;
    m_NeedsReallocation = true;
}

int OpenGLFramebuffer::ReadPixel(uint32_t attachmentIndex, int x, int y)
{
    if (attachmentIndex >= m_ColorAttachments.GetSize())
        return -1;

    glReadBuffer((GLenum)(GL_COLOR_ATTACHMENT0 + attachmentIndex));
    int pixelData = -1;
    glReadPixels(x, y, 1, 1, GL_RED_INTEGER, GL_INT, &pixelData);
    return pixelData;
}

bool OpenGLFramebuffer::ReadPixels(uint32_t attachmentIndex, TEArray<uint8> &outRGBA)
{
    if (attachmentIndex >= m_ColorAttachments.GetSize())
        return false;
    if (m_Specification.Width == 0 || m_Specification.Height == 0)
        return false;

    const size_t totalBytes = TECast<size_t>(m_Specification.Width) * TECast<size_t>(m_Specification.Height) * 4;
    outRGBA.Resize(totalBytes);

    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_RendererID);
    glReadBuffer((GLenum)(GL_COLOR_ATTACHMENT0 + attachmentIndex));
    glReadPixels(0, 0, TECast<GLsizei>(m_Specification.Width), TECast<GLsizei>(m_Specification.Height), GL_RGBA,
                 GL_UNSIGNED_BYTE, outRGBA.Data());
    return true;
}

void OpenGLFramebuffer::ClearAttachment(uint32_t attachmentIndex, int value)
{
    if (attachmentIndex >= m_ColorAttachments.GetSize())
        return;

    auto &spec = m_ColorAttachmentSpecs[attachmentIndex];
    if (spec.TextureFormat == FramebufferTextureFormat::RED_INTEGER)
    {
        glClearTexImage(m_ColorAttachments[attachmentIndex], 0, GL_RED_INTEGER, GL_INT, &value);
    }
}

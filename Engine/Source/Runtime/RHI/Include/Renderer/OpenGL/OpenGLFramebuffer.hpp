#pragma once

#include "Framebuffer.hpp"
#include "EngineTypes/TEArray.hpp"

class OpenGLFramebuffer : public Framebuffer
{
public:
    OpenGLFramebuffer(const FramebufferSpecification &spec);
    virtual ~OpenGLFramebuffer();

    void Invalidate();

    virtual void Bind() override;
    virtual void Unbind() override;
    virtual void Resize(uint32_t width, uint32_t height) override;
    virtual int ReadPixel(uint32_t attachmentIndex, int x, int y) override;
    virtual bool ReadPixels(uint32_t attachmentIndex, TEArray<uint8> &outRGBA) override;
    virtual void ClearAttachment(uint32_t attachmentIndex, int value) override;

    virtual uintptr_t GetColorAttachmentRendererID(uint32_t index = 0) const override
    {
        if (index < m_ColorAttachments.GetSize())
            return (uintptr_t)m_ColorAttachments[index];
        return 0;
    }

    virtual const FramebufferSpecification &GetSpecification() const override { return m_Specification; }

private:
    uint32_t m_RendererID = 0;
    FramebufferSpecification m_Specification;

    TEArray<FramebufferTextureSpecification> m_ColorAttachmentSpecs;
    FramebufferTextureSpecification m_DepthAttachmentSpec = FramebufferTextureFormat::None;

    TEArray<uint32_t> m_ColorAttachments;
    uint32_t m_DepthAttachment = 0;
    bool m_NeedsReallocation = true;
};

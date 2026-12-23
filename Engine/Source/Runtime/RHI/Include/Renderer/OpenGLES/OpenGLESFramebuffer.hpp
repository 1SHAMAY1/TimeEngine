#pragma once
#include "Framebuffer.hpp"

class OpenGLESFramebuffer : public Framebuffer
{
public:
    OpenGLESFramebuffer(const FramebufferSpecification &spec);
    virtual ~OpenGLESFramebuffer();

    void Invalidate();

    virtual void Bind() override;
    virtual void Unbind() override;
    virtual void Resize(uint32_t width, uint32_t height) override;
    virtual int ReadPixel(uint32_t attachmentIndex, int x, int y) override { return -1; }
    virtual bool ReadPixels(uint32_t attachmentIndex, TEArray<uint8> &outRGBA) override;
    virtual void ClearAttachment(uint32_t attachmentIndex, int value) override {}

    virtual uintptr_t GetColorAttachmentRendererID(uint32_t index = 0) const override { return m_ColorAttachment; }
    virtual const FramebufferSpecification &GetSpecification() const override { return m_Specification; }

private:
    uint32_t m_RendererID = 0;
    uint32_t m_ColorAttachment = 0;
    uint32_t m_DepthAttachment = 0;
    FramebufferSpecification m_Specification;
};

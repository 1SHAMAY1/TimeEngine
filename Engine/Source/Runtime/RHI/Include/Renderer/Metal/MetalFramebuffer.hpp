#pragma once

#include "Framebuffer.hpp"

class MetalFramebuffer : public Framebuffer
{
public:
    MetalFramebuffer(const FramebufferSpecification &spec);
    virtual ~MetalFramebuffer();

    void Invalidate();

    virtual void Bind() override;
    virtual void Unbind() override;
    virtual void Resize(uint32_t width, uint32_t height) override;
    virtual int ReadPixel(uint32_t attachmentIndex, int x, int y) override
    {
        (void)attachmentIndex;
        (void)x;
        (void)y;
        return -1;
    }
    virtual bool ReadPixels(uint32_t attachmentIndex, TEArray<uint8> &outRGBA) override;
    virtual void ClearAttachment(uint32_t attachmentIndex, int value) override
    {
        (void)attachmentIndex;
        (void)value;
    }

    virtual uintptr_t GetColorAttachmentRendererID(uint32_t index = 0) const override
    {
        (void)index;
        return (uintptr_t)m_ColorTexture;
    }
    virtual const FramebufferSpecification &GetSpecification() const override { return m_Specification; }

    void *GetColorTexture() const { return m_ColorTexture; }

private:
    void *m_ColorTexture = nullptr;
    void *m_DepthTexture = nullptr;
    FramebufferSpecification m_Specification;
};

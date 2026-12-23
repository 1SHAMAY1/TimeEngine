#pragma once
#include "Framebuffer.hpp"
#include <volk.h>

class VulkanFramebuffer : public Framebuffer
{
public:
    VulkanFramebuffer(const FramebufferSpecification &spec);
    virtual ~VulkanFramebuffer() override;

    void Invalidate();

    virtual void Bind() override;
    virtual void Unbind() override;
    virtual void Resize(uint32_t width, uint32_t height) override;
    virtual int ReadPixel(uint32_t attachmentIndex, int x, int y) override { return -1; }
    virtual bool ReadPixels(uint32_t attachmentIndex, TEArray<uint8> &outRGBA) override;
    virtual void ClearAttachment(uint32_t attachmentIndex, int value) override {}

    virtual uintptr_t GetColorAttachmentRendererID(uint32_t index = 0) const override
    {
        return ReinterpretCast<uintptr_t>(m_ColorImageView);
    }
    virtual const FramebufferSpecification &GetSpecification() const override { return m_Specification; }

    VkFramebuffer GetVkFramebuffer() const { return m_Framebuffer; }
    VkImageView GetColorImageView() const { return m_ColorImageView; }

private:
    VkFramebuffer m_Framebuffer = VK_NULL_HANDLE;
    VkImage m_ColorImage = VK_NULL_HANDLE;
    VkDeviceMemory m_ColorMemory = VK_NULL_HANDLE;
    VkImageView m_ColorImageView = VK_NULL_HANDLE;
    VkImage m_DepthImage = VK_NULL_HANDLE;
    VkDeviceMemory m_DepthMemory = VK_NULL_HANDLE;
    FramebufferSpecification m_Specification;
};

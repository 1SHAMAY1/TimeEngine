#pragma once
#include "PreRequisites.h"
#include "IImGuiRenderBackend.hpp"

class ImGuiVulkanBackend final : public IImGuiRenderBackend
{
public:
    ImGuiVulkanBackend() = default;
    ~ImGuiVulkanBackend() override { Shutdown(); }

    bool Init(void *nativeWindow) override;
    void Shutdown() override;
    void PrepareFrame() override;
    void RenderDrawData(void *drawData) override;
    void *GetTextureID(void *userTextureId) override;
    void InvalidateTexture(void *userTextureId) override;

private:
    bool m_Initialized = false;
};

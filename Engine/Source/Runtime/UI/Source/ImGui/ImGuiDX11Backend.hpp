#pragma once
#include "PreRequisites.h"
#include "IImGuiRenderBackend.hpp"

class ImGuiDX11Backend final : public IImGuiRenderBackend
{
public:
    ImGuiDX11Backend() = default;
    ~ImGuiDX11Backend() override { Shutdown(); }

    bool Init(void *nativeWindow) override;
    void Shutdown() override;
    void PrepareFrame() override;
    void RenderDrawData(void *drawData) override;

private:
    bool m_Initialized = false;
};

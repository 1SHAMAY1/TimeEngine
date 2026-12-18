#pragma once
#include "PreRequisites.h"
#include "IImGuiRenderBackend.hpp"

class ImGuiOpenGLESBackend final : public IImGuiRenderBackend
{
public:
    ImGuiOpenGLESBackend() = default;
    ~ImGuiOpenGLESBackend() override { Shutdown(); }

    bool Init(void *nativeWindow) override;
    void Shutdown() override;
    void PrepareFrame() override;
    void RenderDrawData(void *drawData) override;

private:
    bool m_Initialized = false;
};

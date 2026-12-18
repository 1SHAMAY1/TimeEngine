#pragma once
#include "PreRequisites.h"
#include "GraphicsAPI.hpp"

/// Abstract render backend interface for Dear ImGui.
/// Decouples specific graphics APIs (DirectX11, OpenGL, Vulkan, Metal, OpenGLES)
/// from the core ImGuiUIAPI logic.
class IImGuiRenderBackend
{
public:
    virtual ~IImGuiRenderBackend() = default;

    virtual bool Init(void *nativeWindow) = 0;
    virtual void Shutdown() = 0;
    virtual void PrepareFrame() = 0;
    virtual void RenderDrawData(void *drawData) = 0;
    virtual void *GetTextureID(void *userTextureId) { return userTextureId; }
    virtual void InvalidateTexture(void *userTextureId) {}

    /// Factory method returning the active graphics API render backend instance.
    static TEScope<IImGuiRenderBackend> Create(GraphicsAPI api);
};

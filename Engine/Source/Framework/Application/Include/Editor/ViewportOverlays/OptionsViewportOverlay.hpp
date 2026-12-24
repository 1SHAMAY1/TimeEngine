#pragma once
#include "PreRequisites.h"
#include "ViewportOverlayRegistry.hpp"

class EditorLayer;

class TE_API OptionsViewportOverlay : public IViewportOverlay
{
public:
    OptionsViewportOverlay();
    virtual ~OptionsViewportOverlay() = default;

    void OnRenderCustom(const TEString &itemId, TERef<EditorLayer> editor) override;
};

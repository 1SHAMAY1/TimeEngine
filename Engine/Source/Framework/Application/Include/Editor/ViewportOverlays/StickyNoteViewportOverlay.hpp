#pragma once
#include "PreRequisites.h"
#include "ViewportOverlayRegistry.hpp"

class EditorLayer;

class TE_API StickyNoteViewportOverlay : public IViewportOverlay
{
public:
    StickyNoteViewportOverlay();
    virtual ~StickyNoteViewportOverlay() = default;

    void OnRenderCustom(const TEString &itemId, TERef<EditorLayer> editor) override;
    void OnClicked(const TEString &itemId, TERef<EditorLayer> editor) override;
};

#pragma once

#include "PreRequisites.h"
#include "EditorToolbarOverlay.hpp"

class TE_API EditorModeSelectorOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnCustomRender(const TEString &itemId, TERef<EditorLayer> editor) override;
};

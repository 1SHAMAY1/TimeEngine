#pragma once

#include "PreRequisites.h"
#include "EditorToolbarOverlay.hpp"

class TE_API RestartEditorToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnCustomRender(const TEString &itemId, TERef<EditorLayer> editor) override;
    static void RequestRestart();
    static void RestartEditor();
};

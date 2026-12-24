#pragma once

#include "PreRequisites.h"
#include "EditorToolbarOverlay.hpp"
#include "EngineTypes/TEFunction.hpp"

class TE_API SaveAllToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnCustomRender(const TEString &itemId, TERef<EditorLayer> editor) override;
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor) override;
    static void OpenSaveModal(bool isAppExit = false);
    static void OpenSaveModalWithAction(TEFunction<void()> onProceed);
};

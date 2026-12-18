#pragma once
#include "PreRequisites.h"
#include "EditorToolbarOverlay.hpp"
#include "EngineTypes/TEFunction.hpp"

// ==============================================================================
// VCSToolbarOverlay - Top Toolbar VCS Button & Popover Modal Launcher
// ==============================================================================

class TE_API VCSToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnCustomRender(const TEString &itemId, TERef<EditorLayer> editor) override;
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor) override;

    static void OpenVCSModal();
    static void DrawVCSModal();
    static bool IsVCSModalOpen();
    static void InspectFileHistory(const TEString &filePath);
};

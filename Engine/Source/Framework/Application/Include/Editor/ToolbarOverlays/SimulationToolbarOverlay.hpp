#pragma once

#include "PreRequisites.h"
#include "EditorToolbarOverlay.hpp"

class TE_API PlayToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor) override;
};

class TE_API PauseToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor) override;
};

class TE_API StopToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor) override;
};

class TE_API RewindToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor) override;
};

class TE_API PlaySettingsToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor) override;
    void OnCustomRender(const TEString &itemId, TERef<EditorLayer> editor) override;
};

class TE_API SceneScriptToolbarOverlay : public IEditorToolbarOverlay
{
public:
    void RegisterToolbarItems(TERef<EditorLayer> editor) override;
    void OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor) override;
};


#pragma once

#include "PreRequisites.h"
#include "Editor/Viewport/IViewportClient.hpp"

TE_CLASS()
class GameViewportClient : public IViewportClient
{
public:
    GENERATED_BODY(GameViewportClient)

    static constexpr const char *kReleaseCaptureShortcutID = "Editor.ReleaseViewportCapture";

    GameViewportClient(bool autoCapture = false);
    virtual ~GameViewportClient() override;

    virtual TEString GetName() const override { return "GameViewportClient"; }
    virtual void OnActivate() override;
    virtual void OnDeactivate() override;

    virtual void OnRenderViewportOverlays(TimeGUIDrawList &dl, const InputSurface &surface) override;
    virtual bool OnViewportClicked(const InputSurface &surface) override;

    virtual bool IsGameplayViewport() const override { return true; }
    virtual bool WantsEditorGrid() const override { return false; }
    virtual bool WantsEditorGizmos() const override { return false; }
    virtual bool WantsEditorOverlays() const override { return false; }

private:
    void RegisterReleaseShortcut();
    bool m_AutoCapture = false;
    bool m_ShortcutRegistered = false;
};

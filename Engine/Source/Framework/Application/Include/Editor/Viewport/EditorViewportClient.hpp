#pragma once

#include "PreRequisites.h"
#include "Editor/Viewport/IViewportClient.hpp"

TE_CLASS()
class EditorViewportClient : public IViewportClient
{
public:
    GENERATED_BODY(EditorViewportClient)

    EditorViewportClient() = default;
    virtual ~EditorViewportClient() override = default;

    virtual TEString GetName() const override { return "EditorViewportClient"; }
    virtual void OnActivate() override;
    virtual void OnDeactivate() override;

    virtual bool IsGameplayViewport() const override { return false; }
    virtual bool WantsEditorGrid() const override { return true; }
    virtual bool WantsEditorGizmos() const override { return true; }
    virtual bool WantsEditorOverlays() const override { return true; }
};

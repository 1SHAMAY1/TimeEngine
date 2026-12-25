#pragma once

#include "PreRequisites.h"
#include "IInputProcessor.hpp"
#include "TimeGUI.hpp"

TE_CLASS()
class TE_API IViewportClient
{
public:
    GENERATED_BODY(IViewportClient)

    virtual ~IViewportClient() = default;

    virtual TEString GetName() const = 0;

    virtual void OnActivate() {}
    virtual void OnDeactivate() {}

    virtual void OnUpdate(float dt, const InputSurface &surface)
    {
        (void)dt;
        (void)surface;
    }

    virtual void OnRenderViewportOverlays(TimeGUIDrawList &dl, const InputSurface &surface)
    {
        (void)dl;
        (void)surface;
    }

    virtual bool OnViewportClicked(const InputSurface &surface)
    {
        (void)surface;
        return false;
    }

    TE_FUNCTION()
    virtual bool IsGameplayViewport() const { return false; }

    TE_FUNCTION()
    virtual bool WantsEditorGrid() const = 0;

    TE_FUNCTION()
    virtual bool WantsEditorGizmos() const = 0;

    TE_FUNCTION()
    virtual bool WantsEditorOverlays() const = 0;
};

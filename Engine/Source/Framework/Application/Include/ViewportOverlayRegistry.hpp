#pragma once
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "Texture.hpp"

enum class ViewportOverlayCorner
{
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight
};

enum class ViewportOverlayAlignment
{
    Left,
    Center,
    Right
};

class EditorLayer;

class IViewportOverlay
{
public:
    virtual ~IViewportOverlay() = default;

    virtual void OnClicked(const TEString &itemId) {}
    virtual void OnClicked(const TEString &itemId, TERef<EditorLayer> editor) { OnClicked(itemId); }
    virtual void OnHovered(const TEString &itemId) {}
    virtual void OnHovered(const TEString &itemId, TERef<EditorLayer> editor) { OnHovered(itemId); }
    virtual void OnRightClicked(const TEString &itemId) {}
    virtual void OnRightClicked(const TEString &itemId, TERef<EditorLayer> editor) { OnRightClicked(itemId); }
    virtual void OnRenderCustom(const TEString &itemId) {}
    virtual void OnRenderCustom(const TEString &itemId, TERef<EditorLayer> editor) { OnRenderCustom(itemId); }

    // Gizmo rendering lifecycle hooks
    virtual void OnRenderGizmo(TERef<EditorLayer> editor) {}
    virtual bool OnGizmoDrag(TERef<EditorLayer> editor) { return false; }
    virtual bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor) { return false; }
};

class TE_API ViewportOverlayOwnerRegistry
{
public:
    static void RegisterOverlay(TERef<IViewportOverlay> overlay);
    static TEArray<TERef<IViewportOverlay>> GetOverlays();
    static void Clear();
};

template <typename T> struct ViewportOverlayRegisterer
{
    ViewportOverlayRegisterer() { ViewportOverlayOwnerRegistry::RegisterOverlay(CreateRef<T>()); }
};

#define TE_REGISTER_VIEWPORT_OVERLAY(Type) inline ViewportOverlayRegisterer<Type> Type##_ViewportOverlayReg;

struct ViewportOverlayItem
{
    TEString id;
    TEString label;
    TEString tooltip;
    ViewportOverlayCorner corner = ViewportOverlayCorner::TopRight;
    ViewportOverlayAlignment alignment = ViewportOverlayAlignment::Right;
    int priority = 0; // Lower numbers render first within group

    TERef<Texture> icon = nullptr;
    IViewportOverlay *ownerOverlay = nullptr;

    TEFunction<bool()> isVisible = nullptr;
    TEFunction<bool()> isEnabled = nullptr;
    TEFunction<bool()> isActive = nullptr; // Highlight active state
    TEFunction<void()> onClick = nullptr;
    TEFunction<void()> onRightClick = nullptr;
    TEFunction<void()> onHover = nullptr;

    // Optional custom delegate for complex overlay widgets
    TEFunction<void()> onCustomRender = nullptr;
};

class TE_API ViewportOverlayRegistry
{
public:
    static void RegisterItem(const ViewportOverlayItem &item);
    static void UnregisterItem(const TEString &id);
    static TEArray<ViewportOverlayItem> GetItems(ViewportOverlayCorner corner,
                                                 ViewportOverlayAlignment align = ViewportOverlayAlignment::Right);
    static void Clear();
};

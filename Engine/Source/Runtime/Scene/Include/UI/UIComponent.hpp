#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"
#include "UIDPIScaler.hpp"
#include "UIWidget.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

class Renderer2D;
class Material;

TE_ENUM()
enum class EUILayoutOrientation : uint8
{
    Horizontal = 0,
    Vertical = 1
};

TE_CLASS()
class TE_API UIComponent : public TComponent
{
public:
    GENERATED_BODY(UIComponent)

    TE_PROPERTY(TEVector4, Anchors, "Anchors", TEVector4(0.0f, 0.0f, 0.0f, 0.0f))
    TE_PROPERTY(TEVector2, Position, "Position", TEVector2(0.0f, 0.0f))
    TE_PROPERTY(TEVector2, Size, "Size", TEVector2(200.0f, 48.0f))
    TE_PROPERTY(TEVector2, Pivot, "Pivot", TEVector2(0.0f, 0.0f))
    TE_PROPERTY(TEVector4, Padding, "Padding", TEVector4(4.0f, 4.0f, 4.0f, 4.0f))
    TE_PROPERTY(int, ZOrder, "Z-Order", 0)
    TE_PROPERTY(bool, Visible, "Visible", true)
    TE_PROPERTY(bool, Interactable, "Interactable", true)
    TE_PROPERTY(TEVector4, TintColor, "Tint Color", TEVector4(0.16f, 0.20f, 0.28f, 0.95f))
    TE_PROPERTY(TEString, TexturePath, "Texture Path", "")
    TE_PROPERTY(TEVector4, NineSliceMargins, "9-Slice Margins", TEVector4(8.0f, 8.0f, 8.0f, 8.0f))
    TE_PROPERTY(float, Rounding, "Rounding", 4.0f)

    TEArray<UIBindingEntry> Bindings;

    UIComponent() = default;
    virtual ~UIComponent() override = default;

    TE_FUNCTION()
    void SetVisible(bool visible) { Visible = visible; }

    TE_FUNCTION()
    bool IsVisible() const { return Visible; }

    TE_FUNCTION()
    void SetTintColor(const TEVector4 &color) { TintColor = color; }

    TE_FUNCTION()
    TEVector4 ComputeScreenRect(const TEVector2 &parentPos, const TEVector2 &parentSize, float32 dpiScale) const;

    virtual void OnRenderUI(Renderer2D *renderer, const TEVector2 &rectMin, const TEVector2 &rectSize,
                            float32 dpiScale) const;

    virtual void OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<Material> &material) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }

protected:
    // Default-on 9-slice quad renderer inherited by all UIComponent subclasses.
    // Zero margins [0,0,0,0] render seamlessly as a single full quad.
    void RenderNineSliceQuad(Renderer2D *renderer, const TEVector2 &rectMin, const TEVector2 &rectSize,
                             const TEVector4 &color, float32 dpiScale) const;
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Canvas")
class TE_API UICanvasComponent : public UIComponent
{
public:
    GENERATED_BODY(UICanvasComponent)

    TE_PROPERTY(TEVector2, ReferenceResolution, "Reference Resolution", TEVector2(1920.0f, 1080.0f))
    TE_PROPERTY(int, ScaleRule, "DPI Scale Rule", static_cast<int>(EUIDPIScaleRule::ShortestSide))
    TE_PROPERTY(bool, ClipToBounds, "Clip To Bounds", true)

    UICanvasComponent()
    {
        Size = TEVector2(1920.0f, 1080.0f);
        TintColor = TEVector4(0.08f, 0.09f, 0.12f, 0.85f);
        NineSliceMargins = TEVector4(0.0f, 0.0f, 0.0f, 0.0f);
    }

    UIDPIScaleSettings GetDPIScaleSettings() const
    {
        UIDPIScaleSettings s;
        s.ReferenceResolution = ReferenceResolution;
        s.ScaleRule = static_cast<EUIDPIScaleRule>(ScaleRule);
        return s;
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Image")
class TE_API UIImageComponent : public UIComponent
{
public:
    GENERATED_BODY(UIImageComponent)

    TE_PROPERTY(bool, PreserveAspect, "Preserve Aspect", false)

    UIImageComponent()
    {
        Size = TEVector2(160.0f, 160.0f);
        TintColor = TEVector4(0.24f, 0.56f, 0.92f, 0.95f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Text")
class TE_API UITextComponent : public UIComponent
{
public:
    GENERATED_BODY(UITextComponent)

    TE_PROPERTY(TEString, Text, "Text", "Label")
    TE_PROPERTY(float, FontSize, "Font Size", 18.0f)
    TE_PROPERTY(TEString, FontPath, "Font Path", "")

    UITextComponent()
    {
        Size = TEVector2(180.0f, 32.0f);
        TintColor = TEVector4(0.92f, 0.95f, 1.0f, 1.0f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Button")
class TE_API UIButtonComponent : public UIComponent
{
public:
    GENERATED_BODY(UIButtonComponent)

    TE_PROPERTY(TEString, Label, "Label", "Button")
    TE_PROPERTY(TEVector4, HoverTint, "Hover Tint", TEVector4(0.28f, 0.62f, 0.98f, 1.0f))
    TE_PROPERTY(TEVector4, PressedTint, "Pressed Tint", TEVector4(0.14f, 0.42f, 0.78f, 1.0f))
    TE_PROPERTY(TEString, InputActionName, "Input Action", "")

    UIButtonComponent()
    {
        Size = TEVector2(160.0f, 44.0f);
        TintColor = TEVector4(0.20f, 0.52f, 0.88f, 1.0f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Progress Bar")
class TE_API UIProgressBarComponent : public UIComponent
{
public:
    GENERATED_BODY(UIProgressBarComponent)

    TE_PROPERTY(float, Percent, "Percent", 0.75f)
    TE_PROPERTY(TEVector4, FillColor, "Fill Color", TEVector4(0.20f, 0.84f, 0.46f, 1.0f))
    TE_PROPERTY(TEVector4, BackgroundColor, "Background Color", TEVector4(0.12f, 0.14f, 0.18f, 0.95f))

    UIProgressBarComponent()
    {
        Size = TEVector2(240.0f, 24.0f);
        TintColor = BackgroundColor;
    }

    virtual void OnRenderUI(Renderer2D *renderer, const TEVector2 &rectMin, const TEVector2 &rectSize,
                            float32 dpiScale) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Layout Box")
class TE_API UILayoutBoxComponent : public UIComponent
{
public:
    GENERATED_BODY(UILayoutBoxComponent)

    TE_PROPERTY(int, Orientation, "Orientation", static_cast<int>(EUILayoutOrientation::Vertical))
    TE_PROPERTY(float, Spacing, "Spacing", 8.0f)

    UILayoutBoxComponent()
    {
        Size = TEVector2(300.0f, 200.0f);
        TintColor = TEVector4(0.11f, 0.13f, 0.17f, 0.65f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Text Box")
class TE_API UITextBoxComponent : public UIComponent
{
public:
    GENERATED_BODY(UITextBoxComponent)

    TE_PROPERTY(TEString, Text, "Text", "")
    TE_PROPERTY(TEString, Placeholder, "Placeholder", "Enter text...")
    TE_PROPERTY(bool, IsPassword, "Is Password", false)
    TE_PROPERTY(int, MaxLength, "Max Length", 256)
    TE_PROPERTY(bool, ReadOnly, "Read Only", false)

    UITextBoxComponent()
    {
        Size = TEVector2(220.0f, 36.0f);
        TintColor = TEVector4(0.10f, 0.12f, 0.16f, 0.98f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Search Bar")
class TE_API UISearchBarComponent : public UIComponent
{
public:
    GENERATED_BODY(UISearchBarComponent)

    TE_PROPERTY(TEString, QueryText, "Query Text", "")
    TE_PROPERTY(TEString, Placeholder, "Placeholder", "Search...")
    TE_PROPERTY(bool, ShowClearButton, "Show Clear Button", true)

    UISearchBarComponent()
    {
        Size = TEVector2(240.0f, 34.0f);
        TintColor = TEVector4(0.10f, 0.13f, 0.18f, 0.98f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Toggle Switch")
class TE_API UIToggleSwitchComponent : public UIComponent
{
public:
    GENERATED_BODY(UIToggleSwitchComponent)

    TE_PROPERTY(bool, IsChecked, "Is Checked", false)
    TE_PROPERTY(TEString, Label, "Label", "Toggle")
    TE_PROPERTY(TEVector4, OnColor, "On Color", TEVector4(0.22f, 0.78f, 0.48f, 1.0f))
    TE_PROPERTY(TEVector4, OffColor, "Off Color", TEVector4(0.28f, 0.30f, 0.36f, 1.0f))

    UIToggleSwitchComponent()
    {
        Size = TEVector2(56.0f, 28.0f);
        TintColor = OffColor;
    }

    virtual void OnRenderUI(Renderer2D *renderer, const TEVector2 &rectMin, const TEVector2 &rectSize,
                            float32 dpiScale) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Tile View")
class TE_API UITileViewComponent : public UIComponent
{
public:
    GENERATED_BODY(UITileViewComponent)

    TE_PROPERTY(float, ItemWidth, "Item Width", 96.0f)
    TE_PROPERTY(float, ItemHeight, "Item Height", 96.0f)
    TE_PROPERTY(float, Spacing, "Spacing", 8.0f)
    TE_PROPERTY(TEString, DataSourceBinding, "Data Source Binding", "")

    UITileViewComponent()
    {
        Size = TEVector2(320.0f, 220.0f);
        TintColor = TEVector4(0.10f, 0.11f, 0.15f, 0.90f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

TE_CLASS(Component, Category = "UI", DisplayName = "UI Tree View")
class TE_API UITreeViewComponent : public UIComponent
{
public:
    GENERATED_BODY(UITreeViewComponent)

    TE_PROPERTY(float, IndentWidth, "Indent Width", 18.0f)
    TE_PROPERTY(float, RowHeight, "Row Height", 24.0f)
    TE_PROPERTY(TEString, DataSourceBinding, "Data Source Binding", "")

    UITreeViewComponent()
    {
        Size = TEVector2(260.0f, 240.0f);
        TintColor = TEVector4(0.10f, 0.11f, 0.15f, 0.90f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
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
class TE_API UIComponent
{
public:
    GENERATED_BODY(UIComponent)

    TE_PROPERTY(DisplayName = "Anchors")
    TEVector4 Anchors = TEVector4(0.0f, 0.0f, 0.0f, 0.0f);
    TE_PROPERTY(DisplayName = "Position")
    TEVector2 Position = TEVector2(0.0f, 0.0f);
    TE_PROPERTY(DisplayName = "Size")
    TEVector2 Size = TEVector2(200.0f, 48.0f);
    TE_PROPERTY(DisplayName = "Pivot")
    TEVector2 Pivot = TEVector2(0.0f, 0.0f);
    TE_PROPERTY(DisplayName = "Padding")
    TEVector4 Padding = TEVector4(4.0f, 4.0f, 4.0f, 4.0f);
    TE_PROPERTY(DisplayName = "Z-Order")
    int ZOrder = 0;
    TE_PROPERTY(DisplayName = "Visible")
    bool Visible = true;
    TE_PROPERTY(DisplayName = "Interactable")
    bool Interactable = true;
    TE_PROPERTY(DisplayName = "Tint Color")
    TEVector4 TintColor = TEVector4(0.16f, 0.20f, 0.28f, 0.95f);
    TE_PROPERTY(DisplayName = "Texture Path")
    TEString TexturePath = "";
    TE_PROPERTY(DisplayName = "9-Slice Margins")
    TEVector4 NineSliceMargins = TEVector4(8.0f, 8.0f, 8.0f, 8.0f);
    TE_PROPERTY(DisplayName = "Rounding")
    float Rounding = 4.0f;

    TEArray<UIBindingEntry> Bindings;

    UIComponent() = default;
    virtual ~UIComponent() = default;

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
                          const TERef<Material> &material) const;

    virtual TEString GetClassName() const { return StaticClassName; }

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

    TE_PROPERTY(DisplayName = "Reference Resolution")
    TEVector2 ReferenceResolution = TEVector2(1920.0f, 1080.0f);
    TE_PROPERTY(DisplayName = "DPI Scale Rule")
    int ScaleRule = static_cast<int>(EUIDPIScaleRule::ShortestSide);
    TE_PROPERTY(DisplayName = "Clip To Bounds")
    bool ClipToBounds = true;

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

    TE_PROPERTY(DisplayName = "Preserve Aspect")
    bool PreserveAspect = false;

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

    TE_PROPERTY(DisplayName = "Text")
    TEString Text = "Label";
    TE_PROPERTY(DisplayName = "Font Size")
    float FontSize = 18.0f;
    TE_PROPERTY(DisplayName = "Font Path")
    TEString FontPath = "";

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

    TE_PROPERTY(DisplayName = "Label")
    TEString Label = "Button";
    TE_PROPERTY(DisplayName = "Hover Tint")
    TEVector4 HoverTint = TEVector4(0.28f, 0.62f, 0.98f, 1.0f);
    TE_PROPERTY(DisplayName = "Pressed Tint")
    TEVector4 PressedTint = TEVector4(0.14f, 0.42f, 0.78f, 1.0f);
    TE_PROPERTY(DisplayName = "Input Action")
    TEString InputActionName = "";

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

    TE_PROPERTY(DisplayName = "Percent")
    float Percent = 0.75f;
    TE_PROPERTY(DisplayName = "Fill Color")
    TEVector4 FillColor = TEVector4(0.20f, 0.84f, 0.46f, 1.0f);
    TE_PROPERTY(DisplayName = "Background Color")
    TEVector4 BackgroundColor = TEVector4(0.12f, 0.14f, 0.18f, 0.95f);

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

    TE_PROPERTY(DisplayName = "Orientation")
    int Orientation = static_cast<int>(EUILayoutOrientation::Vertical);
    TE_PROPERTY(DisplayName = "Spacing")
    float Spacing = 8.0f;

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

    TE_PROPERTY(DisplayName = "Text")
    TEString Text = "";
    TE_PROPERTY(DisplayName = "Placeholder")
    TEString Placeholder = "Enter text...";
    TE_PROPERTY(DisplayName = "Is Password")
    bool IsPassword = false;
    TE_PROPERTY(DisplayName = "Max Length")
    int MaxLength = 256;
    TE_PROPERTY(DisplayName = "Read Only")
    bool ReadOnly = false;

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

    TE_PROPERTY(DisplayName = "Query Text")
    TEString QueryText = "";
    TE_PROPERTY(DisplayName = "Placeholder")
    TEString Placeholder = "Search...";
    TE_PROPERTY(DisplayName = "Show Clear Button")
    bool ShowClearButton = true;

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

    TE_PROPERTY(DisplayName = "Is Checked")
    bool IsChecked = false;
    TE_PROPERTY(DisplayName = "Label")
    TEString Label = "Toggle";
    TE_PROPERTY(DisplayName = "On Color")
    TEVector4 OnColor = TEVector4(0.22f, 0.78f, 0.48f, 1.0f);
    TE_PROPERTY(DisplayName = "Off Color")
    TEVector4 OffColor = TEVector4(0.28f, 0.30f, 0.36f, 1.0f);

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

    TE_PROPERTY(DisplayName = "Item Width")
    float ItemWidth = 96.0f;
    TE_PROPERTY(DisplayName = "Item Height")
    float ItemHeight = 96.0f;
    TE_PROPERTY(DisplayName = "Spacing")
    float Spacing = 8.0f;
    TE_PROPERTY(DisplayName = "Data Source Binding")
    TEString DataSourceBinding = "";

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

    TE_PROPERTY(DisplayName = "Indent Width")
    float IndentWidth = 18.0f;
    TE_PROPERTY(DisplayName = "Row Height")
    float RowHeight = 24.0f;
    TE_PROPERTY(DisplayName = "Data Source Binding")
    TEString DataSourceBinding = "";

    UITreeViewComponent()
    {
        Size = TEVector2(260.0f, 240.0f);
        TintColor = TEVector4(0.10f, 0.11f, 0.15f, 0.90f);
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

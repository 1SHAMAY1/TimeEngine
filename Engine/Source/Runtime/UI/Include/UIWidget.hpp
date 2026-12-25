#pragma once
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"
#include "UIAnchor.hpp"
#include "UIInputConfig.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"

struct TScriptValue;
class TScriptInterpreter;
class TEViewModel;

/**
 * Zero-allocation UE5-style MVVM conversion / operation helper applied when
 * pushing a ViewModel field or Local Variable into a widget property.
 */
TE_ENUM()
enum class EUIBindingOp : uint8_t
{
    Direct = 0,
    ToText,
    FormatText,    // Uses ParamStr e.g. "{0} HP" or "{0}%"
    InvertBool,    // !b
    BoolToVisible, // bool -> Visible
    Normalize,     // val / ParamA (defaults to 100.0f)
    Negate,        // -val
    ScaleOffset,   // val * ParamA + ParamB
    Clamp          // Clamp(val, ParamA, ParamB)
};

inline const char *UIBindingOpToString(EUIBindingOp op)
{
    switch (op)
    {
    case EUIBindingOp::Direct:
        return "Direct";
    case EUIBindingOp::ToText:
        return "ToText";
    case EUIBindingOp::FormatText:
        return "FormatText";
    case EUIBindingOp::InvertBool:
        return "InvertBool";
    case EUIBindingOp::BoolToVisible:
        return "BoolToVisible";
    case EUIBindingOp::Normalize:
        return "Normalize";
    case EUIBindingOp::Negate:
        return "Negate";
    case EUIBindingOp::ScaleOffset:
        return "ScaleOffset";
    case EUIBindingOp::Clamp:
        return "Clamp";
    default:
        return "Direct";
    }
}

inline EUIBindingOp UIBindingOpFromString(const TEString &s)
{
    if (s == "ToText")
        return EUIBindingOp::ToText;
    if (s == "FormatText")
        return EUIBindingOp::FormatText;
    if (s == "InvertBool")
        return EUIBindingOp::InvertBool;
    if (s == "BoolToVisible")
        return EUIBindingOp::BoolToVisible;
    if (s == "Normalize")
        return EUIBindingOp::Normalize;
    if (s == "Negate")
        return EUIBindingOp::Negate;
    if (s == "ScaleOffset")
        return EUIBindingOp::ScaleOffset;
    if (s == "Clamp")
        return EUIBindingOp::Clamp;
    return EUIBindingOp::Direct;
}

TE_STRUCT()
struct TE_API UIBindingEntry
{
    GENERATED_STRUCT_BODY(UIBindingEntry)

    TE_PROPERTY(DisplayName = "Target Property", Category = "Binding")
    TEString TargetProperty; // e.g. "Text", "Percent", "Value", "Checked", "Visible"

    TE_PROPERTY(DisplayName = "Source Field", Category = "Binding")
    TEString SourceField; // ViewModel field ("VMName.Field") or Local Variable name

    TE_PROPERTY(DisplayName = "Two Way", Category = "Binding")
    bool TwoWay = false;

    TE_PROPERTY(DisplayName = "Operation", Category = "Binding")
    EUIBindingOp Op = EUIBindingOp::Direct;

    TE_PROPERTY(DisplayName = "Format Param", Category = "Binding")
    TEString FormatParam; // Format string for FormatText, e.g. "{0} HP"

    TE_PROPERTY(DisplayName = "Param A", Category = "Binding")
    float ParamA = 100.0f; // Scale / Denominator / ClampMin

    TE_PROPERTY(DisplayName = "Param B", Category = "Binding")
    float ParamB = 0.0f; // Offset / ClampMax
};

/**
 * Lightweight UIBrush supporting Color / Texture (.teasset + default-on 9-slice) / Material (.teasset).
 */
TE_ENUM()
enum class EUIBrushKind : uint8_t
{
    Color = 0,
    Texture,
    Material
};

TE_STRUCT()
struct TE_API UIBrush
{
    GENERATED_STRUCT_BODY(UIBrush)

    TE_PROPERTY(DisplayName = "Brush Kind", Category = "Brush")
    EUIBrushKind Kind = EUIBrushKind::Color;

    TE_PROPERTY(DisplayName = "Tint Color", Category = "Brush")
    TEVector4 TintColor = {1.0f, 1.0f, 1.0f, 1.0f};

    uint32_t TextureID = 0;

    TE_PROPERTY(DisplayName = "Texture Path", Category = "Brush")
    TEString TexturePath;

    TE_PROPERTY(DisplayName = "Material Path", Category = "Brush")
    TEString MaterialPath;

    UIMargin NineSliceMargins;

    TE_PROPERTY(DisplayName = "Rounding", Category = "Brush")
    float Rounding = 4.0f;
};

TE_CLASS()
class TE_API UIWidget : public TEEnableSharedFromThis<UIWidget>
{
public:
    GENERATED_BODY(UIWidget)
    UIWidget(const TEString &id = "");
    virtual ~UIWidget();

    // Hierarchy Management
    void AddChild(TERef<UIWidget> child);
    void RemoveChild(TERef<UIWidget> child);
    void ClearChildren();
    const TEArray<TERef<UIWidget>> &GetChildren() const { return m_Children; }
    TERef<UIWidget> GetParent() const { return m_Parent.lock(); }

    // Transform, Anchoring & Layout (UMG Standard)
    void SetPosition(const TEVector2 &pos) { m_Position = pos; }
    const TEVector2 &GetPosition() const { return m_Position; }

    void SetSize(const TEVector2 &size) { m_Size = size; }
    const TEVector2 &GetSize() const { return m_Size; }

    void SetCanvasSlot(const UICanvasSlot &slot) { m_CanvasSlot = slot; }
    const UICanvasSlot &GetCanvasSlot() const { return m_CanvasSlot; }
    UICanvasSlot &GetCanvasSlot() { return m_CanvasSlot; }

    // Resolves layout given parent dimensions
    TEVector4 GetResolvedLayout(const TEVector2 &parentSize) const { return m_CanvasSlot.ResolveRect(parentSize); }

    void SetVisible(bool visible) { m_IsVisible = visible; }
    bool IsVisible() const { return m_IsVisible; }

    void SetEnabled(bool enabled) { m_IsEnabled = enabled; }
    bool IsEnabled() const { return m_IsEnabled; }

    const TEString &GetID() const { return m_ID; }
    void SetID(const TEString &id) { m_ID = id; }

    // Common UI Activation Lifecycle & Modal Management
    virtual void Activate();
    virtual void Deactivate();
    bool IsActive() const { return m_IsActive; }
    bool IsActivated() const { return m_IsActive; }

    void SetModal(bool isModal) { m_IsModal = isModal; }
    bool IsModal() const { return m_IsModal; }

    void SetAutoHandleBackButton(bool autoHandle) { m_AutoHandleBackButton = autoHandle; }
    bool DoesAutoHandleBackButton() const { return m_AutoHandleBackButton; }

    // Declarative Input Policy & Focus Navigation Metadata (decoupled from InputRouter)
    TE_FUNCTION()
    void SetInputConfig(const UIInputConfig &config) { m_InputConfig = config; }

    TE_FUNCTION()
    const UIInputConfig &GetInputConfig() const { return m_InputConfig; }

    TE_FUNCTION()
    void SetFocusable(bool focusable) { m_IsFocusable = focusable; }

    TE_FUNCTION()
    bool IsFocusable() const { return m_IsFocusable; }

    TE_FUNCTION()
    void SetFocused(bool focused) { m_IsFocused = focused; }

    TE_FUNCTION()
    bool IsFocused() const { return m_IsFocused; }

    TE_FUNCTION()
    void SetTabIndex(int tabIndex) { m_TabIndex = tabIndex; }

    TE_FUNCTION()
    int GetTabIndex() const { return m_TabIndex; }

    // Screen / Layer Stack Operations (Common UI Activatable Stack)
    void PushScreen(TERef<UIWidget> screen);
    TERef<UIWidget> PopScreen();
    TERef<UIWidget> GetActiveScreen() const;
    size_t GetScreenStackDepth() const { return m_ScreenStack.Num(); }
    void ClearScreenStack();

    // TScript Code Binding & Unified Reflected Delegate Dispatcher
    void BindScript(const TEString &tscriptPath);
    const TEString &GetBoundScript() const { return m_TScriptPath; }
    void SetTScriptBinding(const TEString &tscriptPath) { BindScript(tscriptPath); }
    const TEString &GetTScriptBinding() const { return m_TScriptPath; }
    void DispatchEvent(const TEString &eventName, const TEArray<TScriptValue> &args = {});
    uint64_t BindWidgetEvent(const TEString &widgetId, const TEString &delegateName, const TEString &handlerFn);

    // MVVM ViewModel & Declarative Property Bindings (optional: zero overhead when none attached)
    void SetViewModel(TERef<TEViewModel> vm);
    TERef<TEViewModel> GetViewModel() const;
    void BindViewModel(const TEString &vmName, TERef<TEViewModel> vm);
    TERef<TEViewModel> GetNamedViewModel(const TEString &vmName) const;
    void RemoveViewModel(const TEString &vmName);
    const TEMap<TEString, TERef<TEViewModel>> &GetBoundViewModels() const { return m_NamedViewModels; }

    void AddBinding(const UIBindingEntry &binding);
    const TEArray<UIBindingEntry> &GetBindings() const { return m_Bindings; }
    void ClearBindings() { m_Bindings.Clear(); }
    void SyncBindingsFromViewModel();
    void NotifyBoundFieldChanged(const TEString &fieldName, const TEString &vmName = "");
    static TScriptValue ApplyBindingOp(const UIBindingEntry &binding, const TScriptValue &rawVal);

    virtual void SetReflectedProperty(const TEString &propName, const TScriptValue &val);
    virtual TEString GetWidgetTypeName() const { return "UIWidget"; }
    virtual void DrawDebugOverlay(TimeGUIDrawList &dl, const TEVector2 &minPos, const TEVector2 &maxPos) const;

    // Recursive Named Search
    TERef<UIWidget> FindWidget(const TEString &id);

    // Core Drawing & Updates
    virtual void Draw();
    virtual void OnUpdate(float dt);

    // Viewport Management
    void AddToViewport(int zOrder = 0);
    void RemoveFromViewport();
    bool IsInViewport() const { return m_IsInViewport; }
    int GetZOrder() const { return m_ZOrder; }

    static void DrawViewportWidgets();
    static void UpdateViewportWidgets(float dt);
    static void ClearViewportWidgets();
    static const TEArray<TERef<UIWidget>> &GetViewportWidgets();

    // Event Delegates & Dispatchers
    DECLARE_MULTICAST_DELEGATE_ONE_PARAM(FOnWidgetEvent, UIWidget *);
    FOnWidgetEvent OnHovered;
    FOnWidgetEvent OnUnhovered;
    FOnWidgetEvent OnClicked;
    FOnWidgetEvent OnActivated;
    FOnWidgetEvent OnDeactivated;

protected:
    virtual void DrawSelf() {}
    virtual void NativeConstruct() {}
    virtual void NativeTick(float dt) {}
    virtual void NativeDestruct() {}

    TEString m_ID;
    TE_PROPERTY()
    TEVector2 m_Position = {0.0f, 0.0f};
    TE_PROPERTY()
    TEVector2 m_Size = {0.0f, 0.0f};
    UICanvasSlot m_CanvasSlot;

    TE_PROPERTY()
    bool m_IsVisible = true;
    TE_PROPERTY()
    bool m_IsEnabled = true;
    bool m_IsInViewport = false;
    bool m_IsActive = false;
    bool m_IsModal = false;
    bool m_AutoHandleBackButton = true;
    TE_PROPERTY()
    bool m_IsFocusable = false;
    TE_PROPERTY()
    bool m_IsFocused = false;
    TE_PROPERTY()
    int m_TabIndex = 0;
    TE_PROPERTY()
    UIInputConfig m_InputConfig;
    int m_ZOrder = 0;

    TEString m_TScriptPath;
    TEString m_CachedScriptPath;
    TERef<TScriptInterpreter> m_CachedInterpreter;
    TERef<TEViewModel> m_ViewModel;
    TEMap<TEString, TERef<TEViewModel>> m_NamedViewModels;
    TEMap<TEString, uint64_t> m_NamedVMHandles;
    TEArray<UIBindingEntry> m_Bindings;
    TEArray<uint64_t> m_ViewModelListenerHandles;

    TEWeakRef<UIWidget> m_Parent;
    TEArray<TERef<UIWidget>> m_Children;
    TEArray<TERef<UIWidget>> m_ScreenStack;
};

#pragma once
#include "PreRequisites.h"
#include "TimeUITypes.hpp"

struct TE_API WindowConfig
{
    TEVector2 Pos{-1.0f, -1.0f};
    TEVector2 Size{0.0f, 0.0f};
    bool *Open = nullptr;
    bool NoTitleBar = false;
    bool Collapsible = true;
    bool AutoScrollbar = true;
    bool Dockable = true;
    bool PassthroughBackground = false;
    UIWindowFlags Flags = UIWindowFlags::None;
};

struct TE_API PanelConfig
{
    UIDimension Width = UIDimension::Grow();
    UIDimension Height = UIDimension::Grow();
    bool Border = true;
    bool Scrollable = true;
    bool HorizontalScroll = false;
    bool Retained = false;
    const UISignalID *SignalIds = nullptr;
    size_t SignalCount = 0;
};

struct TE_API CardConfig
{
    TEString Subtitle;
    UIDimension Width = UIDimension::Grow();
    UIDimension Height = UIDimension::Fit();
    float Padding = 12.0f;
    float Rounding = 8.0f;
    bool ShowBorder = true;
    bool Elevated = false;
};

struct TE_API ButtonConfig
{
    UIDimension Width = UIDimension::Fit();
    UIDimension Height = UIDimension::Fit();
    TEString Tooltip;
    UIButtonContentAlign Align = UIButtonContentAlign::Center;
    bool Primary = false;
    bool Disabled = false;
    TEColor NormalBg{0.0f, 0.0f, 0.0f, 0.0f};
    TEColor HoveredBg{0.0f, 0.0f, 0.0f, 0.0f};
    TEColor ActiveBg{0.0f, 0.0f, 0.0f, 0.0f};
    TEColor BorderColor{0.0f, 0.0f, 0.0f, 0.0f};
    TEColor TextColor{0.0f, 0.0f, 0.0f, 0.0f};
    UINineSlice NormalSkin{};
    UINineSlice HoverSkin{};
    UINineSlice ActiveSkin{};
};

struct TE_API SliderConfig
{
    float Min = 0.0f;
    float Max = 1.0f;
    UIDimension Width = UIDimension::Grow();
    const char *Format = nullptr;
    UISliderLayout Layout = UISliderLayout::Overlay;
    UISliderThumbShape ThumbShape = UISliderThumbShape::Pill;
    TEString Tooltip;
};

struct TE_API DragConfig
{
    float Speed = 0.1f;
    float Min = 0.0f;
    float Max = 0.0f;
    const char *Format = "%.2f";
    TEString Tooltip;
};

struct TE_API InputConfig
{
    TEString Hint;
    UIDimension Width = UIDimension::Grow();
    bool Multiline = false;
    TEVector2 MultilineSize{260.0f, 100.0f};
    int32_t Step = 1;
    int32_t StepFast = 10;
    TEString Tooltip;
};

struct TE_API ComboConfig
{
    UIDimension Width = UIDimension::Grow();
    TEString Tooltip;
};

struct TE_API TableConfig
{
    int32_t ColumnCount = 2;
    float OuterWidth = 0.0f;
    bool ZebraRows = true;
    bool ResizableColumns = true;
};

struct TE_API DockConfig
{
    UISplitDir SplitDir = UISplitDir::None;
    float SplitRatio = 0.5f;
    UIDockZone DropZone = UIDockZone::Center;
};

struct TE_API TooltipConfig
{
    TEString Text;
    float DelaySeconds = 0.35f;
};

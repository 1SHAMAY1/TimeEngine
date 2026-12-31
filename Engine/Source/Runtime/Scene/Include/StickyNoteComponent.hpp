#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TEColor.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

TE_ENUM()
enum class EStickyNoteColor
{
    Yellow = 0,
    Blue = 1,
    Green = 2,
    Pink = 3,
    Dark = 4,
    Custom = 5
};

TE_CLASS(Component, DisplayName = "Sticky Note Component", Category = "Editor Tools", IconKey = "Graph/NoteNodeIcon")
class TE_API StickyNoteComponent
{
public:
    GENERATED_BODY(StickyNoteComponent)

    TEString Title = "Sticky Note";
    TEString Content = "Write notes here...";
    EStickyNoteColor ColorTheme = EStickyNoteColor::Yellow;
    TEColor CustomColor = TEColor(0.2f, 0.5f, 0.8f, 1.0f);
    TEVector2 Size = {220.0f, 130.0f};
    bool IsPinned = false;
    bool IsCollapsed = false;

    StickyNoteComponent() = default;
    ~StickyNoteComponent() = default;

    bool ContainsPoint(const TEMatrix4 &worldModel, const TEVector2 &point) const
    {
        // worldModel translation is the center/origin of the transform
        float cx = worldModel[3][0];
        float cy = worldModel[3][1];
        float w = (Size.x > 50.0f) ? Size.x : 220.0f;
        float h = IsCollapsed ? 26.0f : ((Size.y > 30.0f) ? Size.y : 130.0f);

        // Sticky notes are rendered with top-left aligned to Transform position
        return (point.x >= cx && point.x <= cx + w && point.y >= cy && point.y <= cy + h);
    }

    void OnDrawInspector();
};

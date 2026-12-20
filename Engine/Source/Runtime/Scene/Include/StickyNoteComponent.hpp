#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

enum class EStickyNoteColor
{
    Yellow = 0,
    Blue = 1,
    Green = 2,
    Pink = 3,
    Dark = 4,
    Custom = 5
};

class TE_API StickyNoteComponent : public TComponent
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
    virtual ~StickyNoteComponent() = default;

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual bool ContainsPoint(const TEMatrix4 &worldModel, const TEVector2 &point) const override
    {
        // worldModel translation is the center/origin of the transform
        float cx = worldModel[3][0];
        float cy = worldModel[3][1];
        float w = (Size.x > 50.0f) ? Size.x : 220.0f;
        float h = IsCollapsed ? 26.0f : ((Size.y > 30.0f) ? Size.y : 130.0f);

        // Sticky notes are rendered with top-left aligned to Transform position
        return (point.x >= cx && point.x <= cx + w &&
                point.y >= cy && point.y <= cy + h);
    }

    virtual void OnDrawInspector() override;
};

#ifdef TE_EDITOR
TE_REGISTER_ENUM(EStickyNoteColor,
       {"Yellow", EStickyNoteColor::Yellow},
       {"Blue", EStickyNoteColor::Blue},
       {"Green", EStickyNoteColor::Green},
       {"Pink", EStickyNoteColor::Pink},
       {"Dark", EStickyNoteColor::Dark},
       {"Custom", EStickyNoteColor::Custom})

TE_REGISTER_COMPONENT(StickyNoteComponent, "Sticky Note Component")
TE_REGISTER_PRESET(StickyNoteComponent, "Sticky Note", "Editor Tools",
                  [](EntityID id, EntityManager *em) { em->AddComponent<StickyNoteComponent>(id); })
TE_REGISTER_PROPERTY(StickyNoteComponent, TEString, Title, "Title")
TE_REGISTER_PROPERTY(StickyNoteComponent, TEString, Content, "Content")
TE_REGISTER_PROPERTY(StickyNoteComponent, EStickyNoteColor, ColorTheme, "Color Theme")
TE_REGISTER_PROPERTY(StickyNoteComponent, TEColor, CustomColor, "Custom Color")
TE_REGISTER_PROPERTY(StickyNoteComponent, TEVector2, Size, "Size")
TE_REGISTER_PROPERTY(StickyNoteComponent, bool, IsPinned, "Is Pinned")
TE_REGISTER_PROPERTY(StickyNoteComponent, bool, IsCollapsed, "Is Collapsed")
#endif

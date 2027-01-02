#include "PreRequisites.h"
#include "StickyNoteComponent.hpp"
#include "TimeGUI.hpp"

void StickyNoteComponent::OnDrawInspector()
{
    TimeGUI::TextColored(TEColor(0.9f, 0.8f, 0.2f, 1.0f), "Sticky Note Settings");
    TimeGUI::Separator();

    TimeGUI::InputText("Title", Title);

    TimeGUI::Text("Content:");
    TimeGUI::InputTextMultiline("##Content", Content, TEVector2(0.0f, 90.0f));

    TimeGUI::Separator();
    TimeGUI::Text("Appearance");

    int32_t currentTheme = static_cast<int32_t>(ColorTheme);
    TEArray<TEString> themes;
    themes.Add("Yellow");
    themes.Add("Blue");
    themes.Add("Green");
    themes.Add("Pink");
    themes.Add("Dark");
    themes.Add("Custom");
    if (TimeGUI::Combo("Color Theme", &currentTheme, themes))
    {
        ColorTheme = static_cast<EStickyNoteColor>(currentTheme);
    }

    if (ColorTheme == EStickyNoteColor::Custom)
    {
        TimeGUI::ColorPicker("Custom Tint", CustomColor);
    }

    if (TimeGUI::DragFloat2("Size (W, H)", Size, 1.0f, 60.0f, 1000.0f))
    {
        if (Size.x < 60.0f)
            Size.x = 60.0f;
        if (Size.y < 40.0f)
            Size.y = 40.0f;
    }

    TimeGUI::BeginRow(10.0f);
    TimeGUI::Checkbox("Pinned", &IsPinned);
    TimeGUI::Checkbox("Collapsed", &IsCollapsed);
    TimeGUI::EndRow();
}

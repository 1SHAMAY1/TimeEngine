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

    int currentTheme = static_cast<int>(ColorTheme);
    const char *themes[] = {"Yellow", "Blue", "Green", "Pink", "Dark", "Custom"};
    if (TimeGUI::Combo("Color Theme", &currentTheme, themes, 6))
    {
        ColorTheme = static_cast<EStickyNoteColor>(currentTheme);
    }

    if (ColorTheme == EStickyNoteColor::Custom)
    {
        float col[4] = {CustomColor.r, CustomColor.g, CustomColor.b, CustomColor.a};
        if (TimeGUI::ColorEdit4("Custom Tint", col))
        {
            CustomColor = TEColor(col[0], col[1], col[2], col[3]);
        }
    }

    float sizeVals[2] = {Size.x, Size.y};
    if (TimeGUI::DragFloat2("Size (W, H)", sizeVals, 1.0f, 60.0f, 1000.0f, "%.0f"))
    {
        Size.x = (sizeVals[0] >= 60.0f) ? sizeVals[0] : 60.0f;
        Size.y = (sizeVals[1] >= 40.0f) ? sizeVals[1] : 40.0f;
    }

    TimeGUI::Checkbox("Pinned", &IsPinned);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("Collapsed", &IsCollapsed);
}

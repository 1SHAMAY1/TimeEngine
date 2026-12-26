#include "PreRequisites.h"
#include "Editor/ViewportOverlays/OptionsViewportOverlay.hpp"
#include "CollisionTypes.hpp"
#include "TimeGUI.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Editor/Panels/IEditorPanel.hpp"

TE_REGISTER_VIEWPORT_OVERLAY(OptionsViewportOverlay);

OptionsViewportOverlay::OptionsViewportOverlay()
{
    ViewportOverlayItem item;
    item.id = "ViewportOptions";
    item.corner = ViewportOverlayCorner::TopLeft;
    item.alignment = ViewportOverlayAlignment::Left;
    item.priority = 0;
    item.ownerOverlay = this;
    ViewportOverlayRegistry::RegisterItem(item);
}

void OptionsViewportOverlay::OnRenderCustom(const TEString &itemId, TERef<EditorLayer> editor)
{
    float btnW = 28.0f;
    float btnH = 26.0f;
    if (TimeGUI::Button("##VpOptionsMenu", TEVector2(btnW, btnH)))
    {
        TimeGUI::OpenPopup("ViewportHamburgerPopup");
    }
    TEVector2 hMin = TimeGUI::GetItemRectMin();
    TEVector2 hCenter = TEVector2(hMin.x + 14.0f, hMin.y + 13.0f);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    EditorUtils::DrawVerticalEllipsisIcon(dl, hCenter, 16.0f, 0xFFFFFFFF);
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Viewport Display & Tools Menu");

    if (TimeGUI::BeginPopup("ViewportHamburgerPopup"))
    {
        static int shadingMode = 0; // 0 = Lit, 1 = Wireframe, 2 = Unlit
        TimeGUI::TextDisabled("Shading Mode");
        if (TimeGUI::RadioButton("Lit", shadingMode == 0))
        {
            shadingMode = 0;
        }
        if (TimeGUI::RadioButton("Wireframe", shadingMode == 1))
        {
            shadingMode = 1;
        }
        if (TimeGUI::RadioButton("Unlit", shadingMode == 2))
        {
            shadingMode = 2;
        }

        TimeGUI::Separator();

        TimeGUI::TextDisabled("Diagnostics");
        TimeGUI::Checkbox("Show Colliders", &TECollisionDebug::bShowOutlines);
        TimeGUI::Checkbox("Show Colliders in Game", &TECollisionDebug::bShowOutlinesInGame);
        auto profilerPanel = editor ? editor->GetPanelByID("ProfilerPanel") : nullptr;
        bool isProfilingVisible = profilerPanel ? profilerPanel->IsVisible() : false;
        if (TimeGUI::Checkbox("Profiling Tool", &isProfilingVisible))
        {
            if (profilerPanel)
                profilerPanel->SetVisible(isProfilingVisible);
        }

        TimeGUI::EndPopup();
    }
}

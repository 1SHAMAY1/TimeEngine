#include "PreRequisites.h"
#include "Application.hpp"
#include "CollisionTypes.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Project/Project.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"

static int32_t s_ViewportOptionsCaptureStage = 0;
static TEVector2 s_LastViewportOptionsAnchor = TEVector2(48.0f, 128.0f);

static void RenderViewportOptionsWidget(TERef<EditorLayer> editor)
{
    const float btnW = 28.0f;
    const float btnH = 26.0f;
    const bool clicked = TimeGUI::Button("##VpOptionsMenu", TEVector2(btnW, btnH));
    const TEVector4 hRect = TimeGUI::GetItemRect();
    if (hRect.z > 0.0f && hRect.w > 0.0f)
        s_LastViewportOptionsAnchor = TEVector2(hRect.x, hRect.y + hRect.w + 4.0f);

    if (s_ViewportOptionsCaptureStage == 2)
    {
        TimeGUI::SetAuditPointer(s_LastViewportOptionsAnchor, false, false, false);
        s_ViewportOptionsCaptureStage = 1;
    }
    else if (clicked || s_ViewportOptionsCaptureStage == 1)
    {
        TimeGUI::OpenPopup("ViewportHamburgerPopup");
        s_ViewportOptionsCaptureStage = 0;
    }
    const TEVector2 hCenter(hRect.x + 14.0f, hRect.y + 13.0f);
    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    EditorUtils::DrawVerticalEllipsisIcon(dl, hCenter, 16.0f, 0xFFFFFFFF);
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Viewport Display & Tools Menu");

    if (TimeGUI::BeginPopup("ViewportHamburgerPopup"))
    {
        const EShadingMode shadingMode = editor ? editor->GetShadingMode() : EShadingMode::Lit;
        TimeGUI::TextMuted("Shading Mode");
        if (TimeGUI::RadioButton("Lit", shadingMode == EShadingMode::Lit) && editor)
            editor->SetShadingMode(EShadingMode::Lit);
        if (TimeGUI::RadioButton("Wireframe", shadingMode == EShadingMode::Wireframe) && editor)
            editor->SetShadingMode(EShadingMode::Wireframe);
        if (TimeGUI::RadioButton("Unlit", shadingMode == EShadingMode::Unlit) && editor)
            editor->SetShadingMode(EShadingMode::Unlit);

        TimeGUI::Separator();

        TimeGUI::TextMuted("Diagnostics");
        TimeGUI::Checkbox("Show Colliders", &TECollisionDebug::bShowOutlines);
        TimeGUI::Checkbox("Show Colliders in Game", &TECollisionDebug::bShowOutlinesInGame);
        bool isProfilingVisible = EditorWorld::IsPanelOpen("ProfilerPanel");
        if (TimeGUI::Checkbox("Profiling Tool", &isProfilingVisible))
            EditorWorld::SetPanelOpen("ProfilerPanel", isProfilingVisible);

        TimeGUI::Separator();
        TimeGUI::TextMuted("Capture (Viewport Only)");
        if (Application::HasInstance())
        {
            auto makeTimestampTag = []() -> TEString
            { return PlatformUtils::FormatLocalTimeHMS().Replace(":", ""); };
            const TEString baseDir = Project::GetProjectDirectory().IsEmpty()
                                         ? TEString("Saved")
                                         : (Project::GetProjectDirectory() / "Saved");

            if (TimeGUI::MenuItem("Capture Viewport PNG"))
            {
                const TEString outPath = baseDir / "Screenshots" / ("Viewport_" + makeTimestampTag() + ".png");
                Application::Get().RequestViewportScreenshot(outPath);
                TimeGUI::CloseCurrentPopup();
            }

            const bool isRecording = Application::Get().IsRecording();
            if (TimeGUI::MenuItem(isRecording ? "Stop Viewport Recording" : "Record Viewport (MP4)"))
            {
                if (isRecording)
                {
                    Application::Get().StopRecording();
                }
                else
                {
                    const TEString outPath = baseDir / "Recordings" / ("Viewport_" + makeTimestampTag() + ".mp4");
                    Application::Get().SetRecordOutput(outPath, 60u, false, true, EVideoBackend::OpenH264MP4);
                }
                TimeGUI::CloseCurrentPopup();
            }
        }

        TimeGUI::EndPopup();
    }
}

static UICaptureTargetDesc BuildViewportOptionsPopupCaptureTarget()
{
    UICaptureTargetDesc t;
    t.TargetId = "popup/viewport_options";
    t.Category = EUICaptureCategory::Popup;
    t.Description = "Viewport Display & Tools Menu";
    t.WarmupFrames = 7u;
    t.SupportsInputAudit = true;
    t.PrepareFn = [](const TEString &)
    {
        s_ViewportOptionsCaptureStage = 2;
        return true;
    };
    t.RestoreFn = []()
    {
        s_ViewportOptionsCaptureStage = 0;
        TimeGUI::ClearAuditPointer();
        TimeGUI::CloseCurrentPopup();
    };
    return t;
}

TE_REGISTER_UI_CAPTURE_TARGET(ViewportOptionsPopup, BuildViewportOptionsPopupCaptureTarget);

static EditorSessionContributorDesc BuildOptionsViewportContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Viewport.Options";
    desc.OnAttachFn = [](TERef<EditorLayer> editor)
    {
        EditorCommandComponent cmd;
        cmd.ID = "ViewportOptions";
        cmd.Label = "";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ViewportTL;
        place.Priority = 0;
        place.Width = 28.0f;
        place.CustomDrawFn = [editor]() { RenderViewportOptionsWidget(editor); };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(ViewportOptionsOverlay, BuildOptionsViewportContributor);

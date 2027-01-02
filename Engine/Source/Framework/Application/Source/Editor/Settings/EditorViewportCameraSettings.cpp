#include "PreRequisites.h"
#include "Editor/Settings/EditorViewportCameraSettings.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Layers/EditorLayer.hpp"
#include "PropertyDrawers.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"

EditorViewportCameraConfig &EditorViewportCameraConfig::Get()
{
    static EditorViewportCameraConfig s_Config;
    return s_Config;
}

static void DrawEditorViewportCameraSettings()
{
    TEPropertyDrawerRegistry::Get().DrawReflectedStruct("EditorViewportCameraConfig",
                                                        &EditorViewportCameraConfig::Get());

    if (EditorLayer *editor = EditorLayer::GetActive())
    {
        TimeGUI::Spacing(6.0f);
        TimeGUIToolkit::SectionHeader("Active Camera State");

        TEVector camPos = editor->GetCameraPosition();
        float posArr[3] = {camPos.x, camPos.y, camPos.z};
        if (TimeGUI::DragFloat3("Position (X, Y, Z)", posArr, 0.1f))
            editor->SetCameraPosition(TEVector(posArr[0], posArr[1], posArr[2]));

        float zoom = editor->GetCameraZoom();
        if (TimeGUI::SliderFloat("Zoom Level", &zoom, 0.01f, 20.0f, "%.2fx"))
            editor->SetCameraZoom(zoom);
    }
}

static SettingsPageComponent BuildEditorViewportCameraSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Editor;
    page.PageId = "Editor.Viewport.Camera";
    page.Category = "Viewport";
    page.DisplayName = "Camera Navigation";
    page.Tooltip = "Viewport pan/zoom sensitivity, smooth damping, and live active camera transform";
    page.Order = 30;
    page.TargetStructTypeId = TEReflectionRegistry::Get().InternTypeId("EditorViewportCameraConfig");
    page.TargetDataPtr = &EditorViewportCameraConfig::Get();
    page.CustomDrawFn = DrawEditorViewportCameraSettings;
    page.ResetToDefaultsFn = []() { EditorViewportCameraConfig::Get() = EditorViewportCameraConfig{}; };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(EditorViewportCameraSettings, BuildEditorViewportCameraSettingsPage);

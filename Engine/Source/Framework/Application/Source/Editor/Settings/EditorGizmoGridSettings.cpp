#include "PreRequisites.h"
#include "Editor/Settings/EditorGizmoGridSettings.hpp"
#include "Editor/ECS/EditorWorld.hpp"

EditorGizmoGridConfig &EditorGizmoGridConfig::Get()
{
    static EditorGizmoGridConfig s_Config;
    return s_Config;
}

static SettingsPageComponent BuildEditorGizmoGridSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Editor;
    page.PageId = "Editor.Viewport.GizmoGrid";
    page.Category = "Viewport";
    page.DisplayName = "Gizmo & Grid Snapping";
    page.Tooltip = "Transform gizmo scaling, snap increments, and viewport grid display";
    page.Order = 20;
    page.TargetStructTypeId = TEReflectionRegistry::Get().InternTypeId("EditorGizmoGridConfig");
    page.TargetDataPtr = &EditorGizmoGridConfig::Get();
    page.ResetToDefaultsFn = []() { EditorGizmoGridConfig::Get() = EditorGizmoGridConfig{}; };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(EditorGizmoGridSettings, BuildEditorGizmoGridSettingsPage);

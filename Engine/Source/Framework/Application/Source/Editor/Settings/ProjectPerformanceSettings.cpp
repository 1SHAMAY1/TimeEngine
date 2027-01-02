#include "PreRequisites.h"
#include "Editor/Settings/ProjectPerformanceSettings.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Project/Project.hpp"
#include "Settings/GeneralEngineSettings.hpp"

ProjectPerformanceConfig &ProjectPerformanceConfig::Get()
{
    static ProjectPerformanceConfig s_Config;
    return s_Config;
}

void ProjectPerformanceConfig::SyncFromEngine()
{
    const auto &settings = GeneralEngineSettings::Get();
    auto &cfg = Get();
    cfg.TargetFrameRate = settings.GetTargetFrameRate();
    cfg.UnlimitedFrameRate = settings.IsUnlimitedFrameRate();
    cfg.VSyncMode = settings.GetVSyncMode();
    cfg.MaxFrameRate = settings.GetMaxFrameRate();
    cfg.MinFrameRate = settings.GetMinFrameRate();
    cfg.MaxDrawCalls = static_cast<int32>(settings.GetMaxDrawCalls());
    cfg.MaxTriangles = static_cast<int32>(settings.GetMaxTriangles());
    cfg.MaxVertices = static_cast<int32>(settings.GetMaxVertices());
    cfg.MaxTextures = static_cast<int32>(settings.GetMaxTextures());
    cfg.ShowFPS = settings.IsShowFPSEnabled();
    cfg.ShowPerformanceMetrics = settings.IsShowPerformanceMetricsEnabled();
    cfg.ShowWireframe = settings.IsShowWireframeEnabled();
    cfg.ShowBoundingBoxes = settings.IsShowBoundingBoxesEnabled();
}

void ProjectPerformanceConfig::ApplyToEngine()
{
    auto &settings = GeneralEngineSettings::Get();
    auto &cfg = Get();
    if (cfg.TargetFrameRate < 15.0f)
        cfg.TargetFrameRate = 15.0f;
    else if (cfg.TargetFrameRate > 360.0f)
        cfg.TargetFrameRate = 360.0f;
    if (cfg.MaxFrameRate < 0.0f)
        cfg.MaxFrameRate = 0.0f;
    else if (cfg.MaxFrameRate > 1000.0f)
        cfg.MaxFrameRate = 1000.0f;
    if (cfg.MinFrameRate < 5.0f)
        cfg.MinFrameRate = 5.0f;
    else if (cfg.MinFrameRate > 60.0f)
        cfg.MinFrameRate = 60.0f;

    settings.SetTargetFrameRate(cfg.TargetFrameRate);
    settings.SetUnlimitedFrameRate(cfg.UnlimitedFrameRate);
    settings.SetVSyncMode(cfg.VSyncMode);
    settings.SetMaxFrameRate(cfg.MaxFrameRate);
    settings.SetMinFrameRate(cfg.MinFrameRate);
    settings.SetMaxDrawCalls(static_cast<uint32_t>(cfg.MaxDrawCalls > 100 ? cfg.MaxDrawCalls : 100));
    settings.SetMaxTriangles(static_cast<uint32_t>(cfg.MaxTriangles > 1000 ? cfg.MaxTriangles : 1000));
    settings.SetMaxVertices(static_cast<uint32_t>(cfg.MaxVertices > 1000 ? cfg.MaxVertices : 1000));
    settings.SetMaxTextures(static_cast<uint32_t>(cfg.MaxTextures > 10 ? cfg.MaxTextures : 10));
    settings.SetShowFPS(cfg.ShowFPS);
    settings.SetShowPerformanceMetrics(cfg.ShowPerformanceMetrics);
    settings.SetShowWireframe(cfg.ShowWireframe);
    settings.SetShowBoundingBoxes(cfg.ShowBoundingBoxes);

    Project::SaveProjectSettings();
    settings.SaveToFile(settings.GetConfigPath() + "EngineSettings.ini");
}

static SettingsPageComponent BuildProjectPerformanceSettingsPage()
{
    ProjectPerformanceConfig::SyncFromEngine();

    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Engine.Performance";
    page.Category = "Engine";
    page.DisplayName = "Performance & Budgets";
    page.Tooltip = "Frame pacing, VSync, runtime draw/memory budgets, and debug overlays";
    page.Order = 30;
    page.TargetStructTypeId = TEReflectionRegistry::Get().InternTypeId("ProjectPerformanceConfig");
    page.TargetDataPtr = &ProjectPerformanceConfig::Get();
    page.OnChangedFn = []() { ProjectPerformanceConfig::ApplyToEngine(); };
    page.ResetToDefaultsFn = []()
    {
        ProjectPerformanceConfig::Get() = ProjectPerformanceConfig{};
        ProjectPerformanceConfig::ApplyToEngine();
    };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectPerformanceSettings, BuildProjectPerformanceSettingsPage);

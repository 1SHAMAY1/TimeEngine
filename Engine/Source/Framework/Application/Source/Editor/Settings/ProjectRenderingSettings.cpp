#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Project/Project.hpp"
#include "Settings/GeneralEngineSettings.hpp"
#include "Packaging/GamePackager.hpp"
#include "RendererContext.hpp"
#include "GraphicsAPI.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"

static void DrawProjectRenderingSettings()
{
    auto &settings = GeneralEngineSettings::Get();
    const UITheme theme = TimeGUI::GetTheme();

#if !defined(TE_PLATFORM_MACOS)
    TimeGUIToolkit::SectionHeader("Graphics Backend & Hardware");

#if defined(TE_PLATFORM_WINDOWS)
    static const GraphicsAPI s_AvailableAPIs[] = {GraphicsAPI::OpenGL, GraphicsAPI::DirectX11, GraphicsAPI::Vulkan,
                                                  GraphicsAPI::OpenGLES};
#elif defined(TE_PLATFORM_LINUX)
    static const GraphicsAPI s_AvailableAPIs[] = {GraphicsAPI::OpenGL, GraphicsAPI::Vulkan, GraphicsAPI::OpenGLES};
#else
    static const GraphicsAPI s_AvailableAPIs[] = {GraphicsAPI::OpenGL};
#endif
    constexpr int s_APICount = static_cast<int>(sizeof(s_AvailableAPIs) / sizeof(s_AvailableAPIs[0]));

    const GraphicsAPI currentAPI = RendererContext::GetAPI();
    int currentIdx = 0;
    TEArray<TEString> apiNameList;
    for (int i = 0; i < s_APICount; ++i)
    {
        apiNameList.Add(GamePackager::GetRendererDisplayName(s_AvailableAPIs[i]));
        if (s_AvailableAPIs[i] == currentAPI)
            currentIdx = i;
    }

    if (TimeGUI::Combo("Active Graphics API", &currentIdx, apiNameList, UIDimension::Px(280.0f)))
    {
        if (currentIdx >= 0 && currentIdx < s_APICount)
        {
            RendererContext::SetAPI(s_AvailableAPIs[currentIdx]);
            Project::SaveProjectSettings();
            settings.SaveToFile(settings.GetConfigPath() + "EngineSettings.ini");
        }
    }

    TimeGUI::Spacing(2.0f);
    TimeGUI::TextMuted("Requires application restart to initialize the selected Graphics Context.");
    TimeGUI::Spacing(6.0f);
#endif

    const TEString gpuVendor = RendererContext::GetGPUVendor();
    const TEString gpuRenderer = RendererContext::GetGPURenderer();
    const TEString gpuType = RendererContext::GetGPUType();

    TimeGUI::TextColored(theme.Accent, "Active GPU Hardware:");
    TimeGUI::Text(TEString("  - Vendor:   ") + (gpuVendor.IsEmpty() ? "Auto-detected" : gpuVendor));
    TimeGUI::Text(TEString("  - Device:   ") + (gpuRenderer.IsEmpty() ? "Primary Adapter" : gpuRenderer));
    TimeGUI::Text(TEString("  - GPU Type: ") + gpuType);

    TimeGUI::Spacing(6.0f);
    TimeGUIToolkit::SectionHeader("Default Viewport & Display Pipeline");

    const float *rawClear = settings.GetClearColor();
    TEColor clearColor(rawClear[0], rawClear[1], rawClear[2], rawClear[3]);
    if (TimeGUI::ColorEdit4("Clear Color", clearColor))
        settings.SetClearColor(clearColor.r, clearColor.g, clearColor.b, clearColor.a);

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Pipeline Stages");

    bool depthTest = settings.IsDepthTestEnabled();
    if (TimeGUI::Checkbox("Depth Test", &depthTest))
        settings.SetDepthTest(depthTest);

    bool blending = settings.IsBlendingEnabled();
    if (TimeGUI::Checkbox("Alpha Blending", &blending))
        settings.SetBlending(blending);

    bool culling = settings.IsCullingEnabled();
    if (TimeGUI::Checkbox("Backface Culling", &culling))
        settings.SetCulling(culling);

    bool multisampling = settings.IsMultisamplingEnabled();
    if (TimeGUI::Checkbox("Multisampling (MSAA)", &multisampling))
        settings.SetMultisampling(multisampling);
}

static SettingsPageComponent BuildProjectRenderingSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Rendering.Display";
    page.Category = "Rendering";
    page.DisplayName = "Quality & Display";
    page.Tooltip = "RHI backend selection, GPU telemetry, clear color, and pipeline stage defaults";
    page.Order = 40;
    page.RequiresRestart = true;
    page.CustomDrawFn = DrawProjectRenderingSettings;
    page.ResetToDefaultsFn = []()
    {
        auto &settings = GeneralEngineSettings::Get();
        settings.SetClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        settings.SetDepthTest(true);
        settings.SetBlending(true);
        settings.SetCulling(true);
        settings.SetMultisampling(false);
    };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectRenderingSettings, BuildProjectRenderingSettingsPage);

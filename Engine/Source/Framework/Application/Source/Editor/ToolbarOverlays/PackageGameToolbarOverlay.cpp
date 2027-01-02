#include "PreRequisites.h"
#include "Editor/ToolbarOverlays/PackageGameToolbarOverlay.hpp"
#include "Log.h"
#include "Packaging/GamePackager.hpp"
#include "Project/Project.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"

static bool s_ShowPackageModal = false;
static bool s_IsPackaging = false;
static bool s_PackagingFinished = false;
static bool s_PackagingSucceeded = false;
static float s_PackageProgress = 0.0f;
static TEString s_PackageStatus = "Ready to package.";
static TEArray<TEString> s_PackageConsoleLogs;

static void DrawPackageProjectModal();

// Modal Configuration State
static TEString s_OutputExeName = "MyGame";
static TEString s_OutputDirectory = "";
static int s_PlatformIndex = 0;      // 0: Windows x64, 1: Linux x64, 2: macOS, 3: WebAssembly
static int s_ConfigIndex = 1;        // 0: Development, 1: Shipping
static int s_RendererIndex = 0;      // 0: Auto/Default, 1: DirectX11, 2: Vulkan, 3: OpenGL, 4: Metal, 5: OpenGLES
static int s_PackagingModeIndex = 0; // 0: ChunkedPak (.techunk), 1: Loose Files
static bool s_GenerateInis = true;
static bool s_OpenFolderOnDone = true;

void PackageGameToolbarOverlay::OpenPackageModal()
{
    s_ShowPackageModal = true;
    s_PackageProgress = 0.0f;
    s_PackageStatus = "Ready to package.";
    s_PackagingFinished = false;
    s_PackagingSucceeded = false;
    s_PackageConsoleLogs.Clear();

    if (Project::GetActive())
    {
        TEString name = Project::GetActiveConfig().Name;
        if (!name.IsEmpty())
            s_OutputExeName = name;
        s_OutputDirectory = Project::GetProjectDirectory() / "Build";
    }
    else
    {
        s_OutputDirectory = TEFileSystem::GetCurrentWorkingDirectory() / "Build";
    }
}

static void RenderPackageGameToolbarButton();

static EditorSessionContributorDesc BuildPackageGameContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Toolbar.PackageGame";
    desc.OnAttachFn = [](TERef<EditorLayer>)
    {
        EditorCommandComponent cmd;
        cmd.ID = "PackageGameButton";
        cmd.Label = "##PackageGameButton";
        cmd.Tooltip = "Package Game as Standalone Executable";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarRight;
        place.Priority = 1;
        place.Width = 34.0f;
        place.CustomDrawFn = RenderPackageGameToolbarButton;
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(PackageGameToolbar, BuildPackageGameContributor);

static void RenderPackageGameToolbarButton()
{
    const float btnWidth = 34.0f;
    const float btnHeight = 28.0f;

    bool clicked = TimeGUI::Button("##PackageGameButton", TEVector2(btnWidth, btnHeight));
    const TEVector4 btnRect = TimeGUI::GetItemRect();
    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::BeginTooltip();
        TimeGUI::Text("Package Game (Windows, Linux, macOS, Web)");
        TimeGUI::EndTooltip();
    }

    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    const TEVector2 center(btnRect.x + btnWidth * 0.5f, btnRect.y + btnHeight * 0.5f);
    EditorUtils::DrawPackageIcon(dl, center, 18.0f, 0xFFFFFFFF);

    if (clicked)
        PackageGameToolbarOverlay::OpenPackageModal();
}

static void DrawPackageProjectModal()
{
    if (!s_ShowPackageModal)
        return;

    auto DrawCombo = [](const TEString &label, int &idx, const char *const *items, int count)
    {
        const TEString preview = (idx >= 0 && idx < count) ? TEString(items[idx]) : TEString("");
        if (TimeGUI::BeginCombo(label, preview))
        {
            for (int i = 0; i < count; ++i)
            {
                if (TimeGUI::Selectable(items[i], idx == i))
                    idx = i;
            }
            TimeGUI::EndCombo();
        }
    };

    if (TimeGUI::BeginModal("Package Project as Standalone Distribution", &s_ShowPackageModal,
                            TEVector2(780.0f, 680.0f)))
    {
        // ── Top Header Banner ──────────────────────────────────────────────────
        TimeGUI::TextColored(TEColor(0.35f, 0.95f, 0.65f, 1.0f), "Standalone Distribution & Asset Packager");
        TimeGUI::TextMuted("Cooks assets, generates user INIs, chunks archives, and bundles platform binaries.");
        TimeGUI::Separator();

        // ── Card 1: Target Platform & Configuration ────────────────────
        if (TimeGUI::BeginPanel("##PlatformCard", TEVector2(0, 135.0f), true))
        {
            TimeGUI::TextColored(TEColor(0.4f, 0.75f, 1.0f, 1.0f), "Target Platform & Architecture");
            TimeGUI::Separator();

            const char *platforms[] = {"Windows (x64 / PE64)", "Linux (x86_64 / ELF)",
                                       "macOS (Apple Silicon / App Bundle)", "WebAssembly / HTML5"};
            DrawCombo("Platform", s_PlatformIndex, platforms, 4);

            const char *configs[] = {"Development (Diagnostics, Attached Console, Debug Symbols)",
                                     "Shipping (Optimized Single-App, Stripped Metadata, Silent)"};
            DrawCombo("Configuration", s_ConfigIndex, configs, 2);

            const char *renderers[] = {"Auto / Platform Default", "DirectX 11 (Windows)", "Vulkan (Cross-Platform)",
                                       "OpenGL 4.5 Core",         "Metal (macOS)",        "OpenGL ES 3.0 (Web)"};
            DrawCombo("Graphics API", s_RendererIndex, renderers, 6);

            TimeGUI::EndPanel();
        }

        // ── Card 2: Executable & Output Destination ────────────────────
        if (TimeGUI::BeginPanel("##DestinationCard", TEVector2(0, 115.0f), true))
        {
            TimeGUI::TextColored(TEColor(0.4f, 0.75f, 1.0f, 1.0f), "Output Destination");
            TimeGUI::Separator();

            const float destW = Max(180.0f, TimeGUI::GetAvailableRegion().x);
            TimeGUI::BeginRow(8.0f, 28.0f, UIAlign::Center);
            TimeGUI::Text("Executable Name:");
            TimeGUI::InputText("##OutputExeName", s_OutputExeName, UIDimension::Px(Max(140.0f, destW - 140.0f)));
            TimeGUI::EndRow();

            TimeGUI::BeginRow(8.0f, 28.0f, UIAlign::Center);
            TimeGUI::Text("Output Directory:");
            TimeGUI::InputText("##OutputDirectory", s_OutputDirectory, UIDimension::Px(Max(140.0f, destW - 235.0f)));
            if (TimeGUI::Button("Browse...", TEVector2(85.0f, 28.0f)))
            {
                TEString chosen = PlatformUtils::OpenFolder(s_OutputDirectory);
                if (!chosen.IsEmpty())
                    s_OutputDirectory = chosen;
            }
            TimeGUI::EndRow();

            TimeGUI::EndPanel();
        }

        // ── Card 3: Optimization & Packaging Options ──────────────────
        if (TimeGUI::BeginPanel("##OptionsCard", TEVector2(0, 95.0f), true))
        {
            TimeGUI::TextColored(TEColor(0.4f, 0.75f, 1.0f, 1.0f), "Packaging & Optimization Options");
            TimeGUI::Separator();

            const char *pkgModes[] = {"Chunked Pak Archives (.techunk) [Recommended]",
                                      "Loose Files (Raw cooked directory)"};
            DrawCombo("Asset Mode", s_PackagingModeIndex, pkgModes, 2);

            TimeGUI::BeginRow(20.0f);
            TimeGUI::Checkbox("Generate Config INIs", &s_GenerateInis);
            TimeGUI::Checkbox("Open Output Folder on Completion", &s_OpenFolderOnDone);
            TimeGUI::EndRow();

            TimeGUI::EndPanel();
        }

        PanelConfig termCardCfg;
        termCardCfg.Width = UIDimension::Grow();
        termCardCfg.Height = UIDimension::Px(140.0f);
        termCardCfg.Border = true;
        termCardCfg.Scrollable = false;
        if (TimeGUI::BeginPanel("##TerminalCard", termCardCfg))
        {
            const UITheme theme = TimeGUI::GetTheme();
            const float barW = Max(120.0f, TimeGUI::GetAvailableRegion().x);
            const float barH = 14.0f;
            TimeGUI::Spacer(TEVector2(barW, barH));
            const TEVector4 barRect = TimeGUI::GetItemRect();
            const TimeGUIDrawList tdl = TimeGUI::GetDrawList();
            tdl.AddRectFilled(TEVector2(barRect.x, barRect.y), TEVector2(barRect.x + barW, barRect.y + barH),
                              theme.Background, 4.0f);
            if (s_PackageProgress > 0.0f)
            {
                const TEColor barColor =
                    s_PackagingFinished ? (s_PackagingSucceeded ? theme.Success : theme.Error) : theme.Accent;
                tdl.AddRectFilled(TEVector2(barRect.x, barRect.y),
                                  TEVector2(barRect.x + barW * s_PackageProgress, barRect.y + barH), barColor, 4.0f);
            }

            if (ScopedPanel termOut{"##TerminalOutput", TEVector2(0.0f, 85.0f), false})
            {
                if (s_PackageConsoleLogs.IsEmpty())
                {
                    TimeGUI::TextMuted(" [INFO] Ready. Click 'Start Packaging' below to initiate pipeline.");
                }
                else
                {
                    for (size_t i = 0; i < s_PackageConsoleLogs.Num(); ++i)
                    {
                        const TEString &logLine = s_PackageConsoleLogs[i];
                        if (logLine.Contains("[ERROR]") || logLine.Contains("Error:") || logLine.Contains("failed"))
                            TimeGUI::TextColored(theme.Error, logLine);
                        else if (logLine.Contains("[SUCCESS]") || logLine.Contains("succeeded"))
                            TimeGUI::TextColored(theme.Success, logLine);
                        else if (logLine.Contains("[WARN]"))
                            TimeGUI::TextColored(theme.Warning, logLine);
                        else
                            TimeGUI::Text(logLine);
                    }
                }
            }
            TimeGUI::EndPanel();
        }

        // ── Action Buttons Footer ─────────────────────────────────────────
        TimeGUI::BeginRow(12.0f);
        if (s_IsPackaging)
            TimeGUI::BeginDisabled(true);

        if (TimeGUI::Button(s_IsPackaging ? "Packaging in Progress..." : "Start Packaging", TEVector2(180.0f, 34.0f)) &&
            !s_IsPackaging)
        {
            s_IsPackaging = true;
            s_PackagingFinished = false;
            s_PackagingSucceeded = false;
            s_PackageProgress = 0.05f;
            s_PackageStatus = "Dispatching build task to TaskSystem...";
            s_PackageConsoleLogs.Clear();
            s_PackageConsoleLogs.Add("[INFO] Initializing TimeEngine Cross-Platform Build Pipeline...");

            PackageOptions opt;
            opt.Platform = static_cast<EPackagePlatform>(s_PlatformIndex);
            opt.Configuration =
                (s_ConfigIndex == 1 ? EPackageConfiguration::Shipping : EPackageConfiguration::Development);
            opt.PackagingMode =
                (s_PackagingModeIndex == 0 ? EAssetPackagingMode::ChunkedPak : EAssetPackagingMode::LooseFiles);

            switch (s_RendererIndex)
            {
            case 1:
                opt.PreferredRenderer = GraphicsAPI::DirectX11;
                break;
            case 2:
                opt.PreferredRenderer = GraphicsAPI::Vulkan;
                break;
            case 3:
                opt.PreferredRenderer = GraphicsAPI::OpenGL;
                break;
            case 4:
                opt.PreferredRenderer = GraphicsAPI::Metal;
                break;
            case 5:
                opt.PreferredRenderer = GraphicsAPI::OpenGLES;
                break;
            default:
                opt.PreferredRenderer = GraphicsAPI::None;
                break;
            }

            if (Project::GetActive())
                opt.ProjectPath = Project::GetProjectDirectory() / (Project::GetActiveConfig().Name + ".teproj");
            else
                opt.ProjectPath = TEFileSystem::GetCurrentWorkingDirectory() / "Default.teproj";

            if (s_OutputDirectory.IsEmpty())
            {
                opt.OutputDirectory = Project::GetActive() ? (Project::GetProjectDirectory() / "Build")
                                                           : (TEFileSystem::GetCurrentWorkingDirectory() / "Build");
            }
            else
            {
                opt.OutputDirectory = s_OutputDirectory;
            }

            opt.OutputExecutableName = s_OutputExeName;
            opt.GenerateIniConfigs = s_GenerateInis;
            opt.OpenFolderOnComplete = s_OpenFolderOnDone;

            GamePackager::PackageGameAsync(
                opt,
                [](float progress, const TEString &status)
                {
                    s_PackageProgress = progress;
                    s_PackageStatus = status;
                    s_PackageConsoleLogs.Add(" [BUILD] " + status);
                },
                [opt](bool success)
                {
                    s_IsPackaging = false;
                    s_PackagingFinished = true;
                    s_PackagingSucceeded = success;
                    if (success)
                    {
                        s_PackageProgress = 1.0f;
                        s_PackageStatus = "Package generated successfully in: " + opt.OutputDirectory;
                        s_PackageConsoleLogs.Add("[SUCCESS] Build succeeded! Package written to: " +
                                                 opt.OutputDirectory);
                    }
                    else
                    {
                        s_PackageStatus = "Packaging failed. Check engine logs for error details.";
                        s_PackageConsoleLogs.Add("[ERROR] Packaging pipeline encountered a fatal error.");
                    }
                });
        }

        if (s_IsPackaging)
            TimeGUI::EndDisabled();

        if (TimeGUI::Button("Close", TEVector2(100.0f, 34.0f)))
        {
            s_ShowPackageModal = false;
        }
        TimeGUI::EndRow();

        TimeGUI::EndModal();
    }
}

static EditorModalComponent BuildPackageModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "package";
    m.Title = "Package Project as Standalone Distribution";
    m.Priority = 120;
    m.IsOpenFn = []() { return s_ShowPackageModal; };
    m.DrawFn = DrawPackageProjectModal;
    m.OpenForCaptureFn = [](const TEString &) { PackageGameToolbarOverlay::OpenPackageModal(); };
    m.CloseForCaptureFn = []() { s_ShowPackageModal = false; };
    return m;
}

TE_REGISTER_EDITOR_MODAL(PackageProjectModal, BuildPackageModalDesc);

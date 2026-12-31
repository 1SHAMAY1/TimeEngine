#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Application.hpp"
#include "EntryPoint.h"
#include "TimeGUI.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/ECS/UICaptureSystem.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Plugin/PluginManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "Audio/AudioEngine.hpp"
#include "AssetManager.hpp"
#include "Log.h"
#include "RenderCommand.hpp"
#include "RendererContext.hpp"

static TEString ResolveAssetPath(const TEString &path)
{
    if (path.IsEmpty() || TEFileSystem::Exists(path))
        return path;

    TEString root = PlatformUtils::GetEngineRootDirectory();
    if (!root.IsEmpty() && TEFileSystem::Exists(root / path))
        return root / path;

    return path;
}

static TEString ClassifyEditorCategory(const TEString &typeName, const TEString &ext)
{
    TEString t = typeName.ToLower();
    TEString e = ext.ToLower();

    if (t.Contains("skeletal") || t.Contains("anim") || t.Contains("flipbook") || e.Contains("skeleton") ||
        e.Contains("animstate") || e.Contains("flipbook"))
        return "Animation & Rigging";

    if (t.Contains("sprite") || t.Contains("tile") || t.Contains("texture") || t.Contains("material") ||
        t.Contains("particle") || e.Contains("sprite") || e.Contains("sheet") || e.Contains("tile") ||
        e.Contains("texture") || e.Contains("mat") || e.Contains("particle"))
        return "2D & Rendering";

    if (t.Contains("audio") || t.Contains("sound") || t.Contains("tts") || e.Contains("audio") || e.Contains("sound") ||
        e.Contains("tts"))
        return "Audio";

    if (t.Contains("ui") || t.Contains("font") || t.Contains("richtext") || t.Contains("markdown") ||
        e.Contains(".md") || e.Contains("teui") || e.Contains("tefont") || e.Contains("terichtext"))
        return "UI & Typography";

    if (t.Contains("player") || t.Contains("gamemanager") || t.Contains("movement") || t.Contains("input") ||
        t.Contains("save") || t.Contains("statetree") || t.Contains("dialogue") || t.Contains("pcg"))
        return "Gameplay & AI";

    if (t.Contains("data") || t.Contains("string") || t.Contains("script") || e.Contains("script") ||
        e.Contains("table") || e.Contains("dataasset"))
        return "Data & Scripting";

    return "Other";
}

class AssetEditorHostLayer
{
public:
    AssetEditorHostLayer(const TEString &initialAssetPath, const TEString &initialEditorType,
                         const UICaptureConfig &captureCfg = UICaptureConfig(),
                         const CLIParsedArgs &parsedArgs = CLIParsedArgs())
        : m_InitialAsset(initialAssetPath), m_InitialEditor(initialEditorType),
          m_ShowCatalog(initialAssetPath.IsEmpty() && initialEditorType.IsEmpty() && !captureCfg.HasCaptureRequest()),
          m_CaptureConfig(captureCfg), m_ParsedArgs(parsedArgs)
    {
    }

    static AppScreenComponent BuildScreen(TERef<AssetEditorHostLayer> self)
    {
        AppScreenComponent screen;
        screen.Id = "AssetEditorHostLayer";
        screen.Priority = 10;
        screen.OnAttachFn = [self]() { self->OnAttach(); };
        screen.OnDetachFn = [self]() { self->OnDetach(); };
        screen.OnUpdateFn = [self](Timestep ts) { self->OnUpdate(ts); };
        screen.OnRenderFn = [self]() { self->OnRender(); };
        screen.OnTimeGUIRenderFn = [self]() { self->OnTimeGUIRender(); };
        return screen;
    }

    void OnAttach()
    {
        EditorUtils::SetEditorThemeColors();
        if (!AudioEngine::IsInitialized())
        {
            AudioEngine::Initialize();
        }
        PluginManager::Initialize();
        const auto &discoveredPlugins = PluginManager::GetDiscoveredPlugins();
        for (size_t i = 0; i < discoveredPlugins.Num(); ++i)
        {
            PluginManager::LoadPlugin(discoveredPlugins[i].Path);
        }
        CLIRegistry::Get().InvokeFlagHandlers(m_ParsedArgs, TECast<uint32>(ECLITargetApp::AssetHost));
        UIIconAtlas::Get().Initialize();
        AssetEditorRegistry::Init();

        if (m_CaptureConfig.HasCaptureRequest())
        {
            UICaptureSystem::SetActiveConfig(m_CaptureConfig);
        }
        else if (!m_InitialAsset.IsEmpty())
        {
            TEString resolved = ResolveAssetPath(m_InitialAsset);
            if (TEFileSystem::Exists(resolved))
            {
                AssetEditorRegistry::OpenAsset(resolved);
            }
        }
        else if (!m_InitialEditor.IsEmpty())
        {
            AssetEditorDescriptorComponent *desc = AssetEditorRegistry::FindDescriptor(m_InitialEditor);
            if (desc)
            {
                TEString dummyPath = "New_" + m_InitialEditor + desc->Extension;
                AssetEditorRegistry::OpenAsset(dummyPath, desc->AssetType);
            }
        }
    }

    void OnDetach()
    {
        AssetEditorRegistry::Clear();
        UIIconAtlas::Get().Shutdown();
    }

    void OnUpdate(Timestep ts) { (void)ts; }

    void OnRender() { AssetEditorRegistry::OnRender(); }

    void OnTimeGUIRender()
    {
        // Create fullscreen host DockSpace and dock all opened asset editors into it
        if (TimeGUI::BeginWindow("AssetEditorHostDockRoot", nullptr, true, TEVector2(0.0f, 0.0f),
                                 TimeGUI::GetDisplaySize()))
        {
            uint32 dockspaceID = TimeGUI::GetID("AssetEditorHostLayer_Dockspace");
            TimeGUI::DockSpace(dockspaceID, TEVector2(0.0f, 0.0f));
            AssetEditorRegistry::SetDefaultDockID(dockspaceID);
            TimeGUI::EndWindow();
        }

        // Render the active asset editor tabs
        AssetEditorRegistry::OnTimeGUIRender();

        // Render the Visual Asset Editor Studio Selector window when visible
        if (m_ShowCatalog)
            UI_DrawEditorCatalog();

        // Top-most modals (Import Settings, Asset Picker, File Browser, Tile Properties, etc.)
        EditorModalSystem::RenderModals();

        // Unified Pure-ECS universal capture & input-audit driver
        UICaptureSystem::TickDriver(true);
    }

private:
    void UI_DrawEditorCatalog()
    {
        bool openCatalog = m_ShowCatalog;
        if (TimeGUI::BeginWindow("Asset Editor Test Studio", &openCatalog, false, TEVector2(-1.0f, -1.0f),
                                 TEVector2(1020.0f, 640.0f)))
        {
            if (TimeGUI::BeginMenuBar())
            {
                if (TimeGUI::BeginMenu("File"))
                {
                    if (TimeGUI::MenuItem("Open Asset File..."))
                    {
                        TEString filter = AssetEditorRegistry::BuildImportFileDialogFilter();
                        TEString selected = PlatformUtils::OpenFile(filter.c_str());
                        if (!selected.IsEmpty())
                        {
                            AssetEditorRegistry::OpenAsset(selected);
                        }
                    }
                    if (TimeGUI::MenuItem("Exit", "Alt+F4"))
                    {
                        Application::Get().Close();
                    }
                    TimeGUI::EndMenu();
                }

                if (TimeGUI::BeginMenu("Quick Launch"))
                {
                    const auto &editors = AssetEditorRegistry::GetRegisteredDescriptors();
                    for (size_t i = 0; i < editors.Num(); ++i)
                    {
                        const auto &ed = editors[i];
                        if (!ed.AssetType.IsEmpty() && TimeGUI::MenuItem(ed.AssetType.c_str()))
                        {
                            TEString dummyPath = "Preview_" + ed.AssetType + ed.Extension;
                            AssetEditorRegistry::OpenAsset(dummyPath, ed.AssetType);
                        }
                    }
                    TimeGUI::EndMenu();
                }
                TimeGUI::EndMenuBar();
            }

            TimeGUI::TextColored(TEColor(0.22f, 0.75f, 0.98f, 1.0f), "TimeEngine Visual Asset Editor Test Studio");
            TimeGUI::TextMuted(
                "Select any registered asset editor below to test and inspect visually in isolation:");
            TimeGUI::Separator();

            // Search bar & Category filter pills
            TimeGUI::BeginRow(6.0f);
            TimeGUI::InputText("##EditorSearch", m_SearchQuery, "Search by name, extension, or description...");
            if (!m_SearchQuery.IsEmpty())
            {
                if (TimeGUI::Button("Clear##ClearSearch", TEVector2(60.0f, 0.0f)))
                    m_SearchQuery.Clear();
            }
            TimeGUI::EndRow();

            const TEString categories[] = {"All",           "Animation & Rigging", "2D & Rendering",   "Audio",
                                           "Gameplay & AI", "UI & Typography",     "Data & Scripting", "Other"};
            constexpr int categoryCount = 8;

            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
            TimeGUI::BeginRow(6.0f);
            for (int c = 0; c < categoryCount; ++c)
            {
                bool isActive = (m_SelectedCategory == categories[c]);
                (void)isActive;
                if (TimeGUI::Button((categories[c] + "##Cat_" + TEString::FromInt(c)).c_str()))
                    m_SelectedCategory = categories[c];
            }
            TimeGUI::EndRow();

            TimeGUI::Separator();
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            const auto &editors = AssetEditorRegistry::GetRegisteredDescriptors();
            if (editors.IsEmpty())
            {
                TimeGUI::Text("No asset editors registered.");
            }
            else
            {
                TEString queryLower = m_SearchQuery.ToLower();
                int totalShown = 0;

                for (int c = 1; c < categoryCount; ++c)
                {
                    const TEString &catName = categories[c];
                    if (m_SelectedCategory != "All" && m_SelectedCategory != catName)
                        continue;

                    TEArray<size_t> matchingIndices;
                    for (size_t i = 0; i < editors.GetSize(); ++i)
                    {
                        const auto &ed = editors[i];
                        if (ed.AssetType.IsEmpty())
                            continue;

                        const TEString &typeName = ed.AssetType;
                        const TEString &ext = ed.Extension;
                        const TEString &desc = ed.Description;
                        TEString edCat = ClassifyEditorCategory(typeName, ext);
                        if (edCat != catName)
                            continue;

                        if (!queryLower.IsEmpty())
                        {
                            bool match = typeName.ToLower().Contains(queryLower) ||
                                         ext.ToLower().Contains(queryLower) || desc.ToLower().Contains(queryLower) ||
                                         edCat.ToLower().Contains(queryLower);
                            if (!match)
                                continue;
                        }
                        matchingIndices.Add(i);
                    }

                    if (matchingIndices.IsEmpty())
                        continue;

                    totalShown += TECast<int>(matchingIndices.GetSize());
                    EditorUtils::DrawSectionHeader(catName + " (" +
                                                   TEString::FromInt(TECast<int>(matchingIndices.GetSize())) + ")");
                    TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

                    int cols = 3;
                    TEString tableId = "EditorGrid_" + catName;
                    if (TimeGUI::BeginTable(tableId, cols))
                    {
                        for (size_t m = 0; m < matchingIndices.GetSize(); ++m)
                        {
                            size_t i = matchingIndices[m];
                            const auto &ed = editors[i];
                            TimeGUI::TableNextColumn();
                            TimeGUI::PushID((int)i);

                            const TEString &typeName = ed.AssetType;
                            const TEString &ext = ed.Extension;
                            const TEString &desc = ed.Description;

                            TEString cardId = "CatalogCard_" + TEString::FromInt((int)i);
                            if (EditorUtils::BeginCard(cardId.c_str(), nullptr))
                            {
                                TimeGUI::BeginRow(8.0f);
                                TimeGUI::Spacer(TEVector2(24.0f, 24.0f));
                                TEVector4 iconRect = TimeGUI::GetItemRect();
                                TEVector2 iconPos(iconRect.x, iconRect.y);
                                if (!AssetEditorRegistry::DrawAssetIcon(
                                        typeName, iconPos, TEVector2(iconPos.x + 24.0f, iconPos.y + 24.0f)) &&
                                    ed.DrawIconFn)
                                {
                                    UIDrawList dl = TimeGUI::GetDrawList();
                                    ed.DrawIconFn(dl, iconPos, TEVector2(iconPos.x + 24.0f, iconPos.y + 24.0f));
                                }

                                TimeGUI::TextColored(TEColor(0.92f, 0.94f, 0.98f, 1.0f), typeName);
                                TimeGUI::EndRow();

                                if (!ext.IsEmpty())
                                {
                                    TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                                    EditorUtils::DrawBadge(ext, 0.22f, 0.75f, 0.98f, 0.22f);
                                }

                                TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                                if (!desc.IsEmpty())
                                {
                                    TimeGUI::TextWrapped(desc);
                                }
                                else
                                {
                                    TimeGUI::TextMuted("Asset editor module");
                                }

                                TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                                TEString btnLabel = "Launch " + typeName + "###BtnLaunch";
                                if (EditorUtils::PrimaryButton(btnLabel.c_str(), TEVector2(-1.0f, 28.0f)))
                                {
                                    TEString previewPath = "Sample_" + typeName + ext;
                                    AssetEditorRegistry::OpenAsset(previewPath, typeName);
                                }
                            }
                            EditorUtils::EndCard();

                            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                            TimeGUI::PopID();
                        }
                        TimeGUI::EndTable();
                    }
                    TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                }

                if (totalShown == 0)
                {
                    TimeGUI::TextMuted(TEString::Format("No asset editors match \"%s\".", m_SearchQuery.c_str()));
                }
            }
            TimeGUI::EndWindow();
        }
        m_ShowCatalog = openCatalog;
    }

    TEString m_InitialAsset;
    TEString m_InitialEditor;
    TEString m_SearchQuery;
    TEString m_SelectedCategory = "All";
    bool m_ShowCatalog = true;

    UICaptureConfig m_CaptureConfig;
    CLIParsedArgs m_ParsedArgs;
};

class AssetEditorHostApp : public Application
{
public:
    AssetEditorHostApp(const TEString &assetPath, const TEString &editorType,
                       const UICaptureConfig &captureCfg = UICaptureConfig(),
                       const CLIParsedArgs &parsedArgs = CLIParsedArgs())
    {
        if (captureCfg.HasCaptureRequest())
            SetHeadless(true);
        PushScreen(AssetEditorHostLayer::BuildScreen(
            CreateRef<AssetEditorHostLayer>(assetPath, editorType, captureCfg, parsedArgs)));
    }

    virtual ~AssetEditorHostApp() override = default;
};

static void RegisterAssetEditorHostFlags()
{
    const uint32 mask = TECast<uint32>(ECLITargetApp::AssetHost);
    CLIRegistry &cli = CLIRegistry::Get();
    cli.RegisterCommonFlags();
    cli.RegisterFlag({"asset", "", "Open a specific .teasset file", "", ECLIFlagType::String, mask});
    cli.RegisterFlag({"editor", "", "Launch a specific asset editor (e.g. Sprite, DataAsset, TScript)", "",
                      ECLIFlagType::String, mask});
    cli.RegisterFlag({"capture-ui", "", "Capture UI screenshot to <path> (when using --capture-target)", "",
                      ECLIFlagType::String, mask});
    UICaptureSystem::RegisterCLIFlags();
}

TEScope<Application> CreateApplication(int argc, char **argv)
{
    TEString engineRoot = PlatformUtils::GetEngineRootDirectory();
    if (!engineRoot.IsEmpty() && TEFileSystem::Exists(engineRoot))
    {
        TEFileSystem::SetCurrentWorkingDirectory(engineRoot);
    }

    RegisterAssetEditorHostFlags();
    const CLIParsedArgs parsed =
        CLIRegistry::Get().Parse(argc, argv, false);

    if (parsed.GetBool("help", false))
    {
        printf("%s", CLIRegistry::Get().FormatHelp("AssetEditorHost.exe", TECast<uint32>(ECLITargetApp::AssetHost)).c_str());
        exit(0);
    }

    TEString assetPath = parsed.GetString("asset");
    if (assetPath.IsEmpty())
    {
        for (size_t i = 0; i < parsed.Positionals.Num(); ++i)
        {
            const TEString &pos = parsed.Positionals[i];
            if (pos.Contains(".te") || pos.Contains("."))
            {
                assetPath = pos;
                break;
            }
        }
    }

    const TEString editorType = parsed.GetString("editor");
    const TEString apiOverride = parsed.GetString("api");
    const UICaptureConfig captureCfg = UICaptureSystem::ParseConfig(parsed);

    if (!apiOverride.IsEmpty())
    {
        TEString lower = apiOverride.ToLower();
        if (lower == "opengl" || lower == "gl")
            RendererContext::SetAPI(GraphicsAPI::OpenGL);
        else if (lower == "vulkan" || lower == "vk")
            RendererContext::SetAPI(GraphicsAPI::Vulkan);
        else if (lower == "dx11" || lower == "d3d11" || lower == "directx11")
            RendererContext::SetAPI(GraphicsAPI::DirectX11);
    }

    return CreateScope<AssetEditorHostApp>(assetPath, editorType, captureCfg, parsed);
}

#include "PreRequisites.h"
#include "EngineTypes/SmartPointers.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Application.hpp"
#include "EntryPoint.h"
#include "Layers/Layer.hpp"
#include "TimeGUI.hpp"
#include "AssetEditorRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Plugin/PluginManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "Audio/AudioEngine.hpp"
#include "AssetManager.hpp"
#include "Log.h"
#include "RenderCommand.hpp"
#include "RendererContext.hpp"
#include "UIEngine.hpp"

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

    if (t.Contains("audio") || t.Contains("sound") || t.Contains("tts") || e.Contains("audio") ||
        e.Contains("sound") || e.Contains("tts"))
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

class AssetEditorHostLayer : public Layer
{
public:
    AssetEditorHostLayer(const TEString &initialAssetPath, const TEString &initialEditorType,
                         bool captureAll = false, const TEString &captureDir = "Artifacts/EditorScreenshots")
        : Layer("AssetEditorHostLayer"), m_InitialAsset(initialAssetPath), m_InitialEditor(initialEditorType),
          m_ShowCatalog(initialAssetPath.IsEmpty() && initialEditorType.IsEmpty() && !captureAll),
          m_CaptureAll(captureAll), m_CaptureDir(captureDir)
    {
    }

    virtual void OnAttach() override
    {
        EditorUtils::SetEditorThemeColors();
        if (!AudioEngine::IsInitialized())
        {
            AudioEngine::Initialize();
        }
        PluginManager::Initialize();
        PluginManager::LoadAllDiscoveredPlugins();
        UIIconAtlas::Get().Initialize();
        AssetEditorRegistry::Init();

        if (m_CaptureAll)
        {
            TEFileSystem::CreateDirectories(m_CaptureDir);
            m_CaptureEditors = AssetEditorRegistry::GetRegisteredEditors();
            m_CaptureIndex = 0;
            m_CaptureWaitFrames = 0;
            m_CaptureCurrentPath.Clear();
            TE_CORE_INFO("[AssetEditorHost] --capture-all: capturing {0} registered asset editors to {1}",
                         static_cast<int32>(m_CaptureEditors.GetSize()), m_CaptureDir.c_str());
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
            auto editor = AssetEditorRegistry::GetEditor(m_InitialEditor);
            if (editor)
            {
                TEString dummyPath = "New_" + m_InitialEditor + editor->GetAssetExtension();
                AssetEditorRegistry::OpenAsset(dummyPath, editor->GetAssetType());
            }
        }
    }

    virtual void OnDetach() override
    {
        AssetEditorRegistry::Clear();
        UIIconAtlas::Get().Shutdown();
        PluginManager::Shutdown();
        TEReflectionRegistry::Get().Clear();
        if (AudioEngine::IsInitialized())
        {
            AudioEngine::Shutdown();
        }
    }

    virtual void OnUpdate(Timestep ts) override
    {
        (void)ts;
    }

    virtual void OnRender() override
    {
        AssetEditorRegistry::OnRender();
    }

    virtual void OnTimeGUIRender() override
    {
        // Create fullscreen host DockSpace and dock all opened asset editors into it
        TimeGUI::TimeGUIViewport viewport = TimeGUI::GetMainViewport();
        TimeGUI::SetNextWindowPos(viewport.Pos);
        TimeGUI::SetNextWindowSize(viewport.Size);
        TimeGUI::SetNextWindowViewport(viewport.ID);
        TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowRounding, 0.0f);
        TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowBorderSize, 0.0f);
        TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(0.0f, 0.0f));
        TimeGUIWindowFlags hostFlags = TimeGUIWindowFlags_NoTitleBar | TimeGUIWindowFlags_NoCollapse |
                                       TimeGUIWindowFlags_NoResize | TimeGUIWindowFlags_NoMove |
                                       TimeGUIWindowFlags_NoBringToFrontOnFocus | TimeGUIWindowFlags_NoNavFocus;
        TimeGUI::Begin("AssetEditorHostDockRoot", nullptr, hostFlags);
        TimeGUI::PopStyleVar(3);

        uint32 dockspaceID = TimeGUI::GetID("AssetEditorHostLayer_Dockspace");
        TimeGUI::DockSpace(dockspaceID, TEVector2(0.0f, 0.0f), 0);
        AssetEditorRegistry::SetDefaultDockID(dockspaceID);
        TimeGUI::End();

        // Render the active asset editor tabs
        AssetEditorRegistry::OnTimeGUIRender();

        // Render the Visual Asset Editor Studio Selector window when visible
        if (m_ShowCatalog)
            UI_DrawEditorCatalog();

        // Automated --capture-all state machine
        if (m_CaptureAll)
            UpdateCaptureAll();
    }

private:
    void UpdateCaptureAll()
    {
        if (m_CaptureIndex >= m_CaptureEditors.GetSize())
        {
            if (!m_CaptureCurrentPath.IsEmpty())
            {
                AssetEditorRegistry::CloseAsset(m_CaptureCurrentPath);
                m_CaptureCurrentPath.Clear();
            }
            TE_CORE_INFO("[AssetEditorHost] --capture-all complete! Saved {0} screenshots to {1}",
                         static_cast<int32>(m_CaptureEditors.GetSize()), m_CaptureDir.c_str());
            m_CaptureAll = false;
            Application::Get().Close();
            return;
        }

        auto &ed = m_CaptureEditors[m_CaptureIndex];
        if (!ed)
        {
            ++m_CaptureIndex;
            return;
        }

        if (m_CaptureWaitFrames == 0)
        {
            if (!m_CaptureCurrentPath.IsEmpty())
            {
                AssetEditorRegistry::CloseAsset(m_CaptureCurrentPath);
            }
            m_CaptureCurrentPath = "Capture_" + ed->GetAssetType() + ed->GetAssetExtension();
            AssetEditorRegistry::OpenAsset(m_CaptureCurrentPath, ed->GetAssetType());
            ++m_CaptureWaitFrames;
            return;
        }

        if (m_CaptureWaitFrames < 4)
        {
            ++m_CaptureWaitFrames;
            return;
        }

        // Request a Render-Thread screenshot at the end of this frame, then advance on the next frame
        if (m_CaptureWaitFrames == 4)
        {
            TEString outFile = m_CaptureDir / (ed->GetAssetType() + ".png");
            Application::Get().RequestScreenshot(outFile);
            TE_CORE_INFO("[AssetEditorHost] Queued capture [{0}/{1}]: {2}",
                         static_cast<int32>(m_CaptureIndex + 1),
                         static_cast<int32>(m_CaptureEditors.GetSize()), outFile.c_str());
            ++m_CaptureWaitFrames;
            return;
        }

        ++m_CaptureIndex;
        m_CaptureWaitFrames = 0;
    }
    void UI_DrawEditorCatalog()
    {
        TimeGUI::SetNextWindowSize(TEVector2(1020.0f, 640.0f), TimeGUICond_FirstUseEver);
        bool openCatalog = m_ShowCatalog;
        if (TimeGUI::Begin("Asset Editor Test Studio", &openCatalog, TimeGUIWindowFlags_MenuBar | TimeGUIWindowFlags_NoCollapse))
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
                    auto editors = AssetEditorRegistry::GetRegisteredEditors();
                    for (const auto &ed : editors)
                    {
                        if (ed && TimeGUI::MenuItem(ed->GetAssetType().c_str()))
                        {
                            TEString dummyPath = "Preview_" + ed->GetAssetType() + ed->GetAssetExtension();
                            AssetEditorRegistry::OpenAsset(dummyPath, ed->GetAssetType());
                        }
                    }
                    TimeGUI::EndMenu();
                }
                TimeGUI::EndMenuBar();
            }

            TimeGUI::TextColored(TEVector4(0.22f, 0.75f, 0.98f, 1.0f), "TimeEngine Visual Asset Editor Test Studio");
            TimeGUI::TextDisabled("Select any registered asset editor below to test and inspect visually in isolation:");
            TimeGUI::Separator();

            // Search bar & Category filter pills
            TimeGUI::SetNextItemWidth(320.0f);
            TimeGUI::InputTextWithHint("##EditorSearch", "Search by name, extension, or description...", m_SearchQuery);
            if (!m_SearchQuery.IsEmpty())
            {
                TimeGUI::SameLine();
                if (TimeGUI::Button("Clear##ClearSearch", TEVector2(60.0f, 0.0f)))
                    m_SearchQuery.Clear();
            }

            const TEString categories[] = {"All", "Animation & Rigging", "2D & Rendering", "Audio",
                                           "Gameplay & AI", "UI & Typography", "Data & Scripting", "Other"};
            constexpr int categoryCount = 8;

            TimeGUI::Spacing();
            for (int c = 0; c < categoryCount; ++c)
            {
                if (c > 0)
                    TimeGUI::SameLine(0.0f, 6.0f);

                bool isActive = (m_SelectedCategory == categories[c]);
                if (isActive)
                    TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.14f, 0.45f, 0.65f, 1.0f));

                if (TimeGUI::Button((categories[c] + "##Cat_" + TEString::FromInt(c)).c_str()))
                    m_SelectedCategory = categories[c];

                if (isActive)
                    TimeGUI::PopStyleColor();
            }

            TimeGUI::Separator();
            TimeGUI::Spacing();

            auto editors = AssetEditorRegistry::GetRegisteredEditors();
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
                        auto &ed = editors[i];
                        if (!ed)
                            continue;

                        TEString typeName = ed->GetAssetType();
                        TEString ext = ed->GetAssetExtension();
                        TEString desc = ed->GetAssetDescription();
                        TEString edCat = ClassifyEditorCategory(typeName, ext);
                        if (edCat != catName)
                            continue;

                        if (!queryLower.IsEmpty())
                        {
                            bool match = typeName.ToLower().Contains(queryLower) ||
                                         ext.ToLower().Contains(queryLower) ||
                                         desc.ToLower().Contains(queryLower) ||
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
                    TimeGUI::Spacing();

                    int cols = 3;
                    TEString tableId = "EditorGrid_" + catName;
                    if (TimeGUI::BeginTable(tableId.c_str(), cols, TimeGUITableFlags_SizingStretchSame))
                    {
                        for (size_t m = 0; m < matchingIndices.GetSize(); ++m)
                        {
                            size_t i = matchingIndices[m];
                            auto &ed = editors[i];
                            TimeGUI::TableNextColumn();
                            TimeGUI::PushID((int)i);

                            TEString typeName = ed->GetAssetType();
                            TEString ext = ed->GetAssetExtension();
                            TEString desc = ed->GetAssetDescription();

                            TEString cardId = "CatalogCard_" + TEString::FromInt((int)i);
                            if (EditorUtils::BeginCard(cardId.c_str(), nullptr))
                            {
                                TEVector2 iconPos = TimeGUI::GetCursorScreenPos();
                                TimeGUI::Dummy(TEVector2(24.0f, 24.0f));
                                if (!AssetEditorRegistry::DrawAssetIcon(typeName, iconPos,
                                                                        TEVector2(iconPos.x + 24.0f, iconPos.y + 24.0f)))
                                    ed->DrawIcon(iconPos, TEVector2(iconPos.x + 24.0f, iconPos.y + 24.0f));

                                TimeGUI::SameLine(0.0f, 8.0f);
                                TimeGUI::TextColored(TEVector4(0.92f, 0.94f, 0.98f, 1.0f), "%s", typeName.c_str());

                                if (!ext.IsEmpty())
                                {
                                    TimeGUI::Spacing();
                                    EditorUtils::DrawBadge(ext, 0.22f, 0.75f, 0.98f, 0.22f);
                                }

                                TimeGUI::Spacing();
                                if (!desc.IsEmpty())
                                {
                                    TimeGUI::TextWrapped("%s", desc.c_str());
                                }
                                else
                                {
                                    TimeGUI::TextDisabled("Asset editor module");
                                }

                                TimeGUI::Spacing();
                                TEString btnLabel = "Launch " + typeName + "###BtnLaunch";
                                if (EditorUtils::PrimaryButton(btnLabel.c_str(), TEVector2(-1.0f, 28.0f)))
                                {
                                    TEString previewPath = "Sample_" + typeName + ext;
                                    AssetEditorRegistry::OpenAsset(previewPath, typeName);
                                }
                            }
                            EditorUtils::EndCard();

                            TimeGUI::Spacing();
                            TimeGUI::PopID();
                        }
                        TimeGUI::EndTable();
                    }
                    TimeGUI::Spacing();
                }

                if (totalShown == 0)
                {
                    TimeGUI::TextDisabled("No asset editors match \"%s\".", m_SearchQuery.c_str());
                }
            }
        }
        TimeGUI::End();
        m_ShowCatalog = openCatalog;
    }

    TEString m_InitialAsset;
    TEString m_InitialEditor;
    TEString m_SearchQuery;
    TEString m_SelectedCategory = "All";
    bool m_ShowCatalog = true;

    bool m_CaptureAll = false;
    bool m_CaptureReadyToRead = false;
    TEString m_CaptureDir = "Artifacts/EditorScreenshots";
    TEArray<TERef<AssetEditor>> m_CaptureEditors;
    size_t m_CaptureIndex = 0;
    int32 m_CaptureWaitFrames = 0;
    TEString m_CaptureCurrentPath;
};

class AssetEditorHostApp : public Application
{
public:
    AssetEditorHostApp(const TEString &assetPath, const TEString &editorType, bool captureAll = false,
                       const TEString &captureDir = "Artifacts/EditorScreenshots")
    {
        if (captureAll)
            SetHeadless(true);
        PushLayer(CreateRef<AssetEditorHostLayer>(assetPath, editorType, captureAll, captureDir));
    }

    virtual ~AssetEditorHostApp() override = default;
};

TEScope<Application> CreateApplication(int argc, char **argv)
{
    TEString engineRoot = PlatformUtils::GetEngineRootDirectory();
    if (!engineRoot.IsEmpty() && TEFileSystem::Exists(engineRoot))
    {
        TEFileSystem::SetCurrentWorkingDirectory(engineRoot);
    }

    TEString assetPath = "";
    TEString editorType = "";
    TEString apiOverride = "";
    TEString uiOverride = "";
    bool captureAll = false;
    TEString captureDir = "Artifacts/EditorScreenshots";

    for (int i = 1; i < argc; ++i)
    {
        TEString arg = argv[i];
        if (arg == "--help" || arg == "-h")
        {
            printf("TimeEngine AssetEditorHost\n");
            printf("Usage:\n");
            printf("  AssetEditorHost.exe [asset_path.teasset] [options]\n");
            printf("Options:\n");
            printf("  --asset <path> | --asset=<path>      Open a specific .teasset file\n");
            printf("  --editor <type> | --editor=<type>    Launch a specific asset editor (e.g. Sprite, DataAsset, TScript)\n");
            printf("  --capture-all                        Open and screenshot every registered asset editor, then exit\n");
            printf("  --capture-dir <dir>                  Output directory for --capture-all (default: Artifacts/EditorScreenshots)\n");
            printf("  --api <opengl|vulkan|dx11>           Override graphics RHI backend\n");
            printf("  --ui <imgui|forgeui>                 Override UI backend\n");
            printf("  --help, -h                           Show this help message\n");
            exit(0);
        }
        else if (arg == "--capture-all")
        {
            captureAll = true;
        }
        else if (arg.StartsWith("--capture-dir="))
        {
            captureDir = arg.Mid(14);
        }
        else if (arg == "--capture-dir" && i + 1 < argc)
        {
            captureDir = argv[++i];
        }
        else if (arg.StartsWith("--asset="))
        {
            assetPath = arg.Mid(8);
        }
        else if (arg == "--asset" && i + 1 < argc)
        {
            assetPath = argv[++i];
        }
        else if (arg.StartsWith("--editor="))
        {
            editorType = arg.Mid(9);
        }
        else if (arg == "--editor" && i + 1 < argc)
        {
            editorType = argv[++i];
        }
        else if (arg == "--api" && i + 1 < argc)
        {
            apiOverride = argv[++i];
        }
        else if (arg == "--ui" && i + 1 < argc)
        {
            uiOverride = argv[++i];
        }
        else if (!arg.StartsWith("-"))
        {
            if (arg.Contains(".te") || arg.Contains("."))
            {
                assetPath = arg;
            }
        }
    }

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

    if (!uiOverride.IsEmpty())
    {
        TEString lower = uiOverride.ToLower();
        if (lower == "imgui" || lower == "dearimgui")
            UIEngine::Get().SetBackendType(UIBackendType::DearImGui);
        else if (lower == "forgeui" || lower == "forge")
            UIEngine::Get().SetBackendType(UIBackendType::ForgeUI);
    }

    return CreateScope<AssetEditorHostApp>(assetPath, editorType, captureAll, captureDir);
}

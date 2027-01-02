#include "PreRequisites.h"
#include "AmbientLightComponent.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "AssetTypeRegistry.hpp"
#include "Audio/AudioBusAsset.hpp"
#include "Audio/AudioEngine.hpp"
#include "Audio/AudioSettings.hpp"
#include "Audio/TEAudioClipAsset.hpp"
#include "AudioSource2DComponent.hpp"
#include "BoxComponent.hpp"
#include "CircleComponent.hpp"
#include "CollisionTypes.hpp"
#include "ECS/RenderWorld.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/ECS/UICaptureSystem.hpp"
#include "Editor/Panels/HistoryPanel.hpp"
#include "Editor/Panels/TerminalPanel.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "EntityManager.hpp"
#include "Input.hpp"
#include "IWindow.hpp"
#include "KeyCodes.hpp"
#include "Layers/EditorLayer.hpp"
#include "Layers/ProjectHubLayer.hpp"
#include "LightComponent.hpp"
#include "Line2DComponent.hpp"
#include "MarkdownAsset.hpp"
#include "MultiplayerPIELauncher.hpp"
#include "Project/Project.hpp"
#include "Project/ProjectSerializer.hpp"
#include "Reflection/TEReflection.hpp"
#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"
#endif
#include "RHIDeferredDestroyQueue.hpp"
#include "Settings/GeneralEngineSettings.hpp"
#include "SpriteComponent.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "TransformComponent.hpp"
#include "TriangleComponent.hpp"
#include "TScriptAutoComplete.hpp"
#include "TScriptInterpreter.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "TScriptSyntaxHighlighter.hpp"
#include "TimeHUD.hpp"
#include "TimeUITypes.hpp"
#include "Video/Include/VideoRecorder.hpp"
#include "Widgets/UICodeEdit.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

TE_TEST_CASE(NativeForgeUISuite, VSyncMode_StringRoundTrip)
{
    TE_CHECK_EQ(TEString(VSyncModeToString(EVSyncMode::Off)), TEString("Off"));
    TE_CHECK_EQ(TEString(VSyncModeToString(EVSyncMode::On)), TEString("On"));
    TE_CHECK_EQ(TEString(VSyncModeToString(EVSyncMode::Half)), TEString("Half"));

    TE_CHECK(VSyncModeFromString("Off") == EVSyncMode::Off);
    TE_CHECK(VSyncModeFromString("off") == EVSyncMode::Off);
    TE_CHECK(VSyncModeFromString("0") == EVSyncMode::Off);
    TE_CHECK(VSyncModeFromString("On") == EVSyncMode::On);
    TE_CHECK(VSyncModeFromString("on") == EVSyncMode::On);
    TE_CHECK(VSyncModeFromString("1") == EVSyncMode::On);
    TE_CHECK(VSyncModeFromString("Half") == EVSyncMode::Half);
    TE_CHECK(VSyncModeFromString("half") == EVSyncMode::Half);
    TE_CHECK(VSyncModeFromString("2") == EVSyncMode::Half);
    TE_CHECK(VSyncModeFromString("true") == EVSyncMode::On);
    TE_CHECK(VSyncModeFromString("false") == EVSyncMode::Off);
}

TE_TEST_CASE(NativeForgeUISuite, GeneralEngineSettings_VSyncAndFrameCapINIRoundTrip)
{
    GeneralEngineSettings &settings = GeneralEngineSettings::Get();
    const EVSyncMode origVSync = settings.GetVSyncMode();
    const float origMin = settings.GetMinFrameRate();
    const float origMax = settings.GetMaxFrameRate();

    const TEString tmpPath = "Artifacts/Intermediate/Test_VSyncSettings.ini";
    settings.SetVSyncMode(EVSyncMode::Half);
    settings.SetMinFrameRate(20.0f);
    settings.SetMaxFrameRate(144.0f);
    settings.SaveToFile(tmpPath);

    settings.SetVSyncMode(EVSyncMode::Off);
    settings.SetMinFrameRate(10.0f);
    settings.SetMaxFrameRate(60.0f);

    settings.LoadFromFile(tmpPath);
    TE_CHECK(settings.GetVSyncMode() == EVSyncMode::Half);
    TE_CHECK(settings.GetMinFrameRate() > 19.5f && settings.GetMinFrameRate() < 20.5f);
    TE_CHECK(settings.GetMaxFrameRate() > 143.5f && settings.GetMaxFrameRate() < 144.5f);

    TEFileSystem::Remove(tmpPath);
    settings.SetVSyncMode(origVSync);
    settings.SetMinFrameRate(origMin);
    settings.SetMaxFrameRate(origMax);
}

TE_TEST_CASE(NativeForgeUISuite, EditorWorld_DecentralizedSettingsAndDragDrop)
{
    const TEArray<SettingsPageComponent> &pages = EditorWorld::GetSettingsPages();
    TE_CHECK(pages.Num() >= 10);

    bool hasEditorScope = false;
    bool hasProjectScope = false;
    for (size_t i = 0; i < pages.Num(); ++i)
    {
        if (pages[i].Scope == ESettingsScope::Editor)
            hasEditorScope = true;
        if (pages[i].Scope == ESettingsScope::Project)
            hasProjectScope = true;
    }
    TE_CHECK(hasEditorScope);
    TE_CHECK(hasProjectScope);

    // Dynamic icon atlas lookup should not crash and should return empty or valid key
    TEString unknownKey = UIIconAtlas::Get().FindKeyByAssetType("NonExistentAssetTypeXYZ");
    TE_CHECK(unknownKey.IsEmpty());
}

TE_TEST_CASE(NativeForgeUISuite, TimeHUD_ThemeAndLayoutPrimitives)
{
    const UITheme dark = UITheme::ObsidianIndigo();
    TE_CHECK(dark.Accent.a > 0.5f);
    TE_CHECK(dark.Warning.a > 0.5f);
    TE_CHECK(dark.TextPrimary.r > 0.5f);

    // Verify TimeHUDScene persistent D-GUI primitive lifecycle is safe headless
    TimeHUDScene hudScene(64);
    const TimeHUDPrimitiveSlot slot = hudScene.AllocSlot();
    TE_CHECK(hudScene.WriteRect(slot, TEVector2(10.0f, 10.0f), TEVector2(120.0f, 24.0f), dark.Accent));
    TE_CHECK_EQ(hudScene.LiveCount(), static_cast<uint32_t>(1));
    TE_CHECK(hudScene.IsDirty());
    hudScene.FreeSlot(slot);
    TE_CHECK_EQ(hudScene.LiveCount(), static_cast<uint32_t>(0));
}

TE_TEST_CASE(NativeForgeUISuite, Tier0_AutoSynthesizesFromReflectionAndSupportsOverride)
{
    const TEString typeName = "Wave7ATestAutoAsset";
    TEStruct st(typeName, "", sizeof(int32_t));
    TEReflectionRegistry::Get().RegisterStruct(st);

    AssetTypeDescriptor atDesc;
    atDesc.TypeName = typeName;
    atDesc.OwnerModule = "UnitTest";
    AssetTypeRegistry::Get().RegisterType(atDesc);

    EditorWorld::EnsureTier0AssetEditors();
    AssetEditorDescriptorComponent *autoDesc = EditorWorld::FindAssetEditor(typeName);
    TE_CHECK(autoDesc != nullptr);
    if (autoDesc)
    {
        TE_CHECK(autoDesc->AutoSynthesized);
        TE_CHECK_EQ(autoDesc->Traits, static_cast<uint32_t>(EAssetEditorTrait_ReflectedProperties));
        TE_CHECK_EQ(autoDesc->ReflectedTypeName, typeName);
        TE_CHECK(static_cast<bool>(autoDesc->DrawEditorFn));
        TE_CHECK(static_cast<bool>(autoDesc->SaveFn));
    }

    DataAssetTraitConfig overrideCfg;
    overrideCfg.AssetType = typeName;
    overrideCfg.Category = "UnitTest";
    overrideCfg.Description = "Explicit override";
    EditorWorld::RegisterAssetEditor(DataAssetTrait::BuildDescriptor(overrideCfg));

    AssetEditorDescriptorComponent *liveDesc = EditorWorld::FindAssetEditor(typeName);
    TE_CHECK(liveDesc != nullptr);
    if (liveDesc)
    {
        TE_CHECK(!liveDesc->AutoSynthesized);
        TE_CHECK_EQ(liveDesc->Traits, static_cast<uint32_t>(EAssetEditorTrait_DataAssetProperties));
        TE_CHECK_EQ(liveDesc->Category, TEString("UnitTest"));
    }

    EditorWorld::UnregisterAssetEditor(typeName);
    AssetTypeRegistry::Get().UnregisterType(typeName);
    TEReflectionRegistry::Get().UnregisterStruct(typeName);
}

TE_TEST_CASE(NativeForgeUISuite, Tier1_TraitsBuildDescriptorsAndCloseTab)
{
    DataAssetTraitConfig dataCfg;
    dataCfg.AssetType = "Wave7ADataTrait";
    const AssetEditorDescriptorComponent dataDesc = DataAssetTrait::BuildDescriptor(dataCfg);
    TE_CHECK_EQ(dataDesc.Traits, static_cast<uint32_t>(EAssetEditorTrait_DataAssetProperties));
    TE_CHECK(static_cast<bool>(dataDesc.DrawEditorFn));
    TE_CHECK(static_cast<bool>(dataDesc.SaveFn));

    DualViewTraitConfig dvCfg;
    dvCfg.AssetType = "Wave7ADualTrait";
    dvCfg.HasPreview = true;
    dvCfg.UsesECSTree = true;
    const AssetEditorDescriptorComponent dvDesc = DualViewTrait::BuildDescriptor(dvCfg);
    TE_CHECK(dvDesc.SupportsGraphView);
    TE_CHECK((dvDesc.Traits & EAssetEditorTrait_TScriptDualView) != 0u);
    TE_CHECK((dvDesc.Traits & EAssetEditorTrait_ViewportPreview2D) != 0u);
    TE_CHECK((dvDesc.Traits & EAssetEditorTrait_ECSTree) != 0u);
    TE_CHECK(static_cast<bool>(dvDesc.SetGraphViewModeFn));
    TE_CHECK(static_cast<bool>(dvDesc.OnCloseTabFn));

    const TEString curveKey = "Artifacts/Intermediate/Wave7ACurveTest.teasset";
    CurveEditorTabState &st = CurveCanvasTrait::GetTabState(curveKey);
    st.SelectedKey = 3;
    CurveCanvasTrait::CloseTab(curveKey);
    CurveEditorTabState &stReset = CurveCanvasTrait::GetTabState(curveKey);
    TE_CHECK_EQ(stReset.SelectedKey, 0);
    CurveCanvasTrait::CloseTab(curveKey);
}

TE_TEST_CASE(NativeForgeUISuite, UnifiedRegistry_OpenCloseUsesEditorWorldTabs)
{
    const TEString fakePath = "Artifacts/Intermediate/Wave7AUnifiedTab.teasset";
    AssetEditorRegistry::OpenAsset(fakePath, "DataAsset");
    TE_CHECK(AssetEditorRegistry::HasOpenTab(fakePath));
    TE_CHECK(!EditorWorld::GetOpenAssetTabs().IsEmpty());

    AssetEditorRegistry::MarkAssetDirty(fakePath, true);
    TE_CHECK(AssetEditorRegistry::IsAssetDirty(fakePath));

    bool foundTabDirty = false;
    const auto &tabs = EditorWorld::GetOpenAssetTabs();
    for (size_t i = 0; i < tabs.Num(); ++i)
    {
        if (tabs[i].AssetPath == fakePath)
            foundTabDirty = tabs[i].Dirty;
    }
    TE_CHECK(foundTabDirty);

    AssetEditorRegistry::MarkAssetDirty(fakePath, false);
    AssetEditorRegistry::CloseAsset(fakePath);
    // C7.4: CloseAsset is deferred to frame start so GPU preview resources are never destroyed mid-draw.
    TE_CHECK(AssetEditorRegistry::HasOpenTab(fakePath));
    AssetEditorSystem::FlushPendingCloses();
    TE_CHECK(!AssetEditorRegistry::HasOpenTab(fakePath));
    TE_CHECK(!AssetEditorRegistry::IsAssetDirty(fakePath));
}

TE_TEST_CASE(NativeForgeUISuite, TypePickerFilter_WhitelistContainerAndPluginExtensions)
{
    TEReflectionRegistry &reg = TEReflectionRegistry::Get();
    reg.RegisterPrimitives();

    TETypePickerFilter filter;
    filter.KindFlags = TETypeFilter_Primitive | TETypeFilter_Asset;
    filter.ContainerMask = TEContainerMask_Single;
    filter.AddAllowedType("Float");
    filter.AddAllowedType("Int");
    filter.AddAllowedType("float"); // duplicate (case-insensitive) ignored
    TE_CHECK_EQ(filter.AllowedTypes.Num(), 2u);
    TE_CHECK(filter.IsRestricted());
    TE_CHECK(filter.AllowsContainer(TEContainerKind::Single));
    TE_CHECK(!filter.AllowsContainer(TEContainerKind::Array));
    TE_CHECK(!filter.AllowsContainer(TEContainerKind::Map));

    const TETypeDescriptor *floatDesc = reg.FindDescriptor("Float");
    const TETypeDescriptor *stringDesc = reg.FindDescriptor("String");
    TE_CHECK(floatDesc != nullptr);
    TE_CHECK(stringDesc != nullptr);
    if (floatDesc && stringDesc)
    {
        TE_CHECK(filter.Matches(*floatDesc, reg));
        TE_CHECK(!filter.Matches(*stringDesc, reg));
    }

    filter.PredicateFn = [](const TETypeDescriptor &d) { return d.Name != "Int"; };
    const TETypeDescriptor *intDesc = reg.FindDescriptor("Int");
    TE_CHECK(intDesc != nullptr);
    if (intDesc && floatDesc)
    {
        TE_CHECK(!filter.Matches(*intDesc, reg));
        TE_CHECK(filter.Matches(*floatDesc, reg));
    }

    EditorWorld::ClearAssetParamTypeExtensions();
    EditorWorld::ExtendAssetParamTypes("TestParamCollection", "Vector3");
    EditorWorld::ExtendAssetParamTypes("TestParamCollection", "vector3");
    TEArray<TEString> extras = EditorWorld::GetExtendedAssetParamTypes("TestParamCollection");
    TE_CHECK_EQ(extras.Num(), 1u);
    TE_CHECK(extras[0] == "Vector3");
    EditorWorld::ClearAssetParamTypeExtensions();
    TE_CHECK(EditorWorld::GetExtendedAssetParamTypes("TestParamCollection").IsEmpty());
}

TE_TEST_CASE(NativeForgeUISuite, DualViewTrait_StripSectionsHandlesTemplatesAndDisk)
{
    // 1. Default template body (Material / MaterialModule style)
    {
        DualViewTabState st("##TestStripTemplate");
        TEString src = "// Material TScript\non_ready() {\n}\n---VARIABLES---\nVar: intensity|float|1.25\n";
        DualViewTrait::StripDualViewSections(src, st);

        TE_CHECK(src.Find("---VARIABLES---") == -1);
        TE_CHECK_EQ(st.Variables.Num(), 1u);
        if (!st.Variables.IsEmpty())
        {
            TE_CHECK_EQ(st.Variables[0].Name, TEString("intensity"));
            TE_CHECK_EQ(st.Variables[0].TypeName, TEString("float"));
        }

        const TEArray<CodeDiagnostic> diags = TScriptAutoComplete::ValidateTScript(src, true, true);
        TE_CHECK(diags.IsEmpty());
    }

    // 2. Disk-style: ---VARIABLES--- followed by ---GRAPH_LAYOUT---
    {
        DualViewTabState st("##TestStripVarsThenLayout");
        TEString src =
            "on_ready() {\n}\n---VARIABLES---\nVar: speed|float|4.5\n---GRAPH_LAYOUT---\nNode: Node1 120.0 64.0\n";
        DualViewTrait::StripDualViewSections(src, st);
        TE_CHECK(src.Find("---VARIABLES---") == -1);
        TE_CHECK(src.Find("---GRAPH_LAYOUT---") == -1);
        TE_CHECK_EQ(st.Variables.Num(), 1u);
        TE_CHECK(st.GraphLayout.NodePositions.Contains("Node1"));
    }

    // 3. Reversed order: ---GRAPH_LAYOUT--- followed by ---VARIABLES---
    {
        DualViewTabState st("##TestStripLayoutThenVars");
        TEString src =
            "on_ready() {\n}\n---GRAPH_LAYOUT---\nNode: Node2 32.0 48.0\n---VARIABLES---\nVar: gain|float|0.8\n";
        DualViewTrait::StripDualViewSections(src, st);
        TE_CHECK(src.Find("---VARIABLES---") == -1);
        TE_CHECK(src.Find("---GRAPH_LAYOUT---") == -1);
        TE_CHECK_EQ(st.Variables.Num(), 1u);
        TE_CHECK(st.GraphLayout.NodePositions.Contains("Node2"));
    }
}

TE_TEST_CASE(NativeForgeUISuite, DualViewTrait_LogFilteringCountsAndTelemetry)
{
    TEArray<CodeDiagnostic> diags;
    CodeDiagnostic err;
    err.Line = 3;
    err.Column = 5;
    err.IsWarning = false;
    err.Message = "Syntax error";
    diags.Add(err);

    CodeDiagnostic warn;
    warn.Line = 7;
    warn.Column = 1;
    warn.IsWarning = true;
    warn.Message = "Unused var";
    diags.Add(warn);

    uint32 errCount = 0;
    uint32 warnCount = 0;
    DualViewTrait::ComputeDiagnosticCounts(diags, errCount, warnCount);
    TE_CHECK_EQ(errCount, 1u);
    TE_CHECK_EQ(warnCount, 1u);

    TE_CHECK(DualViewTrait::MatchesLogFilter(EDualViewLogFilter::All, EDualViewLogSeverity::Error, true));
    TE_CHECK(DualViewTrait::MatchesLogFilter(EDualViewLogFilter::Errors, EDualViewLogSeverity::Error, true));
    TE_CHECK(!DualViewTrait::MatchesLogFilter(EDualViewLogFilter::Errors, EDualViewLogSeverity::Warning, true));
    TE_CHECK(DualViewTrait::MatchesLogFilter(EDualViewLogFilter::Warnings, EDualViewLogSeverity::Warning, true));
    TE_CHECK(!DualViewTrait::MatchesLogFilter(EDualViewLogFilter::Log, EDualViewLogSeverity::Error, true));
    TE_CHECK(DualViewTrait::MatchesLogFilter(EDualViewLogFilter::Log, EDualViewLogSeverity::Info, false));
    TE_CHECK(DualViewTrait::MatchesLogFilter(EDualViewLogFilter::Log, EDualViewLogSeverity::Warning, false));

    DualViewTabState st("##TestLogState");
    DualViewTrait::AppendOutputLog(st, "[Save] Saved TestAsset");
    DualViewTrait::AppendOutputLog(st, "Failed compile", EDualViewLogSeverity::Error, "Validate", 4, 2);
    TE_CHECK_EQ(st.OutputLogs.Num(), 2u);
    TE_CHECK_EQ(st.OutputLogs[0].Source, TEString("Save"));
    TE_CHECK_EQ(st.OutputLogs[0].Message, TEString("Saved TestAsset"));
    TE_CHECK_EQ(st.OutputLogs[0].Timestamp.Length(), 8u);
    TE_CHECK(st.OutputLogs[1].Severity == EDualViewLogSeverity::Error);
    TE_CHECK_EQ(st.OutputLogs[1].Line, 4);
    TE_CHECK_EQ(st.OutputLogs[1].Column, 2);

    st.CodeEditor.SetText("line1\nline2\nline3\nline4\n");
    st.CodeEditor.JumpToLine(3, 4);
    TE_CHECK_EQ(st.CodeEditor.GetCursor().Line, 2);
    TE_CHECK_EQ(st.CodeEditor.GetCursor().Col, 3);

    TE_CHECK(PlatformUtils::GetProcessMemoryBytes() > 0u);
    TE_CHECK_EQ(PlatformUtils::FormatLocalTimeHMS().Length(), 8u);
}

TE_TEST_CASE(NativeForgeUISuite, EditorModalSystem_PriorityOrderAndCoreRegistration)
{
    // Verify core Engine modals self-registered cleanly in EditorWorld
    TE_CHECK(EditorWorld::FindModal("save") != nullptr);
    TE_CHECK(EditorWorld::FindModal("vcs") != nullptr);
    TE_CHECK(EditorWorld::FindModal("package") != nullptr);
    TE_CHECK(EditorWorld::FindModal("asset_picker") != nullptr);
    TE_CHECK(EditorWorld::FindModal("import_asset") != nullptr);
    TE_CHECK(EditorWorld::FindModal("batch_import") != nullptr);
    TE_CHECK(EditorWorld::FindModal("file_browser") != nullptr);
    TE_CHECK(EditorWorld::FindModal("edit_tile") != nullptr);

    TEArray<int32> drawOrder;
    bool openHigh = true;
    bool openLow = true;

    EditorModalComponent highModal;
    highModal.ModalId = "__test_modal_high";
    highModal.Title = "High";
    highModal.Priority = 9950;
    highModal.IsOpenFn = [&]() { return openHigh; };
    highModal.DrawFn = [&]() { drawOrder.Add(2); };

    EditorModalComponent lowModal;
    lowModal.ModalId = "__test_modal_low";
    lowModal.Title = "Low";
    lowModal.Priority = 9910;
    lowModal.IsOpenFn = [&]() { return openLow; };
    lowModal.DrawFn = [&]() { drawOrder.Add(1); };

    EditorWorld::RegisterModal(highModal);
    EditorWorld::RegisterModal(lowModal);

    TE_CHECK(EditorWorld::IsAnyModalOpen());
    EditorModalSystem::RenderModals();
    TE_CHECK_EQ(drawOrder.Num(), 2u);
    if (drawOrder.Num() == 2u)
    {
        TE_CHECK_EQ(drawOrder[0], 1);
        TE_CHECK_EQ(drawOrder[1], 2);
    }

    EditorWorld::UnregisterModal("__test_modal_high");
    EditorWorld::UnregisterModal("__test_modal_low");
}

TE_TEST_CASE(NativeForgeUISuite, TimeGUI_ModalAndFloatingWindowInputIsolation)
{
    TE_CHECK(TimeGUI::Init(nullptr));
    TimeGUI::ClearSavedLayout();

    // Frame 1 & 2: Passthrough viewport under cursor (200, 200), no modal/floating overlay
    TimeGUI::SetAuditPointer(TEVector2(200.0f, 200.0f), false);
    bool vpAllowedNoModal = false;
    bool vpHoveredNoModal = false;
    for (int f = 0; f < 2; ++f)
    {
        TimeGUI::SetDeltaTime(1.0f / 60.0f);
        TimeGUI::BeginFrame(1280u, 720u);
        WindowConfig vpCfg;
        vpCfg.Pos = TEVector2(0.0f, 0.0f);
        vpCfg.Size = TEVector2(800.0f, 600.0f);
        vpCfg.NoTitleBar = true;
        vpCfg.PassthroughBackground = true;
        if (TimeGUI::BeginWindow("__TestViewport", vpCfg))
        {
            vpAllowedNoModal = TimeGUI::IsCurrentWindowInputAllowed();
            vpHoveredNoModal = TimeGUI::IsWindowHovered();
            TimeGUI::EndWindow();
        }
        TimeGUI::EndFrame(1280u, 720u);
    }
    TE_CHECK(vpAllowedNoModal);
    TE_CHECK(vpHoveredNoModal);
    TE_CHECK(!TimeGUI::WantCaptureMouse());
    TE_CHECK(!TimeGUI::WantCaptureKeyboard());
    TE_CHECK(!TimeGUI::IsAnyModalOrPopupOpen());

    // Frame 3 & 4: Floating window overlaps (100..500, 100..400); cursor at (200, 200) must hit floating, NOT viewport
    bool vpHoveredUnderFloat = true;
    bool floatHovered = false;
    bool floatOpen = true;
    for (int f = 0; f < 2; ++f)
    {
        TimeGUI::SetDeltaTime(1.0f / 60.0f);
        TimeGUI::BeginFrame(1280u, 720u);
        WindowConfig vpCfg;
        vpCfg.Pos = TEVector2(0.0f, 0.0f);
        vpCfg.Size = TEVector2(800.0f, 600.0f);
        vpCfg.NoTitleBar = true;
        vpCfg.PassthroughBackground = true;
        if (TimeGUI::BeginWindow("__TestViewport", vpCfg))
        {
            vpHoveredUnderFloat = TimeGUI::IsWindowHovered();
            TimeGUI::EndWindow();
        }
        WindowConfig fltCfg;
        fltCfg.Pos = TEVector2(100.0f, 100.0f);
        fltCfg.Size = TEVector2(400.0f, 300.0f);
        fltCfg.Open = &floatOpen;
        if (TimeGUI::BeginWindow("__TestFloating", fltCfg))
        {
            floatHovered = TimeGUI::IsWindowHovered();
            TimeGUI::EndWindow();
        }
        TimeGUI::EndFrame(1280u, 720u);
    }
    TE_CHECK(!vpHoveredUnderFloat);
    TE_CHECK(floatHovered);
    TE_CHECK(TimeGUI::WantCaptureMouse());

    // Frame 5 & 6: Modal dialog opens on top; both viewport and floating window must be blocked, keyboard captured
    bool modalOpen = true;
    bool floatAllowedUnderModal = true;
    bool modalAllowed = false;
    for (int f = 0; f < 2; ++f)
    {
        TimeGUI::SetDeltaTime(1.0f / 60.0f);
        TimeGUI::BeginFrame(1280u, 720u);
        WindowConfig fltCfg;
        fltCfg.Pos = TEVector2(100.0f, 100.0f);
        fltCfg.Size = TEVector2(400.0f, 300.0f);
        fltCfg.Open = &floatOpen;
        if (TimeGUI::BeginWindow("__TestFloating", fltCfg))
        {
            floatAllowedUnderModal = TimeGUI::IsCurrentWindowInputAllowed();
            TimeGUI::EndWindow();
        }
        if (TimeGUI::BeginModal("__TestModal", &modalOpen, TEVector2(400.0f, 240.0f)))
        {
            modalAllowed = TimeGUI::IsCurrentWindowInputAllowed();
            TimeGUI::EndModal();
        }
        TimeGUI::EndFrame(1280u, 720u);
    }
    TE_CHECK(!floatAllowedUnderModal);
    TE_CHECK(modalAllowed);
    TE_CHECK(TimeGUI::IsAnyModalOrPopupOpen());
    TE_CHECK(TimeGUI::WantCaptureMouse());
    TE_CHECK(TimeGUI::WantCaptureKeyboard());

    // Frame 7: Modal closes -> IsAnyModalOrPopupOpen resets cleanly after EndFrame
    modalOpen = false;
    TimeGUI::SetDeltaTime(1.0f / 60.0f);
    TimeGUI::BeginFrame(1280u, 720u);
    TimeGUI::EndFrame(1280u, 720u);
    TE_CHECK(!TimeGUI::IsAnyModalOrPopupOpen());

    TimeGUI::ClearAuditPointer();
    TimeGUI::Shutdown();
}

TE_TEST_CASE(NativeForgeUISuite, AssetEditorDocking_SafeDockTitleAndZeroGhostTabs)
{
    TE_CHECK(TimeGUI::Init(nullptr));
    TimeGUI::ClearSavedLayout();

    const TEString longPathA = "E:\\TimeEngine\\Samples\\SampleShowcase/Assets/VFX/Fire/FX_StylizedFire.teasset";
    const TEString longPathB = "E:\\TimeEngine\\Samples\\SampleShowcase/Assets/VFX/Ice/FX_StylizedFire.teasset";
    const TEString hugeNamePath = "E:\\TimeEngine\\Samples\\SampleShowcase/Assets/Data/"
                                  "ExtremelyLongAssetFilenameThatExceedsForgeUIFortyEightCharacterBufferLimit.teasset";

    TEArray<AssetEditorTabComponent> tabs;
    const TEString titleA = AssetEditorSystem::BuildSafeDockTitle(longPathA, tabs);
    TE_CHECK(titleA.Length() > 0u && titleA.Length() <= 44u);
    TE_CHECK(!titleA.Contains("AssetEditor_"));
    TE_CHECK(!titleA.Contains("E:\\"));
    TE_CHECK_EQ(titleA, TEString("FX_StylizedFire"));

    AssetEditorTabComponent tabA;
    tabA.AssetPath = longPathA;
    tabA.DockTitle = titleA;
    tabs.Add(tabA);

    const TEString titleB = AssetEditorSystem::BuildSafeDockTitle(longPathB, tabs);
    TE_CHECK(titleB.Length() > 0u && titleB.Length() <= 44u);
    TE_CHECK(titleB != titleA);
    TE_CHECK(titleB.Contains("Ice/FX_StylizedFire"));

    const TEString titleHuge = AssetEditorSystem::BuildSafeDockTitle(hugeNamePath, tabs);
    TE_CHECK(titleHuge.Length() > 0u && titleHuge.Length() <= 44u);
    TE_CHECK(!titleHuge.Contains("AssetEditor_"));

    // Verify DockBuilderDockWindow -> GetWindowDockNode -> UndockWindow round-trip with zero ghost tabs
    TimeGUI::SetDeltaTime(1.0f / 60.0f);
    TimeGUI::BeginFrame(1280u, 720u);
    const uint32_t rootId = TimeGUI::DockSpace("TestAssetDock", TEVector2(1280.0f, 720.0f));
    TimeGUI::DockBuilderRemoveNode(rootId);
    TimeGUI::DockBuilderAddNode(rootId);
    TimeGUI::DockBuilderSetNodeSize(rootId, TEVector2(1280.0f, 720.0f));
    TimeGUI::DockBuilderDockWindow("Viewport", rootId);
    TimeGUI::DockBuilderDockWindow(titleA, rootId);
    TimeGUI::DockBuilderDockWindow(titleHuge, rootId);
    TimeGUI::DockBuilderFinish(rootId);

    TE_CHECK_EQ(TimeGUI::GetWindowDockNode(titleA), rootId);
    TE_CHECK_EQ(TimeGUI::GetWindowDockNode(titleHuge), rootId);
    TE_CHECK_EQ(TimeGUI::GetDockNodeWindowCount(rootId), 3u);

    TE_CHECK(TimeGUI::UndockWindow(titleA));
    TE_CHECK_EQ(TimeGUI::GetWindowDockNode(titleA), 0u);
    TE_CHECK_EQ(TimeGUI::GetDockNodeWindowCount(rootId), 2u);

    TE_CHECK(TimeGUI::UndockWindow(titleHuge));
    TE_CHECK_EQ(TimeGUI::GetWindowDockNode(titleHuge), 0u);
    TE_CHECK_EQ(TimeGUI::GetDockNodeWindowCount(rootId), 1u);

    TimeGUI::EndFrame(1280u, 720u);
    TimeGUI::Shutdown();
}

TE_TEST_CASE(NativeForgeUISuite, TimeGUI_ScrollDeltaPreservationAndNested2DScroll)
{
    TE_CHECK(TimeGUI::Init(nullptr));
    TimeGUI::ClearSavedLayout();

    // 1. PrepareFrame must peek (not drain) scroll delta so BeginFrame receives the real wheel delta
    Input::GetMouseScrollDelta(); // drain any prior residual
    Input::SetMouseScrollDelta(2.0f, -3.0f);
    TimeGUI::PrepareFrame();
    TE_CHECK(TimeGUI::HasPendingFrameWork());
    const MouseDelta stillQueued = Input::PeekMouseScrollDelta();
    TE_CHECK(stillQueued.x > 1.5f && stillQueued.y < -2.5f);

    TimeGUI::SetDeltaTime(1.0f / 60.0f);
    TimeGUI::SetAuditPointer(TEVector2(150.0f, 150.0f), false, false, false);
    TimeGUI::BeginFrame(1280u, 720u);
    const TEVector2 wheel = TimeGUI::GetMouseWheelDelta();
    TE_CHECK(wheel.x > 1.5f && wheel.y < -2.5f);
    TimeGUI::EndFrame(1280u, 720u);

    // 2. Innermost-first nested scroll routing & 2D scrollX/scrollY clamping
    float outerScrollY = 0.0f;
    float innerScrollX = 0.0f;
    float innerScrollY = 0.0f;

    auto renderNestedFrame = [&](float dx, float dy)
    {
        Input::GetMouseScrollDelta();
        if (dx != 0.0f || dy != 0.0f)
            Input::SetMouseScrollDelta(dx, dy);
        TimeGUI::PrepareFrame();
        TimeGUI::SetDeltaTime(1.0f / 60.0f);
        TimeGUI::SetAuditPointer(TEVector2(120.0f, 120.0f), false, false, false);
        TimeGUI::BeginFrame(1280u, 720u);
        WindowConfig rootCfg;
        rootCfg.NoTitleBar = true;
        rootCfg.Pos = TEVector2(0.0f, 0.0f);
        rootCfg.Size = TEVector2(1280.0f, 720.0f);
        if (TimeGUI::BeginWindow("##TestScrollHost", rootCfg))
        {
            if (TimeGUI::BeginScrollView("##OuterScroll", UIDimension::Px(400.0f), UIDimension::Px(300.0f),
                                         &outerScrollY))
            {
                if (TimeGUI::BeginScrollView2D("##InnerScroll2D", UIDimension::Px(320.0f), UIDimension::Px(220.0f),
                                               &innerScrollX, &innerScrollY, 900.0f, 900.0f))
                {
                    TimeGUI::Spacer(TEVector2(900.0f, 900.0f));
                    TimeGUI::EndScrollView2D();
                }
                TimeGUI::Spacer(TEVector2(300.0f, 600.0f));
                TimeGUI::EndScrollView();
            }
            TimeGUI::EndWindow();
        }
        TimeGUI::EndFrame(1280u, 720u);
    };

    // Frame 1: measure & register innermost hover ID
    renderNestedFrame(0.0f, 0.0f);
    // Frame 2: wheel down + horizontal wheel right -> only inner 2D scroll view moves, outer stays 0
    renderNestedFrame(-2.0f, -3.0f);
    TE_CHECK(innerScrollY > 0.0f);
    TE_CHECK(innerScrollX > 0.0f);
    TE_CHECK(outerScrollY <= 0.01f);

    // Extreme scroll clamps safely within content bounds
    innerScrollX = 99999.0f;
    innerScrollY = 99999.0f;
    renderNestedFrame(0.0f, 0.0f);
    TE_CHECK(innerScrollX < 900.0f && innerScrollX > 500.0f);
    TE_CHECK(innerScrollY < 900.0f && innerScrollY > 600.0f);

    TimeGUI::ClearAuditPointer();
    TimeGUI::Shutdown();
}

TE_TEST_CASE(NativeForgeUISuite, UICodeEdit_TypingNavigationAndAutoScroll)
{
    TE_CHECK(TimeGUI::Init(nullptr));
    TimeGUI::ClearSavedLayout();

    UICodeEdit editor("##TestCodeEdit");
    editor.SetSize(TEVector2(360.0f, 180.0f));
    TEString initial;
    for (int i = 0; i < 50; ++i)
    {
        if (i > 0)
            initial += "\n";
        initial += "line_" + TEString::FromInt(i) + "_";
        for (int k = 0; k < 20; ++k)
            initial += "abcdef1234";
    }
    editor.SetText(initial);
    editor.SetCursor(0, 0);
    editor.SetFocused(true);

    auto runEditorFrame = [&]()
    {
        TimeGUI::PrepareFrame();
        TimeGUI::SetDeltaTime(1.0f / 60.0f);
        TimeGUI::SetAuditPointer(TEVector2(120.0f, 90.0f), false, false, false);
        TimeGUI::BeginFrame(1280u, 720u);
        WindowConfig rootCfg;
        rootCfg.NoTitleBar = true;
        rootCfg.Pos = TEVector2(0.0f, 0.0f);
        rootCfg.Size = TEVector2(1280.0f, 720.0f);
        if (TimeGUI::BeginWindow("##TestCodeHost", rootCfg))
        {
            editor.DrawSelf();
            TimeGUI::EndWindow();
        }
        TimeGUI::EndFrame(1280u, 720u);
    };

    // Frame 1: verify WantCaptureKeyboard / WantTextInput when focused
    runEditorFrame();
    TE_CHECK(TimeGUI::WantCaptureKeyboard());
    TE_CHECK(TimeGUI::WantTextInput());

    // Frame 2: type real characters via OnCharEvent
    TimeGUI::OnCharEvent('H');
    TimeGUI::OnCharEvent('i');
    TimeGUI::OnCharEvent(' ');
    runEditorFrame();
    TE_CHECK(editor.GetText().StartsWith("Hi line_0_"));

    // Frame 3: End key jumps to end of long line and horizontally auto-scrolls
    TimeGUI::OnKeyEvent(Key::End, true);
    runEditorFrame();
    TE_CHECK(editor.GetScrollX() > 0.0f);

    // Frame 4-6: PageDown jumps down and vertically auto-scrolls
    TimeGUI::OnKeyEvent(Key::PageDown, true);
    runEditorFrame();
    TimeGUI::OnKeyEvent(Key::PageDown, true);
    runEditorFrame();
    TE_CHECK(editor.GetCursor().Line >= 10);
    TE_CHECK(editor.GetScrollY() > 0.0f);

    editor.SetFocused(false);
    TimeGUI::ClearAuditPointer();
    TimeGUI::Shutdown();
}

#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)
TE_TEST_CASE(NativeForgeUISuite, VSync_DX11PresentParams)
{
    const auto offTear = DirectX11RendererAPI::SelectPresentParams(EVSyncMode::Off, true);
    TE_CHECK_EQ(offTear.SyncInterval, 0u);
    TE_CHECK(offTear.UseAllowTearing);

    const auto offNoTear = DirectX11RendererAPI::SelectPresentParams(EVSyncMode::Off, false);
    TE_CHECK_EQ(offNoTear.SyncInterval, 0u);
    TE_CHECK(!offNoTear.UseAllowTearing);

    const auto onMode = DirectX11RendererAPI::SelectPresentParams(EVSyncMode::On, true);
    TE_CHECK_EQ(onMode.SyncInterval, 1u);
    TE_CHECK(!onMode.UseAllowTearing);

    const auto halfMode = DirectX11RendererAPI::SelectPresentParams(EVSyncMode::Half, true);
    TE_CHECK_EQ(halfMode.SyncInterval, 2u);
    TE_CHECK(!halfMode.UseAllowTearing);
}
#endif

TE_TEST_CASE(NativeForgeUISuite, UICaptureSystem_SynthesizeGlobsAndStackedPrepareRestore)
{
    TEArray<TEString> log;
    bool modalOpen = false;
    TEString modalSub;
    TEString activeSubMode;

    EditorModeComponent testMode;
    testMode.ModeId = "UnitTestMode";
    testMode.Name = "UnitTestMode";
    testMode.EnumerateSubModesFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> subs;
        subs.Add("SubA");
        subs.Add("SubB");
        return subs;
    };
    testMode.SetSubModeFn = [&](const TEString &sub) -> bool
    {
        activeSubMode = sub;
        log.Add("mode:" + sub);
        return true;
    };
    EditorWorld::RegisterMode(testMode);

    EditorModalComponent testModal;
    testModal.ModalId = "unit_test_modal";
    testModal.Title = "Unit Test Modal";
    testModal.IsOpenFn = [&]() { return modalOpen; };
    testModal.OpenForCaptureFn = [&](const TEString &sub)
    {
        modalOpen = true;
        modalSub = sub;
        log.Add("modal_open:" + sub);
    };
    testModal.CloseForCaptureFn = [&]()
    {
        modalOpen = false;
        log.Add("modal_close");
    };
    testModal.EnumerateSubStatesFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> subs;
        subs.Add("tab1");
        subs.Add("tab2");
        return subs;
    };
    EditorWorld::RegisterModal(testModal);

    // 1. Dynamic Pure-ECS synthesis discovers both mode+submodes and modal+substates
    const auto catalog = UICaptureSystem::SynthesizeCatalog(false);
    bool sawModeSub = false;
    bool sawModalSub = false;
    for (size_t i = 0; i < catalog.Num(); ++i)
    {
        if (catalog[i].Id == "mode/UnitTestMode/SubB")
            sawModeSub = true;
        if (catalog[i].Id == "modal/unit_test_modal/tab2" && catalog[i].SupportsInputAudit)
            sawModalSub = true;
    }
    TE_CHECK(sawModeSub);
    TE_CHECK(sawModalSub);

    // 2. Glob matcher handles '*' and '?' case-insensitively
    TE_CHECK(UICaptureSystem::MatchesGlob("modal/unit_test_*/*", "modal/UNIT_TEST_MODAL/tab2"));
    TE_CHECK(UICaptureSystem::MatchesGlob("mode/UnitTestMode/Sub?", "mode/UnitTestMode/SubA"));
    TE_CHECK(!UICaptureSystem::MatchesGlob("floating/*", "modal/unit_test_modal"));

    // 3. Composable '+' stacked prepare & LIFO restore
    const TEString prevMode = EditorWorld::GetActiveModeId();
    bool supportsAudit = false;
    TEArray<TEFunction<void()>> restores;
    TE_CHECK(UICaptureSystem::PrepareTargetSpec("mode/UnitTestMode/SubB+modal/unit_test_modal/tab2", supportsAudit,
                                                restores));
    TE_CHECK(supportsAudit);
    TE_CHECK(modalOpen);
    TE_CHECK_EQ(modalSub, TEString("tab2"));
    TE_CHECK_EQ(activeSubMode, TEString("SubB"));
    TE_CHECK_EQ(EditorWorld::GetActiveModeId(), TEString("UnitTestMode"));

    UICaptureSystem::RestoreTargetStack(restores);
    TE_CHECK(!modalOpen);
    TE_CHECK_EQ(EditorWorld::GetActiveModeId(), prevMode);
    TE_CHECK(restores.IsEmpty());

    EditorWorld::UnregisterModal("unit_test_modal");
    EditorWorld::UnregisterMode("UnitTestMode");
}

TE_TEST_CASE(NativeForgeUISuite, UICaptureSystem_CLIFlagParsingAndRegion)
{
    UICaptureSystem::RegisterCLIFlags();
    const char *argv[] = {"TimeEditor.exe",       "--capture-targets", "modal/*,mode/*",
                          "--capture-dir",        "Artifacts/TestCap", "--capture-region",
                          "active-modal",         "--capture-frames",  "6",
                          "--capture-input-audit"};
    const CLIParsedArgs parsed = CLIRegistry::Get().Parse(10, const_cast<char **>(argv), false);
    const UICaptureConfig cfg = UICaptureSystem::ParseConfig(parsed);

    TE_CHECK(cfg.HasCaptureRequest());
    TE_CHECK(!cfg.ListOnly);
    TE_CHECK(!cfg.CaptureAll);
    TE_CHECK(cfg.InputAudit);
    TE_CHECK_EQ(cfg.TargetGlobs, TEString("modal/*,mode/*"));
    TE_CHECK_EQ(cfg.OutputDir, TEString("Artifacts/TestCap"));
    TE_CHECK(cfg.Region == EUICaptureRegion::ActiveModal);
    TE_CHECK_EQ(cfg.WarmupFrames, 6u);
    TE_CHECK_EQ(UICaptureSystem::RegionToString(cfg.Region), TEString("active-modal"));
}

static uint32_t s_TestDeferredDestroyCount = 0u;
static uint64_t s_TestDeferredLastHandle = 0u;

static void TestDeferredDestroyCb(uint64_t handle, uint64_t aux)
{
    ++s_TestDeferredDestroyCount;
    s_TestDeferredLastHandle = handle ^ aux;
}

TE_TEST_CASE(NativeForgeUISuite, RHIDeferredDestroyQueue_BucketRotationAndFlush)
{
    RHIDeferredDestroyQueue::FlushAll();
    s_TestDeferredDestroyCount = 0u;
    s_TestDeferredLastHandle = 0u;

    RHIDeferredDestroyQueue::Enqueue(TestDeferredDestroyCb, 11u, 100u);
    RHIDeferredDestroyQueue::Enqueue(TestDeferredDestroyCb, 22u, 200u);
    TE_CHECK_EQ(RHIDeferredDestroyQueue::GetPendingCount(), 2u);

    // Entries enqueued in frame 0 must survive (kBucketCount - 1) subsequent Present() drains
    for (uint32_t i = 0; i < RHIDeferredDestroyQueue::kBucketCount - 1u; ++i)
    {
        RHIDeferredDestroyQueue::Drain();
        TE_CHECK_EQ(s_TestDeferredDestroyCount, 0u);
        TE_CHECK_EQ(RHIDeferredDestroyQueue::GetPendingCount(), 2u);
    }

    // The kBucketCount-th drain retires bucket 0 in FIFO order
    RHIDeferredDestroyQueue::Drain();
    TE_CHECK_EQ(s_TestDeferredDestroyCount, 2u);
    TE_CHECK_EQ(s_TestDeferredLastHandle, 22u ^ 200u);
    TE_CHECK_EQ(RHIDeferredDestroyQueue::GetPendingCount(), 0u);

    // FlushAll retires all buckets immediately on shutdown
    RHIDeferredDestroyQueue::Enqueue(TestDeferredDestroyCb, 33u, 0u);
    RHIDeferredDestroyQueue::Drain();
    RHIDeferredDestroyQueue::Enqueue(TestDeferredDestroyCb, 44u, 0u);
    TE_CHECK_EQ(RHIDeferredDestroyQueue::GetPendingCount(), 2u);

    RHIDeferredDestroyQueue::FlushAll();
    TE_CHECK_EQ(s_TestDeferredDestroyCount, 4u);
    TE_CHECK_EQ(s_TestDeferredLastHandle, 44u);
    TE_CHECK_EQ(RHIDeferredDestroyQueue::GetPendingCount(), 0u);
}

TE_TEST_CASE(NativeForgeUISuite, TScriptSyntaxHighlighter_SixteenUniqueColors)
{
    const TScriptSyntaxTokenType allTypes[] = {TScriptSyntaxTokenType::Default,
                                               TScriptSyntaxTokenType::ControlKeyword,
                                               TScriptSyntaxTokenType::DeclarationKeyword,
                                               TScriptSyntaxTokenType::BoolNilConstant,
                                               TScriptSyntaxTokenType::Type,
                                               TScriptSyntaxTokenType::FunctionCall,
                                               TScriptSyntaxTokenType::Hook,
                                               TScriptSyntaxTokenType::PropertyField,
                                               TScriptSyntaxTokenType::GlobalAPI,
                                               TScriptSyntaxTokenType::Macro,
                                               TScriptSyntaxTokenType::Number,
                                               TScriptSyntaxTokenType::String,
                                               TScriptSyntaxTokenType::Comment,
                                               TScriptSyntaxTokenType::Operator,
                                               TScriptSyntaxTokenType::Punctuation,
                                               TScriptSyntaxTokenType::Error};

    TESet<uint32_t> seen;
    for (TScriptSyntaxTokenType t : allTypes)
    {
        const uint32_t col = TScriptSyntaxHighlighter::GetColorForTokenType(t);
        TE_CHECK(!seen.Contains(col));
        seen.Add(col);
    }
    TE_CHECK_EQ(seen.Num(), 16u);
    TE_CHECK(!TScriptSyntaxHighlighter::IsKeyword("private"));
    TE_CHECK(!TScriptSyntaxHighlighter::IsKeyword("protected"));
    TE_CHECK(TScriptSyntaxHighlighter::IsKeyword("public"));
    TE_CHECK(TScriptSyntaxHighlighter::IsKeyword("return"));
}

TE_TEST_CASE(NativeForgeUISuite, TScriptAutoComplete_ExternalCompletionSource)
{
    TScriptAutoComplete::RegisterCompletionSourceFn(
        "UnitTestSource",
        [](const TEString &, const TEString &, const TEString &, TEArray<TScriptCompletionItem> &outItems)
        {
            outItems.Add(
                {"TE_C9_TEST_PROP", "TE_C9_TEST_PROP", "UnitTest External Property", TScriptCompletionKind::Property});
        });

    const TEArray<TScriptCompletionItem> hits = TScriptAutoComplete::GetCompletions("TE_C9_TEST", "", "");
    bool found = false;
    for (size_t i = 0; i < hits.Num(); ++i)
    {
        if (hits[i].Label == "TE_C9_TEST_PROP")
            found = true;
    }
    TScriptAutoComplete::UnregisterCompletionSourceFn("UnitTestSource");
    TE_CHECK(found);
}

TE_TEST_CASE(NativeForgeUISuite, UICaptureSystem_RegistersPopupTargets)
{
    const TEArray<UICaptureCatalogEntry> catalog = UICaptureSystem::SynthesizeCatalog(false);
    auto hasTarget = [&](const char *id)
    {
        for (size_t i = 0; i < catalog.Num(); ++i)
        {
            if (catalog[i].Id == id && catalog[i].Category == EUICaptureCategory::Popup)
                return true;
        }
        return false;
    };
    TE_CHECK(hasTarget("popup/play_config"));
    TE_CHECK(hasTarget("popup/viewport_options"));
    TE_CHECK(hasTarget("popup/viewport_context"));
    TE_CHECK(hasTarget("popup/add_component"));
    TE_CHECK(hasTarget("popup/content_browser_context"));
    TE_CHECK(hasTarget("popup/hierarchy_context"));
}

TE_TEST_CASE(NativeForgeUISuite, ShadingMode_WireframeSyncsGeneralSettings)
{
    auto &settings = GeneralEngineSettings::Get();
    const bool prevWire = settings.IsShowWireframeEnabled();

    EditorLayer ed;
    ed.SetShadingMode(EShadingMode::Lit);
    TE_CHECK(!settings.IsShowWireframeEnabled());
    TE_CHECK_EQ(static_cast<int>(ed.GetShadingMode()), static_cast<int>(EShadingMode::Lit));

    ed.SetShadingMode(EShadingMode::Wireframe);
    TE_CHECK(settings.IsShowWireframeEnabled());
    TE_CHECK_EQ(static_cast<int>(ed.GetShadingMode()), static_cast<int>(EShadingMode::Wireframe));

    ed.SetShadingMode(EShadingMode::Unlit);
    TE_CHECK(!settings.IsShowWireframeEnabled());
    TE_CHECK_EQ(static_cast<int>(ed.GetShadingMode()), static_cast<int>(EShadingMode::Unlit));

    // Toggle from settings side overrides Unlit with Wireframe, then restores Unlit cleanly
    settings.SetShowWireframe(true);
    TE_CHECK_EQ(static_cast<int>(ed.GetShadingMode()), static_cast<int>(EShadingMode::Wireframe));
    settings.SetShowWireframe(false);
    TE_CHECK_EQ(static_cast<int>(ed.GetShadingMode()), static_cast<int>(EShadingMode::Unlit));

    ed.SetShadingMode(EShadingMode::Lit);
    settings.SetShowWireframe(true);
    TE_CHECK_EQ(static_cast<int>(ed.GetShadingMode()), static_cast<int>(EShadingMode::Wireframe));
    settings.SetShowWireframe(false);
    TE_CHECK_EQ(static_cast<int>(ed.GetShadingMode()), static_cast<int>(EShadingMode::Lit));

    settings.SetShowWireframe(prevWire);
}

TE_TEST_CASE(NativeForgeUISuite, TECollisionDebug_PIEToggle)
{
    const bool prevEd = TECollisionDebug::bShowOutlines;
    const bool prevGame = TECollisionDebug::bShowOutlinesInGame;
    const bool prevPlay = TECollisionDebug::bIsRuntimePlaying;

    TECollisionDebug::bShowOutlines = true;
    TECollisionDebug::bShowOutlinesInGame = false;
    TECollisionDebug::bIsRuntimePlaying = false;
    TE_CHECK(TECollisionDebug::ShouldDrawOutlines());

    TECollisionDebug::bIsRuntimePlaying = true;
    TE_CHECK(!TECollisionDebug::ShouldDrawOutlines());

    TECollisionDebug::bShowOutlinesInGame = true;
    TE_CHECK(TECollisionDebug::ShouldDrawOutlines());

    TECollisionDebug::bShowOutlines = false;
    TECollisionDebug::bIsRuntimePlaying = false;
    TE_CHECK(!TECollisionDebug::ShouldDrawOutlines());

    TECollisionDebug::bShowOutlines = prevEd;
    TECollisionDebug::bShowOutlinesInGame = prevGame;
    TECollisionDebug::bIsRuntimePlaying = prevPlay;
}

TE_TEST_CASE(NativeForgeUISuite, TemplateTeinfo_ParserReadsAllFields)
{
    const TEString tmpPath = TEFileSystem::GetTempDirectory() / "te_unit_template_test.teinfo";
    const TEString body = "FormatVersion: 2\n"
                          "Name: Arena Shooter\n"
                          "Description: Fast multiplayer arena starter.\n"
                          "Category: Multiplayer\n"
                          "DefaultScriptMode: Hybrid\n"
                          "SupportedScriptModes: TScript, Cpp, Hybrid\n"
                          "IsMultiplayer: true\n"
                          "MultiplayerAuthority: DedicatedServer\n"
                          "Variant: Hybrid | true | HybridMP\n"
                          "Variant: Cpp | false | ../EscapeAttempt\n";
    TE_CHECK(TEFileSystem::WriteAllText(tmpPath, body));

    ProjectHubLayer::ProjectTemplateInfo info;
    TE_CHECK(ProjectHubLayer::ParseTemplateInfoFile(tmpPath, info));
    TE_CHECK_EQ(info.FormatVersion, 2);
    TE_CHECK_EQ(info.Name, TEString("Arena Shooter"));
    TE_CHECK_EQ(info.Category, TEString("Multiplayer"));
    TE_CHECK_EQ(info.DefaultScriptMode, TEString("Hybrid"));
    TE_CHECK_EQ(info.SupportedScriptModes.Num(), 3u);
    TE_CHECK(info.IsMultiplayer);
    TE_CHECK_EQ(info.MultiplayerAuthority, TEString("DedicatedServer"));
    TE_CHECK_EQ(info.Variants.Num(), 1u);
    TE_CHECK_EQ(info.Variants[0].RelativePath, TEString("HybridMP"));
    TE_CHECK(info.Variants[0].IsMultiplayer);

    TEFileSystem::Remove(tmpPath);
}

TE_TEST_CASE(NativeForgeUISuite, AutoScroll_PinningBehavior)
{
    TE_CHECK_EQ(TerminalPanel::ComputeNextAutoScrollY(120.0f, true, true), 1000000.0f);
    TE_CHECK_EQ(TerminalPanel::ComputeNextAutoScrollY(120.0f, false, true), 120.0f);
    TE_CHECK_EQ(TerminalPanel::ComputeNextAutoScrollY(120.0f, true, false), 120.0f);

    TE_CHECK_EQ(HistoryPanel::ComputeNextAutoScrollY(45.0f, true, true), 1000000.0f);
    TE_CHECK_EQ(HistoryPanel::ComputeNextAutoScrollY(45.0f, false, true), 45.0f);
    TE_CHECK_EQ(HistoryPanel::ComputeNextAutoScrollY(45.0f, true, false), 45.0f);
}

TE_TEST_CASE(NativeForgeUISuite, TemplateTeinfo_NestedVariantDiscovery)
{
    const TEString root = TEFileSystem::GetTempDirectory() / "te_unit_tpl_variants";
    if (TEFileSystem::Exists(root))
        TEFileSystem::RemoveAll(root);

    // 1. Folder without Template.teinfo (even with .teproj) must be ignored
    const TEString noInfo = root / "NoInfoFolder";
    TEFileSystem::CreateDirectories(noInfo);
    TEFileSystem::WriteAllText(noInfo / "Legacy.teproj", "Project: Legacy\n");

    // 2. Folder with Template.teinfo whose declared variant does not exist must be skipped (zero flat fallback)
    const TEString flatOnly = root / "FlatOnly";
    TEFileSystem::CreateDirectories(flatOnly);
    TEFileSystem::WriteAllText(flatOnly / "Flat.teproj", "Project: Flat\n");
    TEFileSystem::WriteAllText(flatOnly / "Template.teinfo",
                               "FormatVersion: 1\nName: Flat Only\nDefaultScriptMode: TScript\n"
                               "Variant: TScript | false | TScript\n");

    // 3. Valid template with two nested variants
    const TEString multi = root / "MultiVar";
    TEFileSystem::CreateDirectories(multi / "TScript");
    TEFileSystem::CreateDirectories(multi / "HybridMP");
    TEFileSystem::WriteAllText(multi / "TScript" / "Game.teproj", "Project: Multi Game\n");
    TEFileSystem::WriteAllText(multi / "HybridMP" / "Game.teproj", "Project: Multi Game MP\n");
    TEFileSystem::WriteAllText(multi / "Template.teinfo",
                               "FormatVersion: 1\nName: Multi Var\nDefaultScriptMode: TScript\nIsMultiplayer: false\n"
                               "Variant: TScript | false | TScript\n"
                               "Variant: Hybrid | true | HybridMP\n");

    TEArray<ProjectHubLayer::ProjectTemplateInfo> discovered;
    ProjectHubLayer::ScanTemplateDirectory(root, discovered);
    TE_CHECK_EQ(discovered.Num(), 1u);
    if (discovered.Num() == 1u)
    {
        const auto &tpl = discovered[0];
        TE_CHECK_EQ(tpl.Name, TEString("Multi Var"));
        TE_CHECK_EQ(tpl.Variants.Num(), 2u);
        TE_CHECK(tpl.SupportsMultiplayer);
        TE_CHECK_EQ(tpl.SupportedScriptModes.Num(), 2u);
        TE_CHECK(tpl.FindVariant("TScript", false) != nullptr);
        TE_CHECK(tpl.FindVariant("Hybrid", true) != nullptr);
        TE_CHECK(tpl.FindVariant("Cpp", false) == nullptr);
        TE_CHECK(tpl.FindVariant("TScript", true) == nullptr);
    }

    TEFileSystem::RemoveAll(root);
}

TE_TEST_CASE(NativeForgeUISuite, TemplateTeinfo_BasePathParsingAndTraversalGuard)
{
    const TEString root = TEFileSystem::GetTempDirectory() / "te_unit_tpl_basepath";
    if (TEFileSystem::Exists(root))
        TEFileSystem::RemoveAll(root);

    // 1. Traversal attempt in BasePath must be ignored
    const TEString escapeInfo = root / "escape.teinfo";
    TEFileSystem::CreateDirectories(root);
    TEFileSystem::WriteAllText(
        escapeInfo, "FormatVersion: 1\nName: Escape\nBasePath: ../Outside\nVariant: TScript | false | TScript\n");
    ProjectHubLayer::ProjectTemplateInfo parsedEscape;
    TE_CHECK(ProjectHubLayer::ParseTemplateInfoFile(escapeInfo, parsedEscape));
    TE_CHECK(parsedEscape.BasePath.IsEmpty());

    // 2. Missing declared BasePath must cause template to be skipped
    const TEString missingBase = root / "MissingBase";
    TEFileSystem::CreateDirectories(missingBase / "TScript");
    TEFileSystem::WriteAllText(missingBase / "TScript" / "Game.teproj", "Project: MissingBase\n");
    TEFileSystem::WriteAllText(missingBase / "Template.teinfo",
                               "FormatVersion: 1\nName: Missing Base\nBasePath: Base\nDefaultScriptMode: TScript\n"
                               "Variant: TScript | false | TScript\n");

    // 3. Valid BasePath + nested variant overlay
    const TEString validTpl = root / "ValidOverlay";
    TEFileSystem::CreateDirectories(validTpl / "Base" / "Assets");
    TEFileSystem::CreateDirectories(validTpl / "TScript");
    TEFileSystem::WriteAllText(validTpl / "TScript" / "Game.teproj", "Project: Valid Overlay\n");
    TEFileSystem::WriteAllText(validTpl / "Template.teinfo",
                               "FormatVersion: 1\nName: Valid Overlay\nBasePath: Base\nDefaultScriptMode: TScript\n"
                               "Variant: TScript | false | TScript\n");

    TEArray<ProjectHubLayer::ProjectTemplateInfo> discovered;
    ProjectHubLayer::ScanTemplateDirectory(root, discovered);
    TE_CHECK_EQ(discovered.Num(), 1u);
    if (discovered.Num() == 1u)
    {
        TE_CHECK_EQ(discovered[0].BasePath, TEString("Base"));
        TE_CHECK(!discovered[0].ResolvedBasePath.IsEmpty());
        TE_CHECK(TEFileSystem::IsDirectory(discovered[0].ResolvedBasePath));
    }

    TEFileSystem::RemoveAll(root);
}

TE_TEST_CASE(NativeForgeUISuite, ProjectSerializer_SourceModuleRoundTrip)
{
    const TEString tmpProj = TEFileSystem::GetTempDirectory() / "te_unit_srcmod.teproj";
    {
        TERef<Project> p = CreateRef<Project>();
        p->GetConfig().Name = "NativeGame";
        p->GetConfig().AssetDirectory = "Assets";
        p->GetConfig().StartScene = "Assets/Scenes/MainScene.teasset";
        p->GetConfig().SourceModule = true;
        ProjectSerializer s(p);
        TE_CHECK(s.Serialize(tmpProj));
    }
    {
        TERef<Project> loaded = CreateRef<Project>();
        ProjectSerializer s(loaded);
        TE_CHECK(s.Deserialize(tmpProj));
        TE_CHECK(loaded->GetConfig().SourceModule);
        TE_CHECK_EQ(loaded->GetConfig().Name, TEString("NativeGame"));
    }
    if (TEFileSystem::Exists(tmpProj))
        TEFileSystem::Remove(tmpProj);
}

TE_TEST_CASE(NativeForgeUISuite, MultiplayerPIESettings_DefaultsOfflineInViewport)
{
    MultiplayerPIESettings defaults;
    TE_CHECK(defaults.ExecutionMode == EPlayExecutionMode::PlayInViewport);
    TE_CHECK(defaults.NetMode == EPIENetMode::Standalone);

    MultiplayerPIELauncher launcher;
    launcher.ApplyProjectDefaults(false, false, 0, 0);
    TE_CHECK(launcher.GetSettings().ExecutionMode == EPlayExecutionMode::PlayInViewport);
    TE_CHECK(launcher.GetSettings().NetMode == EPIENetMode::Standalone);
    TE_CHECK_EQ(launcher.GetSettings().ServerPort, defaults.ServerPort);
    TE_CHECK_EQ(launcher.GetSettings().PlayerCount, defaults.PlayerCount);

    launcher.ApplyProjectDefaults(true, true, 8888, 4);
    TE_CHECK(launcher.GetSettings().NetMode == EPIENetMode::PlayAsClient);
    TE_CHECK_EQ(launcher.GetSettings().ServerPort, static_cast<uint16_t>(8888));
    TE_CHECK_EQ(launcher.GetSettings().PlayerCount, 4u);

    launcher.ApplyProjectDefaults(true, false, 7777, 3);
    TE_CHECK(launcher.GetSettings().NetMode == EPIENetMode::PlayAsListenServer);
    TE_CHECK_EQ(launcher.GetSettings().PlayerCount, 3u);
}

TE_TEST_CASE(NativeForgeUISuite, AssetRegistry_NoDuplicateTypesAndAudioMarkdownImport)
{
    TE_CHECK_EQ(AssetTypeRegistry::Get().GetDuplicateRegistrationCount(), 0u);

    const AssetTypeDescriptor *audioDesc = AssetTypeRegistry::Get().FindByName("AudioClip");
    TE_CHECK(audioDesc != nullptr);
    if (audioDesc)
    {
        TE_CHECK(audioDesc->DataComponentID != NullComponentID);
        TE_CHECK(static_cast<bool>(audioDesc->LoadFn));
        TE_CHECK(static_cast<bool>(audioDesc->SaveFn));
        TE_CHECK(static_cast<bool>(audioDesc->ImportFn));
        TE_CHECK(static_cast<bool>(audioDesc->CreateDefaultFn));
    }

    const TEString root = TEFileSystem::GetTempDirectory() / "te_unit_c12_assets";
    if (TEFileSystem::Exists(root))
        TEFileSystem::RemoveAll(root);
    TEFileSystem::CreateDirectories(root);

    // AudioClip round-trip preserves Line-1 AssetType header and sound cue properties
    const TEString audioPath = root / "TestCue.teasset";
    TEAudioClipAsset outClip;
    outClip.Name = "TestCue";
    outClip.SourceFilePath = "Resources/Audio/SampleTone.wav";
    outClip.Volume = 0.75f;
    outClip.Pitch = 1.25f;
    outClip.Loop = true;
    outClip.Spatial = true;
    TE_CHECK(TEAudioClipAsset::SaveToFile(outClip, audioPath));
    TE_CHECK_EQ(AssetManager::ParseTeAssetLine1Type(audioPath), TEString("AudioClip"));

    TEAudioClipAsset loadedClip;
    TE_CHECK(TEAudioClipAsset::LoadFromFile(loadedClip, audioPath));
    TE_CHECK_EQ(loadedClip.SourceFilePath, TEString("Resources/Audio/SampleTone.wav"));
    TE_CHECK(Abs(loadedClip.Volume - 0.75f) < 0.01f);
    TE_CHECK(Abs(loadedClip.Pitch - 1.25f) < 0.01f);
    TE_CHECK(loadedClip.Loop);
    TE_CHECK(loadedClip.Spatial);

    // Markdown import wraps .md into .teasset with Line-1 AssetType header and strips header on load
    const AssetTypeDescriptor *mdDesc = AssetTypeRegistry::Get().FindByImportExtension(".md");
    TE_CHECK(mdDesc != nullptr);
    if (mdDesc)
        TE_CHECK_EQ(mdDesc->TypeName, TEString("MarkdownAsset"));

    const TEString srcMd = root / "Readme.md";
    TEFileSystem::WriteAllText(srcMd, "# Design Doc\nHello TimeEngine\n");
    AssetImportConfig cfg;
    cfg.SourceFilePath = srcMd;
    cfg.TargetDirectory = root / "Imported";
    cfg.TargetAssetName = "DesignDoc";
    cfg.TargetExtension = ".teasset";
    cfg.AssetType = "MarkdownAsset";
    TEString createdPath;
    TE_CHECK(AssetManager::ImportAsset(cfg, createdPath));
    TE_CHECK_EQ(AssetManager::ParseTeAssetLine1Type(createdPath), TEString("MarkdownAsset"));

    MarkdownAsset loadedMd;
    TE_CHECK(MarkdownAsset::LoadFromFile(loadedMd, createdPath));
    TE_CHECK(!loadedMd.Content.StartsWith("// AssetType:"));
    TE_CHECK(loadedMd.Content.StartsWith("# Design Doc"));

    TEFileSystem::RemoveAll(root);
}

TE_TEST_CASE(NativeForgeUISuite, TScript_LineBreakpointsAndFocusedCodeEditShortcut)
{
    TScriptInterpreter::ClearAllGlobalBreakpoints();

    const TEString src = "on_ready() {\n"
                         "    var a = 1\n"
                         "    var b = a + 2\n"
                         "}\n";

    UICodeEdit editor("##C12BreakpointTest");
    editor.SetLanguage(ECodeLanguage::TScript);
    editor.SetText(src);
    editor.OnBreakpointToggled = [](int line, bool enabled)
    { TScriptInterpreter::SetGlobalBreakpoint("Assets/Scripts/TestBP.teasset", line, enabled); };
    editor.ToggleBreakpoint(3);
    TE_CHECK(TScriptInterpreter::HasGlobalBreakpoint("Assets/Scripts/TestBP.teasset", 3));

    TScriptLexer lexer(src);
    TScriptParser parser(lexer.Tokenize());
    auto prog = CreateRef<TScriptProgram>(parser.ParseProgram());
    TE_CHECK(!parser.HasError());

    int32_t hitLine = 0;
    TEString hitFunc;
    TScriptInterpreter interp;
    interp.SetDebugScriptId("Assets\\Scripts\\TestBP.teasset");
    interp.SetBreakpointHitCallback(
        [&](const TEString &, const TEString &funcName, int32_t line)
        {
            hitFunc = funcName;
            hitLine = line;
        });
    interp.LoadProgram(prog);
    interp.DispatchReady();
    TE_CHECK_EQ(hitLine, 3);
    TE_CHECK_EQ(hitFunc, TEString("on_ready"));

    // Focused UICodeEdit receives dispatched shortcuts cleanly
    editor.SetFocused(true);
    TE_CHECK(UICodeEdit::HasFocusedEditor());
    editor.SetCursor(0, 0);
    editor.InsertTextAtCursor("// edit\n");
    TE_CHECK(editor.GetText().StartsWith("// edit\n"));
    TE_CHECK(UICodeEdit::DispatchFocusedShortcut("Editor_Undo"));
    TE_CHECK_EQ(editor.GetText(), src);
    editor.SetFocused(false);
    TE_CHECK(!UICodeEdit::HasFocusedEditor());

    TScriptInterpreter::ClearAllGlobalBreakpoints();
}

TE_TEST_CASE(NativeForgeUISuite, CaptureRegion_ViewportParseAndPNGSequenceBackend)
{
    TE_CHECK(UICaptureSystem::ParseRegion("viewport") == EUICaptureRegion::Viewport);
    TE_CHECK(UICaptureSystem::ParseRegion("scene-viewport") == EUICaptureRegion::Viewport);
    TE_CHECK_EQ(UICaptureSystem::RegionToString(EUICaptureRegion::Viewport), TEString("viewport"));

    const TEString outDir = TEFileSystem::GetTempDirectory() / "te_unit_c12_pngseq";
    if (TEFileSystem::Exists(outDir))
        TEFileSystem::RemoveAll(outDir);

    VideoRecordConfig recCfg;
    recCfg.OutputPath = outDir;
    recCfg.Width = 16u;
    recCfg.Height = 16u;
    recCfg.TargetFps = 30u;
    recCfg.Backend = EVideoBackend::ImageSequence;

    VideoRecorder recorder;
    TE_CHECK(recorder.Start(recCfg));
    TEArray<uint8_t> pixels;
    pixels.Resize(16u * 16u * 4u, 200u);
    TE_CHECK(recorder.SubmitFrame(pixels.Data(), 16u, 16u, 16u * 4u));
    recorder.Stop();

    const TEString firstFrame = outDir / "frame_000000.png";
    TE_CHECK(TEFileSystem::Exists(firstFrame));
    const TEArray<uint8_t> pngBytes = TEFileSystem::ReadAllBytes(firstFrame);
    TE_CHECK(pngBytes.Num() > 8u);
    if (pngBytes.Num() > 8u)
    {
        TE_CHECK_EQ(pngBytes[0], static_cast<uint8_t>(0x89u));
        TE_CHECK_EQ(pngBytes[1], static_cast<uint8_t>(0x50u));
        TE_CHECK_EQ(pngBytes[2], static_cast<uint8_t>(0x4Eu));
        TE_CHECK_EQ(pngBytes[3], static_cast<uint8_t>(0x47u));
    }

    TEFileSystem::RemoveAll(outDir);
}

TE_TEST_CASE(NativeForgeUISuite, MultiViewport_MonitorClampingAndPinnedMainViewport)
{
    TEArray<UIMonitorInfo> monitors;
    UIMonitorInfo primary;
    primary.Index = 0;
    primary.WorkArea = UIRect{0.0f, 0.0f, 1920.0f, 1040.0f};
    primary.DPIScale = TEVector2(1.0f, 1.0f);
    primary.IsPrimary = true;
    monitors.Add(primary);

    UIMonitorInfo leftMon;
    leftMon.Index = 1;
    leftMon.WorkArea = UIRect{-1920.0f, 0.0f, 1920.0f, 1080.0f};
    leftMon.DPIScale = TEVector2(1.5f, 1.5f);
    leftMon.IsPrimary = false;
    monitors.Add(leftMon);

    // Valid rect on negative-X left monitor stays on that monitor
    const UIRect onLeft = TimeGUI::ClampRectToMonitors(UIRect{-1400.0f, 120.0f, 640.0f, 480.0f}, monitors);
    TE_CHECK(onLeft.X <= -760.0f && onLeft.X >= -1920.0f);

    // Disconnected/off-screen rect clamps cleanly back onto primary monitor
    const UIRect offScreen = TimeGUI::ClampRectToMonitors(UIRect{5200.0f, 3200.0f, 800.0f, 600.0f}, monitors);
    TE_CHECK(offScreen.X >= 0.0f && offScreen.X + offScreen.W <= 1920.0f);
    TE_CHECK(offScreen.Y >= 0.0f && offScreen.Y + offScreen.H <= 1040.0f);

    // Fixed main Viewport lock refuses tear-off and secondary OS viewport creation
    TimeGUI::Init(nullptr);
    TimeGUI::SetWindowPinnedToMainViewport("Viewport", true);
    TE_CHECK(TimeGUI::IsWindowPinnedToMainViewport("Viewport"));
    TE_CHECK_EQ(TimeGUI::TearOffWindowToViewport("Viewport", TEVector2(100.0f, 100.0f), TEVector2(600.0f, 400.0f)),
                UI_MAIN_VIEWPORT_ID);

    UIViewportDesc blockedDesc;
    blockedDesc.Title = "Viewport";
    blockedDesc.Pos = TEVector2(100.0f, 100.0f);
    blockedDesc.Size = TEVector2(600.0f, 400.0f);
    TE_CHECK_EQ(TimeGUI::CreateSecondaryViewport(blockedDesc), UI_MAIN_VIEWPORT_ID);

    // Non-pinned panels create virtual secondary viewports cleanly and preserve DPI + virtual desktop coords
    const UIViewportID secId =
        TimeGUI::TearOffWindowToViewport("Properties", TEVector2(-1200.0f, 80.0f), TEVector2(420.0f, 640.0f));
    TE_CHECK(secId != UI_MAIN_VIEWPORT_ID);
    TE_CHECK(TimeGUI::UpdateMonitorDPI(secId, TEVector2(1.5f, 1.5f)));
    const TEVector2 local = TimeGUI::ScreenToLocal(secId, TEVector2(-1100.0f, 130.0f));
    TE_CHECK(Abs(local.x - 100.0f) < 0.01f);
    TE_CHECK(Abs(local.y - 50.0f) < 0.01f);
    TE_CHECK(!TimeGUI::DestroySecondaryViewport(UI_MAIN_VIEWPORT_ID));
    TE_CHECK(TimeGUI::DestroySecondaryViewport(secId));

    TimeGUI::SetWindowPinnedToMainViewport("Viewport", false);
    TimeGUI::Shutdown();
}

TE_TEST_CASE(NativeForgeUISuite, RenderWorld_ArchetypeExtractionAndCacheEpoch)
{
    // 1. AssetManager path-cache epoch monotonically increments on invalidation
    const uint64_t epochBefore = AssetManager::GetCacheEpoch();
    AssetManager::InvalidatePathCache();
    const uint64_t epochAfter = AssetManager::GetCacheEpoch();
    TE_CHECK(epochAfter > epochBefore);

    // 2. SpriteComponent transient render cache invalidates cleanly on property edits
    SpriteComponent sc;
    sc.CachedAssetEpoch = epochAfter;
    sc.CachedTextureFailed = true;
    sc.CachedTextureHandle = 999u;
    sc.CachedMaterialSortKey = 42u;
    sc.OnPropertyChanged("TexturePath");
    TE_CHECK_EQ(sc.CachedAssetEpoch, static_cast<uint64_t>(0));
    TE_CHECK(!sc.CachedTextureFailed);
    TE_CHECK_EQ(sc.CachedTextureHandle, NullAssetHandle);
    TE_CHECK_EQ(sc.CachedMaterialSortKey, static_cast<uint64_t>(0));

    // 3. Archetype-chunk RenderWorld::ExtractFrom extracts mixed renderables, parented transforms, and lights
    EntityManager em;
    EntityID rootId = em.CreateEntity();
    {
        auto *tc = em.AddComponent<TransformComponent>(rootId);
        tc->Transform.Position = TEVector(10.0f, 5.0f, 0.0f);
        auto *spr = em.AddComponent<SpriteComponent>(rootId);
        spr->Size = TEVector2(2.0f, 3.0f);
        spr->Color = TEColor::White();
    }

    EntityID childId = em.CreateEntity();
    {
        auto *tc = em.AddComponent<TransformComponent>(childId);
        tc->Transform.Position = TEVector(3.0f, -2.0f, 0.0f);
        tc->Parent = rootId;
        em.AddComponent<BoxComponent>(childId);
    }

    EntityID shapeId = em.CreateEntity();
    {
        em.AddComponent<TransformComponent>(shapeId);
        em.AddComponent<CircleComponent>(shapeId);
        em.AddComponent<TriangleComponent>(shapeId);
        em.AddComponent<Line2DComponent>(shapeId);
    }

    EntityID lightId = em.CreateEntity();
    {
        em.AddComponent<TransformComponent>(lightId);
        auto *lc = em.AddComponent<LightComponent>(lightId);
        lc->Intensity = 2.0f;
        auto *amb = em.AddComponent<AmbientLightComponent>(lightId);
        amb->Intensity = 0.5f;
    }

    RenderWorld rw;
    rw.ExtractFrom(em);
    rw.SwapBuffers();
    const RenderFrameData &frame = rw.GetReadFrame();

    // 1 Sprite + 1 Box + 1 Circle + 1 Triangle + 1 Line2D = 5 packets
    TE_CHECK_EQ(frame.Packets.Num(), static_cast<size_t>(5));
    TE_CHECK_EQ(frame.Lights.Num(), static_cast<size_t>(1));
    TE_CHECK(frame.HasAmbient);

    // Verify child box resolved parented world position (10+3 = 13, 5-2 = 3)
    bool foundChildBox = false;
    for (size_t i = 0; i < frame.Packets.Num(); ++i)
    {
        if (frame.Packets[i].SourceEntity == childId && frame.Packets[i].Kind == ERenderPacketKind::BoxShape)
        {
            foundChildBox = true;
            TE_CHECK(Abs(frame.Packets[i].WorldTransform[3][0] - 13.0f) < 0.01f);
            TE_CHECK(Abs(frame.Packets[i].WorldTransform[3][1] - 3.0f) < 0.01f);
        }
    }
    TE_CHECK(foundChildBox);

    // Verify hiddenMask suppresses BoxComponent cleanly
    ComponentMask hidden;
    hidden.Set(ComponentTypeID::Get<BoxComponent>());
    rw.ExtractFrom(em, &hidden);
    rw.SwapBuffers();
    TE_CHECK_EQ(rw.GetReadFrame().Packets.Num(), static_cast<size_t>(4));
}

TE_TEST_CASE(Audio, ProjectAudioSettings_BusRoutingAndCueUnwrap)
{
    AudioSettingsConfig prev = AudioSettingsConfig::Get();
    AudioEngine::ClearCustomBuses();

    AudioSettingsConfig cfg;
    cfg.bEnabled = true;
    cfg.MasterVolume = 0.8f;
    cfg.SampleRate = 44100;
    cfg.Channels = 2;
    cfg.GlobalMaxVoices = 24;
    cfg.VoiceStealingPolicy = EAudioVoiceStealingPolicy::Oldest;
    cfg.DefaultBus = "SFX";
    cfg.DuckingAttackSec = 0.04f;
    cfg.DuckingReleaseSec = 0.20f;
    AudioEngine::ApplySettings(cfg);

    TE_CHECK(Abs(AudioEngine::GetMasterVolume() - 0.8f) < 0.001f);
    TE_CHECK_EQ(AudioEngine::GetSettings().DefaultBus, TEString("SFX"));
    TE_CHECK(AudioEngine::GetSettings().VoiceStealingPolicy == EAudioVoiceStealingPolicy::Oldest);

    // Category volume setters delegate directly to buses
    AudioEngine::SetMusicVolume(0.55f);
    AudioEngine::SetSFXVolume(0.75f);
    AudioEngine::SetVoiceVolume(0.90f);
    TE_CHECK(Abs(AudioEngine::GetBusVolume("Music") - 0.55f) < 0.001f);
    TE_CHECK(Abs(AudioEngine::GetBusVolume("SFX") - 0.75f) < 0.001f);
    TE_CHECK(Abs(AudioEngine::GetBusVolume("Voice") - 0.90f) < 0.001f);

    // Verify BusName round-trip on TEAudioClipAsset
    const TEString root = TEFileSystem::GetTempDirectory() / "te_unit_audio_bus_cue";
    if (TEFileSystem::Exists(root))
        TEFileSystem::RemoveAll(root);
    TEFileSystem::CreateDirectories(root);

    TEAudioClipAsset outCue;
    outCue.Name = "Cue_BusTest";
    outCue.SourceFilePath = "Resources/Audio/SampleTone.wav";
    outCue.BusName = "Ambience";
    outCue.Volume = 0.85f;
    outCue.Pitch = 1.1f;
    const TEString cuePath = root / "Cue_BusTest.teasset";
    TE_CHECK(TEAudioClipAsset::SaveToFile(outCue, cuePath));

    TEAudioClipAsset inCue;
    TE_CHECK(TEAudioClipAsset::LoadFromFile(inCue, cuePath));
    TE_CHECK_EQ(inCue.BusName, TEString("Ambience"));
    TE_CHECK_EQ(inCue.SourceFilePath, TEString("Resources/Audio/SampleTone.wav"));

    // Verify AudioBusAsset round-trip preserves voice cap and ducking config
    AudioBusAsset outBus;
    outBus.Name = "Bus_Voice";
    outBus.BusName = "Voice";
    outBus.ParentBusName = "Master";
    outBus.Volume = 1.0f;
    outBus.MaxConcurrentVoices = 2;
    outBus.DuckingTargetBus = "Music";
    outBus.DuckingAmount = 0.55f;
    const TEString busPath = root / "Bus_Voice.teasset";
    TE_CHECK(AudioBusAsset::SaveToFile(outBus, busPath));

    AudioBusAsset inBus;
    TE_CHECK(AudioBusAsset::LoadFromFile(inBus, busPath));
    TE_CHECK_EQ(inBus.BusName, TEString("Voice"));
    TE_CHECK_EQ(inBus.MaxConcurrentVoices, 2);
    TE_CHECK_EQ(inBus.DuckingTargetBus, TEString("Music"));
    TE_CHECK(Abs(inBus.DuckingAmount - 0.55f) < 0.001f);

    // Verify AudioSource2DComponent default effective bus & unwrapping
    AudioSource2DComponent src;
    src.BusName = "Ambience";
    TE_CHECK_EQ(src.GetEffectiveBusName(), TEString("Ambience"));
    src.BusName = "";
    TE_CHECK_EQ(src.GetEffectiveBusName(), TEString("SFX"));

    TEFileSystem::RemoveAll(root);
    AudioEngine::ClearCustomBuses();
    AudioEngine::ApplySettings(prev);
}

TE_TEST_CASE(Audio, SampleShowcase_AudioPackIntegrity)
{
    const TEString audioRoot = "Samples/SampleShowcase/TScript/Assets/Audio";
    if (!TEFileSystem::Exists(audioRoot))
    {
        TE_CHECK(TEFileSystem::Exists(audioRoot));
        return;
    }

    // Confirm no stale New* stubs remain
    const TEString stubs[] = {"NewAudioBusAsset.teasset", "NewAudioClip.teasset",
                              "NewSoundModule.teasset",   "NewSoundParamCollection.teasset",
                              "NewSoundScore.teasset",    "NewSoundSynth.teasset",
                              "NewTTSAsset.teasset"};
    for (const auto &s : stubs)
        TE_CHECK(!TEFileSystem::Exists(audioRoot / s));

    // Verify all 5 Bus assets parse cleanly
    const TEString buses[] = {"Bus_Music.teasset", "Bus_Ambience.teasset", "Bus_SFX.teasset", "Bus_UI.teasset",
                              "Bus_Voice.teasset"};
    for (const auto &bName : buses)
    {
        const TEString path = audioRoot / "Buses" / bName;
        TE_CHECK(TEFileSystem::Exists(path));
        AudioBusAsset bus;
        TE_CHECK(AudioBusAsset::LoadFromFile(bus, path));
        TE_CHECK(!bus.BusName.IsEmpty());
    }

    // Verify all AudioClip cues resolve to existing WAVs under Sources/
    const TEString cueFolders[] = {"Ambience", "BGM", "Footsteps", "SFX", "UI"};
    size_t cueCount = 0;
    for (const auto &folder : cueFolders)
    {
        TEArray<TEString> files = TEFileSystem::GetFiles(audioRoot / folder, ".teasset", false);
        for (size_t i = 0; i < files.Num(); ++i)
        {
            cueCount++;
            TEAudioClipAsset cue;
            TE_CHECK(TEAudioClipAsset::LoadFromFile(cue, files[i]));
            TE_CHECK(!cue.BusName.IsEmpty());
            const TEString resolvedWav =
                AudioEngine::ResolveAudioClipSourcePath(cue.SourceFilePath, files[i].GetParentPath());
            TE_CHECK(TEFileSystem::Exists(resolvedWav));
        }
    }
    TE_CHECK_EQ(cueCount, static_cast<size_t>(30));

    // Verify SampleShowcase ProjectSettings.ini persists [Audio] and lists startup buses (when present locally)
    const TEString iniPath = "Samples/SampleShowcase/TScript/Config/ProjectSettings.ini";
    if (TEFileSystem::Exists(iniPath))
    {
        const TEString iniText = TEFileSystem::ReadAllText(iniPath);
        TE_CHECK(iniText.Contains("[Audio]"));
        TE_CHECK(iniText.Contains("StartupBusAssets="));
        TE_CHECK(iniText.Contains("Assets/Audio/Buses/Bus_Voice.teasset"));
    }
}

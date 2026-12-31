#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "ComponentRegistry.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TESet.hpp"
#include "Reflection/TEReflection.hpp"
#include "TagComponent.hpp"
#include "TimeGUI.hpp"
#include "TransformComponent.hpp"
#include "UI/UIComponents.hpp"
#include "UI/UISystems.hpp"
#include "UIAsset.hpp"
#include "UIDPIScaler.hpp"
#include "ViewModelAsset.hpp"

struct UIAssetTabData
{
    TERef<UIAsset> Asset;
    TEVector2 PreviewResolution = TEVector2(1920.0f, 1080.0f);
    TEString NewBindingTarget = "";
    TEString NewBindingSource = "";
    int32 NewBindingOp = 0;
    TEString NewBindingFormatParam = "{0}";
    float32 NewBindingParamA = 100.0f;
    float32 NewBindingParamB = 0.0f;
    bool DraggingWidget = false;
    EntityID DragTargetNodeID = 0;
    TEVector2 DragStartOffset{0.0f, 0.0f};
    TEVector2 DragStartMouse{0.0f, 0.0f};
    TimeHUDScene PreviewHUDScene{256u};
    TimeHUDNav PreviewHUDNav;
    float32 PreviewElapsed = 0.0f;
};

static TEMap<TEString, UIAssetTabData> &GetUIAssetTabDataMap()
{
    static TEMap<TEString, UIAssetTabData> s_Tabs;
    return s_Tabs;
}

static UIAssetTabData &GetOrLoadUIAssetTabData(AssetEditorTabComponent &tab)
{
    UIAssetTabData &data = GetUIAssetTabDataMap()[tab.AssetPath];
    if (!data.Asset)
    {
        TERef<UIAsset> asset = CreateRef<UIAsset>(tab.Title.IsEmpty() ? "NewUI" : tab.Title);
        if (!tab.AssetPath.IsEmpty())
            asset->LoadFromFile(tab.AssetPath);
        asset->EnsureDefaultComponents();
        data.Asset = asset;
    }
    return data;
}

static TEString CreateUIAssetDefaultTemplate(const TEString &name)
{
    TEString s;
    s += "// ============================================================================\n";
    s += "// TimeEngine Pure-ECS UI Asset - " + name + "\n";
    s += "// Works standalone (TScript), with ViewModelAsset bindings, or both together.\n";
    s += "// ============================================================================\n\n";
    s += "on_ready() {\n";
    s += "}\n\n";
    s += "on_update(dt) {\n";
    s += "}\n\n";
    s += "on_button_click(action) {\n";
    s += "}\n";
    return s;
}

static EntityID AddPalettePreset(UIAsset &asset, DualViewTabState &state, AssetEditorTabComponent &tab,
                                 EntityID parentNodeId, const TEString &presetId)
{
    AssetComponentContainer &container = asset.GetComponentContainer();
    container.EnsureInitialized("UIRoot");
    EntityManager *em = container.GetEntityManager();
    if (!em)
        return 0;

    const EntityID parent = (parentNodeId != 0 && container.FindNode(parentNodeId)) ? parentNodeId : container.GetRootID();
    const EntityID id = container.CreateChildNode(presetId, parent);
    auto *rc = em->AddComponent<HUDRectComponent>(id);
    if (!rc)
        return id;
    rc->ZOrder = static_cast<int32>(container.GetNodes().Num());

    if (presetId == "Text")
    {
        rc->Size = {220.0f, 32.0f};
        auto *txt = em->AddComponent<HUDTextComponent>(id);
        txt->Text = "Label Text";
        txt->FontSize = 18.0f;
        state.SelectedComponentClass = "HUDTextComponent";
    }
    else if (presetId == "Image")
    {
        rc->Size = {180.0f, 120.0f};
        auto *img = em->AddComponent<HUDImageComponent>(id);
        img->Tint = TEColor(0.20f, 0.28f, 0.42f, 0.90f);
        img->Rounding = 6.0f;
        state.SelectedComponentClass = "HUDImageComponent";
    }
    else if (presetId == "Border")
    {
        rc->Size = {260.0f, 160.0f};
        auto *img = em->AddComponent<HUDImageComponent>(id);
        img->Tint = TEColor(0.08f, 0.11f, 0.17f, 0.88f);
        img->BorderColor = TEColor(0.32f, 0.56f, 0.92f, 0.72f);
        img->BorderWidth = 1.5f;
        img->Rounding = 8.0f;
        state.SelectedComponentClass = "HUDImageComponent";
    }
    else if (presetId == "Button")
    {
        rc->Size = {160.0f, 40.0f};
        auto *btn = em->AddComponent<HUDButtonComponent>(id);
        btn->Label = "Button";
        em->AddComponent<HUDNavComponent>(id);
        state.SelectedComponentClass = "HUDButtonComponent";
    }
    else if (presetId == "ToggleSwitch")
    {
        rc->Size = {120.0f, 34.0f};
        auto *btn = em->AddComponent<HUDButtonComponent>(id);
        btn->Label = "Toggle";
        btn->ToggleMode = true;
        em->AddComponent<HUDNavComponent>(id);
        state.SelectedComponentClass = "HUDButtonComponent";
    }
    else if (presetId == "ProgressBar")
    {
        rc->Size = {240.0f, 18.0f};
        auto *g = em->AddComponent<HUDGaugeComponent>(id);
        g->Kind = EUIGaugeKind::LinearBar;
        g->Value = 0.72f;
        state.SelectedComponentClass = "HUDGaugeComponent";
    }
    else if (presetId == "RadialGauge")
    {
        rc->Size = {96.0f, 96.0f};
        auto *g = em->AddComponent<HUDGaugeComponent>(id);
        g->Kind = EUIGaugeKind::Ring;
        g->Value = 0.65f;
        state.SelectedComponentClass = "HUDGaugeComponent";
    }
    else if (presetId == "Canvas")
    {
        rc->AnchorMin = {0.0f, 0.0f};
        rc->AnchorMax = {1.0f, 1.0f};
        em->AddComponent<HUDCanvasComponent>(id);
        state.SelectedComponentClass = "HUDCanvasComponent";
    }
    else if (presetId == "HorizontalBox" || presetId == "VerticalBox" || presetId == "Grid" || presetId == "Overlay")
    {
        rc->Size = {320.0f, 180.0f};
        auto *grp = em->AddComponent<HUDLayoutGroupComponent>(id);
        if (presetId == "HorizontalBox")
            grp->Mode = EUILayoutMode::Horizontal;
        else if (presetId == "VerticalBox")
            grp->Mode = EUILayoutMode::Vertical;
        else if (presetId == "Grid")
            grp->Mode = EUILayoutMode::Grid;
        else
            grp->Mode = EUILayoutMode::Overlay;
        grp->Spacing = 8.0f;
        grp->ContentPadding = {8.0f, 8.0f, 8.0f, 8.0f};
        state.SelectedComponentClass = "HUDLayoutGroupComponent";
    }
    else if (presetId == "SubWidget")
    {
        rc->Size = {200.0f, 64.0f};
        em->AddComponent<HUDSubWidgetComponent>(id);
        state.SelectedComponentClass = "HUDSubWidgetComponent";
    }

    state.SelectedNodeID = id;
    state.CollapsedECSNodes.Remove(parent);
    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    return id;
}

static void DrawAnchorPresetGrid(AssetEditorTabComponent &tab, DualViewTabState &state, UIAsset &asset)
{
    AssetComponentContainer &container = asset.GetComponentContainer();
    EntityManager *em = container.GetEntityManager();
    if (!em || state.SelectedNodeID == 0)
        return;
    auto *rc = em->GetComponent<HUDRectComponent>(state.SelectedNodeID);
    if (!rc)
        return;

    struct PresetDef
    {
        const char *Label;
        TEVector2 Min;
        TEVector2 Max;
        TEVector2 Pivot;
    };
    static const PresetDef kPresets[] = {
        {"TL", {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}},
        {"TC", {0.5f, 0.0f}, {0.5f, 0.0f}, {0.5f, 0.0f}},
        {"TR", {1.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.0f}},
        {"ML", {0.0f, 0.5f}, {0.0f, 0.5f}, {0.0f, 0.5f}},
        {"C", {0.5f, 0.5f}, {0.5f, 0.5f}, {0.5f, 0.5f}},
        {"MR", {1.0f, 0.5f}, {1.0f, 0.5f}, {1.0f, 0.5f}},
        {"BL", {0.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 1.0f}},
        {"BC", {0.5f, 1.0f}, {0.5f, 1.0f}, {0.5f, 1.0f}},
        {"BR", {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f}},
        {"Fill", {0.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}},
        {"HStr", {0.0f, 0.5f}, {1.0f, 0.5f}, {0.0f, 0.5f}},
        {"VStr", {0.5f, 0.0f}, {0.5f, 1.0f}, {0.5f, 0.0f}},
    };

    TimeGUI::TextMuted("Anchors");
    for (int row = 0; row < 4; ++row)
    {
        TimeGUI::BeginRow(3.0f);
        for (int col = 0; col < 3; ++col)
        {
            const PresetDef &p = kPresets[row * 3 + col];
            const bool active = (rc->AnchorMin.x == p.Min.x && rc->AnchorMin.y == p.Min.y &&
                                 rc->AnchorMax.x == p.Max.x && rc->AnchorMax.y == p.Max.y);
            const TEString btnLabel = TEString(p.Label) + "##Anc_" + TEString::FromInt(row * 3 + col);
            const bool clicked =
                active ? EditorUtils::PrimaryButton(btnLabel, TEVector2(42.0f, 20.0f))
                       : TimeGUI::Button(btnLabel, TEVector2(42.0f, 20.0f));
            if (clicked)
            {
                rc->AnchorMin = p.Min;
                rc->AnchorMax = p.Max;
                rc->Pivot = p.Pivot;
                rc->Offset = {0.0f, 0.0f};
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        TimeGUI::EndRow();
    }
    TimeGUI::Separator();
}

static AssetEditorDescriptorComponent BuildUIAssetEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "UIAsset";
    cfg.Category = "UI";
    cfg.Description = "Pure-ECS UI layout and widget asset";
    cfg.IconKey = "Assets/2D/UIAssetIcon";
    cfg.ReflectedClassName = "UIAsset";
    cfg.UsesMultiPaneLayout = true;
    cfg.UsesECSTree = true;
    cfg.AllowNestedECSNodes = true;
    cfg.HasPreview = true;

    cfg.CreateDefaultTemplateFn = &CreateUIAssetDefaultTemplate;
    cfg.GetClassDefaultsDataFn = [](AssetEditorTabComponent &tab) -> void *
    { return GetOrLoadUIAssetTabData(tab).Asset.get(); };
    cfg.GetAssetComponentContainerFn = [](AssetEditorTabComponent &tab) -> AssetComponentContainer *
    {
        auto asset = GetOrLoadUIAssetTabData(tab).Asset;
        return asset ? &asset->GetComponentContainer() : nullptr;
    };
    cfg.IsComponentAllowedInHierarchyFn = [](const ComponentMetadata &meta)
    { return meta.Category == "UI" || meta.Category == "UI & HUD"; };
    cfg.OnDrawAddNodeMenuFn = [](AssetEditorTabComponent &tab, DualViewTabState &state, EntityID parentNodeId)
    {
        UIAssetTabData &data = GetOrLoadUIAssetTabData(tab);
        if (!data.Asset)
            return;

        if (TimeGUI::BeginMenu("Common"))
        {
            if (TimeGUI::MenuItem("Text"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "Text");
            if (TimeGUI::MenuItem("Image"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "Image");
            if (TimeGUI::MenuItem("Button"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "Button");
            if (TimeGUI::MenuItem("Border"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "Border");
            TimeGUI::EndMenu();
        }
        if (TimeGUI::BeginMenu("Panel"))
        {
            if (TimeGUI::MenuItem("Canvas"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "Canvas");
            if (TimeGUI::MenuItem("Horizontal Box"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "HorizontalBox");
            if (TimeGUI::MenuItem("Vertical Box"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "VerticalBox");
            if (TimeGUI::MenuItem("Grid"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "Grid");
            if (TimeGUI::MenuItem("Overlay"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "Overlay");
            TimeGUI::EndMenu();
        }
        if (TimeGUI::BeginMenu("Display"))
        {
            if (TimeGUI::MenuItem("Progress Bar"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "ProgressBar");
            if (TimeGUI::MenuItem("Radial Gauge"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "RadialGauge");
            TimeGUI::EndMenu();
        }
        if (TimeGUI::BeginMenu("Input"))
        {
            if (TimeGUI::MenuItem("Toggle Switch"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "ToggleSwitch");
            TimeGUI::EndMenu();
        }
        if (TimeGUI::BeginMenu("User Created"))
        {
            if (TimeGUI::MenuItem("Sub-Widget"))
                AddPalettePreset(*data.Asset, state, tab, parentNodeId, "SubWidget");
            TimeGUI::EndMenu();
        }
    };
    cfg.LoadSourceFn = [](AssetEditorTabComponent &tab, TEString &outSource) -> bool
    {
        auto asset = GetOrLoadUIAssetTabData(tab).Asset;
        if (asset && !asset->GetTScriptSource().IsEmpty())
        {
            outSource = asset->GetTScriptSource();
            return true;
        }
        outSource = CreateUIAssetDefaultTemplate(tab.Title.IsEmpty() ? "NewUI" : tab.Title);
        return true;
    };
    cfg.SaveSourceFn = [](AssetEditorTabComponent &tab, const TEString &source) -> bool
    {
        auto asset = GetOrLoadUIAssetTabData(tab).Asset;
        if (!asset)
            return false;
        asset->SetTScriptSource(source);
        if (!tab.AssetPath.IsEmpty())
            return asset->SaveToFile(tab.AssetPath);
        return true;
    };

    cfg.OnDrawMiddleBottomFn = [](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        TEVector2 avail = TimeGUI::GetAvailableRegion();
        float32 leftW = avail.x * 0.44f;
        if (leftW < 140.0f)
            leftW = avail.x * 0.5f;

        TimeGUI::BeginRow(6.0f);
        TimeGUI::BeginPanel("##UIAssetOutputLog", TEVector2(leftW, 0.0f), false);
        DualViewTrait::DrawOutputLog(tab, state);
        TimeGUI::EndPanel();

        TimeGUI::BeginPanel("##UIAssetViewModelBindings", TEVector2(0.0f, 0.0f), false);
        TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "ViewModel Bindings");
        TimeGUI::Separator();

        UIAssetTabData &data = GetOrLoadUIAssetTabData(tab);
        TERef<UIAsset> asset = data.Asset;
        if (asset)
        {
            auto &attachedVMs = asset->GetAttachedViewModelsMutable();
            TimeGUI::BeginRow(6.0f);
            if (TimeGUI::Button("+ ViewModel##PickVM"))
                TimeGUI::OpenPopup("UIAssetAddVMPopup");
            TimeGUI::EndRow();

            if (TimeGUI::BeginPopup("UIAssetAddVMPopup"))
            {
                const auto vmAssets = AssetRegistry::GetAssetsByType("ViewModelAsset");
                TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "ViewModel Assets");
                if (vmAssets.IsEmpty())
                    TimeGUI::TextMuted("  (no ViewModelAsset files)");
                for (size_t i = 0; i < vmAssets.Num(); ++i)
                {
                    const TEString vmPath = vmAssets[i].Value;
                    const TEString vmName = vmPath.GetStem();
                    if (TimeGUI::Selectable(vmName.c_str()))
                    {
                        UIAssetViewModelRef vmRef;
                        vmRef.Alias = vmName;
                        vmRef.PathOrType = vmPath;
                        vmRef.bIsAsset = true;
                        attachedVMs.Add(vmRef);
                        if (asset->GetDefaultViewModelType().IsEmpty())
                            asset->SetDefaultViewModelType(vmName);
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                TimeGUI::Separator();
                TimeGUI::TextColored(TEColor(0.75f, 0.80f, 0.90f, 1.0f), "ECS Components");
                const auto &allMeta = ComponentRegistry::Get().GetComponents();
                for (const auto &pair : allMeta)
                {
                    const ComponentMetadata &meta = pair.second;
                    if (meta.IsInternal || meta.ClassName == "TransformComponent" || meta.ClassName == "TagComponent")
                        continue;
                    if (!TEReflectionRegistry::Get().FindClass(meta.ClassName))
                        continue;
                    if (TimeGUI::Selectable(meta.ClassName.c_str()))
                    {
                        UIAssetViewModelRef vmRef;
                        vmRef.Alias = meta.ClassName;
                        vmRef.PathOrType = meta.ClassName;
                        vmRef.bIsAsset = false;
                        attachedVMs.Add(vmRef);
                        if (asset->GetDefaultViewModelType().IsEmpty())
                            asset->SetDefaultViewModelType(meta.ClassName);
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                TimeGUI::EndPopup();
            }

            if (attachedVMs.IsEmpty())
            {
                TimeGUI::TextMuted("No ViewModels attached.");
                TimeGUI::EndPanel();
                TimeGUI::EndRow();
                return;
            }

            int32 rmVmIdx = -1;
            for (size_t i = 0; i < attachedVMs.Num(); ++i)
            {
                TimeGUI::PushID(static_cast<int32>(i) + 8800);
                TimeGUI::BeginRow(6.0f);
                TimeGUI::Text(attachedVMs[i].Alias + (attachedVMs[i].bIsAsset ? " [VM]" : " [ECS]"));
                if (TimeGUI::Button("x##RmVM"))
                    rmVmIdx = static_cast<int32>(i);
                TimeGUI::EndRow();
                TimeGUI::PopID();
            }
            if (rmVmIdx >= 0)
            {
                attachedVMs.RemoveAt(static_cast<size_t>(rmVmIdx));
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }

            TimeGUI::Separator();

            // Target options: strictly HUD* components on the selected node
            TEArray<TEString> targetOptions;
            AssetComponentContainer &container = asset->GetComponentContainer();
            if (EntityManager *em = container.GetEntityManager())
            {
                const EntityID targetNode =
                    (state.SelectedNodeID != 0 && container.FindNode(state.SelectedNodeID)) ? state.SelectedNodeID
                                                                                           : container.GetRootID();
                if (targetNode != 0)
                {
                    TEArray<ComponentID> compIDs;
                    em->GetAllComponentIDs(targetNode, compIDs);
                    auto &compReg = ComponentRegistry::Get();
                    for (size_t ci = 0; ci < compIDs.Num(); ++ci)
                    {
                        const ComponentMetadata *meta = compReg.GetMetadataByID(compIDs[ci]);
                        if (!meta || !meta->ClassName.StartsWith("HUD"))
                            continue;
                        if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(meta->ClassName))
                        {
                            const auto &props = cls->GetProperties();
                            for (size_t pi = 0; pi < props.Num(); ++pi)
                                targetOptions.Add(meta->ClassName + "." + props[pi].GetName());
                        }
                    }
                }
            }

            // Source options populated directly from attached ViewModelAssets and ECS components
            TEArray<TEString> sourceOptions;
            for (size_t i = 0; i < attachedVMs.Num(); ++i)
            {
                const auto &vmr = attachedVMs[i];
                if (vmr.bIsAsset)
                {
                    ViewModelAsset vmAsset;
                    if (vmAsset.LoadFromFile(vmr.PathOrType))
                    {
                        const auto &fields = vmAsset.GetFields();
                        for (size_t fi = 0; fi < fields.Num(); ++fi)
                            sourceOptions.Add(vmr.Alias + "." + fields[fi].Name);
                    }
                }
                else if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(vmr.PathOrType))
                {
                    const auto &props = cls->GetProperties();
                    for (size_t pi = 0; pi < props.Num(); ++pi)
                        sourceOptions.Add(vmr.Alias + "." + props[pi].GetName());
                }
            }

            if (data.NewBindingTarget.IsEmpty() && !targetOptions.IsEmpty())
                data.NewBindingTarget = targetOptions[0];
            if (data.NewBindingSource.IsEmpty() && !sourceOptions.IsEmpty())
                data.NewBindingSource = sourceOptions[0];

            TEString targetPreview = data.NewBindingTarget.IsEmpty() ? "Select HUD prop..." : data.NewBindingTarget;
            if (TimeGUI::BeginCombo("##BindTargetCombo", targetPreview.c_str(), TimeGUIDimension::Grow()))
            {
                for (size_t i = 0; i < targetOptions.Num(); ++i)
                {
                    if (TimeGUI::Selectable(targetOptions[i].c_str(), data.NewBindingTarget == targetOptions[i]))
                        data.NewBindingTarget = targetOptions[i];
                }
                TimeGUI::EndCombo();
            }

            TimeGUI::BeginRow(4.0f);
            static const char *kOpNames[] = {"Direct",    "ToText", "FormatText",  "InvertBool", "BoolToVisible",
                                             "Normalize", "Negate", "ScaleOffset", "Clamp"};
            const char *opPreview =
                (data.NewBindingOp >= 0 && data.NewBindingOp < 9) ? kOpNames[data.NewBindingOp] : "Direct";
            if (TimeGUI::BeginCombo("##BindOpCombo", opPreview, TimeGUIDimension::Px(84.0f)))
            {
                for (int32 oi = 0; oi < 9; ++oi)
                {
                    if (TimeGUI::Selectable(kOpNames[oi], data.NewBindingOp == oi))
                        data.NewBindingOp = oi;
                }
                TimeGUI::EndCombo();
            }

            const TEString srcPreview = data.NewBindingSource.IsEmpty() ? "VM.Field..." : data.NewBindingSource;
            if (TimeGUI::BeginCombo("##BindSourceCombo", srcPreview.c_str(), TimeGUIDimension::Grow()))
            {
                for (size_t i = 0; i < sourceOptions.Num(); ++i)
                {
                    if (TimeGUI::Selectable(sourceOptions[i].c_str(), data.NewBindingSource == sourceOptions[i]))
                        data.NewBindingSource = sourceOptions[i];
                }
                TimeGUI::EndCombo();
            }

            if (TimeGUI::Button("+##AddUIBind", TEVector2(24.0f, 24.0f)) && !data.NewBindingTarget.IsEmpty() &&
                !data.NewBindingSource.IsEmpty())
            {
                UIBindingEntry entry;
                entry.TargetProperty = data.NewBindingTarget;
                entry.SourceField = data.NewBindingSource;
                entry.Op = static_cast<EUIBindingOp>(data.NewBindingOp);
                entry.FormatParam = data.NewBindingFormatParam;
                entry.ParamA = data.NewBindingParamA;
                entry.ParamB = data.NewBindingParamB;
                asset->AddBinding(entry);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
            TimeGUI::EndRow();

            EUIBindingOp selectedOp = static_cast<EUIBindingOp>(data.NewBindingOp);
            if (selectedOp == EUIBindingOp::FormatText)
                TimeGUI::InputText("##BindFmt", data.NewBindingFormatParam, "Format (e.g. {0} HP)");
            else if (selectedOp == EUIBindingOp::Normalize)
                TimeGUI::DragFloat("Divisor##BindNorm", &data.NewBindingParamA, 1.0f, 0.001f, 100000.0f);
            else if (selectedOp == EUIBindingOp::ScaleOffset || selectedOp == EUIBindingOp::Clamp)
            {
                TimeGUI::BeginRow(6.0f);
                TimeGUI::DragFloat("A##BindA", &data.NewBindingParamA, 0.1f, -10000.0f, 10000.0f);
                TimeGUI::DragFloat("B##BindB", &data.NewBindingParamB, 0.1f, -10000.0f, 10000.0f);
                TimeGUI::EndRow();
            }

            auto &bindings = asset->GetBindingsMutable();
            int32 removeIdx = -1;
            for (size_t i = 0; i < bindings.Num(); ++i)
            {
                TimeGUI::PushID(static_cast<int32>(i) + 9100);
                TimeGUI::BeginRow(6.0f);
                TimeGUI::Text(TEString::Format("%s <- [%s] <- %s", bindings[i].TargetProperty.c_str(),
                                               UIBindingOpToString(bindings[i].Op), bindings[i].SourceField.c_str()));
                if (TimeGUI::Button("x##RmBind"))
                    removeIdx = static_cast<int32>(i);
                TimeGUI::EndRow();
                TimeGUI::PopID();
            }
            if (removeIdx >= 0)
            {
                bindings.RemoveAt(static_cast<size_t>(removeIdx));
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        TimeGUI::EndPanel();
        TimeGUI::EndRow();
    };

    cfg.OnDrawPreviewFn = [](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        UIAssetTabData &data = GetOrLoadUIAssetTabData(tab);
        TERef<UIAsset> asset = data.Asset;
        data.PreviewElapsed += TimeGUI::GetDeltaTime();
        UIDPIScaleSettings dpiSettings = asset ? asset->GetDPIScaleSettings() : UIDPIScaleSettings{};

        TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "UI Designer Preview");
        TimeGUI::BeginRow(6.0f);
        if (TimeGUI::Button("1080p"))
            data.PreviewResolution = TEVector2(1920.0f, 1080.0f);
        if (TimeGUI::Button("720p"))
            data.PreviewResolution = TEVector2(1280.0f, 720.0f);
        if (TimeGUI::Button("9:16"))
            data.PreviewResolution = TEVector2(1080.0f, 1920.0f);
        if (TimeGUI::Button("4K"))
            data.PreviewResolution = TEVector2(3840.0f, 2160.0f);

        float32 dpiScale = UIDPIScaler::ComputeScale(data.PreviewResolution.x, data.PreviewResolution.y, dpiSettings);
        const float32 safeDpi = (dpiScale > 0.01f) ? dpiScale : 1.0f;
        TimeGUI::TextMuted(
            TEString::Format("%.0fx%.0f | %.2fx", data.PreviewResolution.x, data.PreviewResolution.y, safeDpi));
        TimeGUI::EndRow();

        TEVector2 avail = TimeGUI::GetAvailableRegion();
        const float32 boxW = Max(120.0f, avail.x);
        const float32 boxH = Max(140.0f, avail.y - 4.0f);
        TimeGUI::InvisibleButton("##UIScreenCanvasPreview", TEVector2(boxW, boxH));
        const bool previewHovered = TimeGUI::IsItemHovered();
        const TEVector4 boxRect = TimeGUI::GetItemRect();
        const TEVector2 boxMin(boxRect.x, boxRect.y);
        const TEVector2 boxMax(boxRect.x + boxW, boxRect.y + boxH);

        TimeGUIDrawList dl = TimeGUI::GetDrawList();
        dl.PushClipRect(boxMin, boxMax);
        dl.AddRectFilled(boxMin, boxMax, TEColor(0.03f, 0.03f, 0.04f, 1.0f), 4.0f);

        const float32 pad = 12.0f;
        const float32 innerW = Max(40.0f, boxW - pad * 2.0f);
        const float32 innerH = Max(40.0f, boxH - pad * 2.0f);
        const float32 targetAspect = data.PreviewResolution.x / Max(1.0f, data.PreviewResolution.y);
        float32 canvasW = innerW;
        float32 canvasH = canvasW / targetAspect;
        if (canvasH > innerH)
        {
            canvasH = innerH;
            canvasW = canvasH * targetAspect;
        }
        const TEVector2 cMin(boxMin.x + (boxW - canvasW) * 0.5f, boxMin.y + (boxH - canvasH) * 0.5f);
        const TEVector2 cMax(cMin.x + canvasW, cMin.y + canvasH);
        const float32 fitScale = canvasW / Max(1.0f, data.PreviewResolution.x);

        dl.AddRectFilled(cMin, cMax, TEColor(0.07f, 0.08f, 0.11f, 1.0f), 2.0f);
        dl.AddRect(cMin, cMax, TEColor(0.28f, 0.45f, 0.68f, 0.90f), 2.0f, 1.4f);

        // Action-safe (90%) & title-safe (80%) guides
        auto drawDashedRect = [&](float32 insetFrac, const TEColor &col)
        {
            const float32 ix = canvasW * insetFrac;
            const float32 iy = canvasH * insetFrac;
            const TEVector2 a(cMin.x + ix, cMin.y + iy);
            const TEVector2 b(cMax.x - ix, cMax.y - iy);
            for (float32 x = a.x; x < b.x; x += 9.0f)
            {
                const float32 x2 = Min(b.x, x + 5.0f);
                dl.AddLine({x, a.y}, {x2, a.y}, col, 1.0f);
                dl.AddLine({x, b.y}, {x2, b.y}, col, 1.0f);
            }
            for (float32 y = a.y; y < b.y; y += 9.0f)
            {
                const float32 y2 = Min(b.y, y + 5.0f);
                dl.AddLine({a.x, y}, {a.x, y2}, col, 1.0f);
                dl.AddLine({b.x, y}, {b.x, y2}, col, 1.0f);
            }
        };
        drawDashedRect(0.05f, TEColor(0.35f, 0.65f, 0.90f, 0.30f));
        drawDashedRect(0.10f, TEColor(0.90f, 0.72f, 0.30f, 0.24f));

        EntityManager *em = asset ? asset->GetComponentContainer().GetEntityManager() : nullptr;
        const auto &nodes = asset ? asset->GetComponentContainer().GetNodes() : TEArray<AssetNodeEntry>{};
        if (!em || nodes.Num() <= 1)
        {
            const TEString emptyMsg = "Add a widget via + Widget in Hierarchy";
            const TEVector2 ts = TimeGUI::CalcTextSize(emptyMsg);
            dl.AddText({cMin.x + (canvasW - ts.x) * 0.5f, cMin.y + (canvasH - ts.y) * 0.5f}, emptyMsg,
                       TEColor(0.55f, 0.60f, 0.68f, 0.85f));
        }
        else
        {
            const UIRect virtualViewport{cMin.x, cMin.y, canvasW, canvasH};
            const EntityID rootId = asset->GetComponentContainer().GetRootID();
            auto *rootCanvas = em->GetComponent<HUDCanvasComponent>(rootId);
            TEVector2 savedRefSize = data.PreviewResolution;
            EUIDPIScaleRule savedRule = asset->m_DPIScaleRule;
            bool savedVis = true;
            bool savedAct = true;
            if (rootCanvas)
            {
                savedRefSize = rootCanvas->ReferenceSize;
                savedRule = rootCanvas->ScaleRule;
                savedVis = rootCanvas->Visible;
                savedAct = rootCanvas->Active;
                rootCanvas->ReferenceSize = data.PreviewResolution;
                rootCanvas->ScaleRule = asset->m_DPIScaleRule;
                rootCanvas->Visible = true;
                rootCanvas->Active = true;
            }

            // Compute pure-ECS layout and render non-interactively straight into the preview well
            UILayoutSystem::Update(*em, virtualViewport);
            UIRenderSystem::Render(*em, virtualViewport, data.PreviewHUDScene, data.PreviewHUDNav, data.PreviewElapsed,
                                   false);

            // Render a visual stub/label for embedded HUDSubWidgetComponent nodes without mutating asset CDO
            for (size_t i = 0; i < nodes.Num(); ++i)
            {
                if (!nodes[i].Visible)
                    continue;
                auto *sub = em->GetComponent<HUDSubWidgetComponent>(nodes[i].ID);
                if (!sub || sub->SubWidgetAssetPath.IsEmpty())
                    continue;
                auto *src = em->GetComponent<HUDRectComponent>(nodes[i].ID);
                if (!src)
                    continue;
                const UIRect &sr = src->ScreenRect;
                dl.AddRectFilled({sr.X, sr.Y}, {sr.X + sr.W, sr.Y + sr.H}, TEColor(0.14f, 0.22f, 0.34f, 0.60f), 4.0f);
                dl.AddRect({sr.X, sr.Y}, {sr.X + sr.W, sr.Y + sr.H}, TEColor(0.42f, 0.72f, 1.0f, 0.75f), 4.0f, 1.0f);
                dl.AddText({sr.X + 6.0f, sr.Y + 4.0f}, sub->SubWidgetAssetPath.GetStem(),
                           TEColor(0.82f, 0.90f, 1.0f, 0.92f));
            }

            if (rootCanvas)
            {
                rootCanvas->ReferenceSize = savedRefSize;
                rootCanvas->ScaleRule = savedRule;
                rootCanvas->Visible = savedVis;
                rootCanvas->Active = savedAct;
            }

            // Interactive click-to-select + drag-to-move HUDRectComponent::Offset
            const TEVector2 mouse = TimeGUI::GetMousePos();
            if (previewHovered && TimeGUI::IsMouseClicked(0))
            {
                EntityID bestHit = 0;
                int32 bestZ = -1000000;
                for (size_t i = 0; i < nodes.Num(); ++i)
                {
                    if (!nodes[i].Visible || nodes[i].ID == asset->GetComponentContainer().GetRootID())
                        continue;
                    if (auto *rc = em->GetComponent<HUDRectComponent>(nodes[i].ID))
                    {
                        if (rc->ScreenRect.Contains(mouse) && rc->ZOrder >= bestZ)
                        {
                            bestZ = rc->ZOrder;
                            bestHit = nodes[i].ID;
                        }
                    }
                }
                if (bestHit != 0)
                {
                    state.SelectedNodeID = bestHit;
                    state.SelectedComponentClass = "HUDRectComponent";
                    if (auto *rc = em->GetComponent<HUDRectComponent>(bestHit))
                    {
                        data.DraggingWidget = true;
                        data.DragTargetNodeID = bestHit;
                        data.DragStartOffset = rc->Offset;
                        data.DragStartMouse = mouse;
                    }
                }
            }

            if (data.DraggingWidget)
            {
                if (TimeGUI::IsMouseDown(0) && data.DragTargetNodeID != 0)
                {
                    if (auto *rc = em->GetComponent<HUDRectComponent>(data.DragTargetNodeID))
                    {
                        const float32 invScale = 1.0f / Max(0.01f, fitScale * safeDpi);
                        rc->Offset.x = data.DragStartOffset.x + (mouse.x - data.DragStartMouse.x) * invScale;
                        rc->Offset.y = data.DragStartOffset.y + (mouse.y - data.DragStartMouse.y) * invScale;
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                else
                {
                    data.DraggingWidget = false;
                    data.DragTargetNodeID = 0;
                }
            }

            // UE5-style cyan selection frame + anchor pin flower on SelectedNodeID
            if (state.SelectedNodeID != 0 && state.SelectedNodeID != asset->GetComponentContainer().GetRootID())
            {
                if (auto *selRC = em->GetComponent<HUDRectComponent>(state.SelectedNodeID))
                {
                    const UIRect &sr = selRC->ScreenRect;
                    const TEColor selCol(0.22f, 0.85f, 1.0f, 0.95f);
                    dl.AddRect({sr.X, sr.Y}, {sr.X + sr.W, sr.Y + sr.H}, selCol, 0.0f, 1.5f);

                    UIRect parentRect = virtualViewport;
                    if (auto *tc = em->GetComponent<TransformComponent>(state.SelectedNodeID);
                        tc && tc->Parent != 0)
                    {
                        if (auto *prc = em->GetComponent<HUDRectComponent>(tc->Parent))
                            parentRect = prc->ScreenRect;
                    }
                    const float32 ax = parentRect.X + selRC->AnchorMin.x * parentRect.W;
                    const float32 ay = parentRect.Y + selRC->AnchorMin.y * parentRect.H;
                    const float32 bx = parentRect.X + selRC->AnchorMax.x * parentRect.W;
                    const float32 by = parentRect.Y + selRC->AnchorMax.y * parentRect.H;
                    const TEColor ancCol(1.0f, 0.85f, 0.30f, 0.90f);
                    dl.AddLine({ax - 6.0f, ay}, {ax + 6.0f, ay}, ancCol, 1.5f);
                    dl.AddLine({ax, ay - 6.0f}, {ax, ay + 6.0f}, ancCol, 1.5f);
                    if (Abs(bx - ax) > 1.0f || Abs(by - ay) > 1.0f)
                        dl.AddRect({ax, ay}, {bx, by}, TEColor(1.0f, 0.85f, 0.30f, 0.40f), 0.0f, 1.0f);
                }
            }
        }

        const TEString badge =
            TEString::Format("%.0fx%.0f  |  DPI %.2fx", data.PreviewResolution.x, data.PreviewResolution.y, safeDpi);
        dl.AddText({cMin.x + 6.0f, cMax.y - 18.0f}, badge, TEColor(0.65f, 0.72f, 0.82f, 0.85f));
        dl.PopClipRect();
    };

    cfg.OnDrawInspectorFn = [cfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        UIAssetTabData &data = GetOrLoadUIAssetTabData(tab);
        if (data.Asset && state.SelectedNodeID != 0 &&
            state.SelectedNodeID != data.Asset->GetComponentContainer().GetRootID())
        {
            DrawAnchorPresetGrid(tab, state, *data.Asset);
        }
        if (!state.SelectedComponentClass.IsEmpty())
            DualViewTrait::DrawSelectedComponentInspector(tab, state, cfg);
        else
            DualViewTrait::DrawClassDefaults(tab, state, cfg);
    };

    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/UIAssetIcon", min, max); };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetUIAssetTabDataMap().Remove(assetPath);
    };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(UIAsset, BuildUIAssetEditorDesc)

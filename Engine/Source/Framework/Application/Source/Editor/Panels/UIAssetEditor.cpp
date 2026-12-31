#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "ComponentRegistry.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Reflection/TEReflection.hpp"
#include "TimeGUI.hpp"
#include "UI/UIComponents.hpp"
#include "UIAsset.hpp"
#include "UIDPIScaler.hpp"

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
    s += "// TimeEngine UI Asset - " + name + "\n";
    s += "// Build responsive HUDs and menus using ECS UI Components + ViewModel bindings.\n";
    s += "// ============================================================================\n\n";
    s += "on_ready() {\n";
    s += "    // Initialize HUD layout and bind ViewModel properties\n";
    s += "}\n\n";
    s += "on_update(dt) {\n";
    s += "    // Update HUD bars, counters, and reactive UI state\n";
    s += "}\n";
    return s;
}

static AssetEditorDescriptorComponent BuildUIAssetEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "UIAsset";
    cfg.Category = "UI";
    cfg.Description = "ECS-driven UI layout and widget asset";
    cfg.IconKey = "Assets/UI/UIAssetIcon";
    cfg.ReflectedClassName = "UIAsset";
    cfg.UsesMultiPaneLayout = true;
    cfg.UsesECSTree = true;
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
            TimeGUI::TextMuted("ViewModels:");
            if (TimeGUI::Button("+ ViewModel##PickVM"))
                TimeGUI::OpenPopup("UIAssetAddVMPopup");
            TimeGUI::EndRow();
            if (TimeGUI::BeginPopup("UIAssetAddVMPopup"))
            {
                const auto &allMeta = ComponentRegistry::Get().GetComponents();
                if (allMeta.IsEmpty())
                    TimeGUI::TextMuted("No registered ECS components.");
                for (const auto &pair : allMeta)
                {
                    const TEString &compName = pair.second.ClassName;
                    if (compName.IsEmpty() || !TEReflectionRegistry::Get().FindClass(compName))
                        continue;
                    if (TimeGUI::Selectable(compName.c_str()))
                    {
                        UIAssetViewModelRef vmRef;
                        vmRef.Alias = compName;
                        vmRef.PathOrType = compName;
                        vmRef.bIsAsset = false;
                        attachedVMs.Add(vmRef);
                        if (asset->GetDefaultViewModelType().IsEmpty())
                            asset->SetDefaultViewModelType(compName);
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                TimeGUI::EndPopup();
            }

            int32 rmVmIdx = -1;
            for (size_t i = 0; i < attachedVMs.Num(); ++i)
            {
                TimeGUI::PushID(static_cast<int32>(i) + 8800);
                TimeGUI::BeginRow(6.0f);
                TimeGUI::Text(
                    TEString::Format("%s (%s)", attachedVMs[i].Alias.c_str(), attachedVMs[i].PathOrType.c_str()));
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

            TEArray<TEString> targetOptions;
            AssetComponentContainer &container = asset->GetComponentContainer();
            if (EntityManager *em = container.GetEntityManager())
            {
                EntityID rootId = container.GetRootID();
                if (rootId != 0)
                {
                    TEArray<ComponentID> compIDs;
                    em->GetAllComponentIDs(rootId, compIDs);
                    auto &compReg = ComponentRegistry::Get();
                    for (size_t ci = 0; ci < compIDs.Num(); ++ci)
                    {
                        const ComponentMetadata *meta = compReg.GetMetadataByID(compIDs[ci]);
                        if (!meta)
                            continue;
                        const TEString &compName = meta->ClassName;
                        if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(compName))
                        {
                            const auto &props = cls->GetProperties();
                            for (size_t pi = 0; pi < props.Num(); ++pi)
                                targetOptions.Add(compName + "." + props[pi].GetName());
                        }
                    }
                }
            }

            if (data.NewBindingTarget.IsEmpty() && !targetOptions.IsEmpty())
                data.NewBindingTarget = targetOptions[0];

            TEString targetPreview = data.NewBindingTarget.IsEmpty() ? "Target..." : data.NewBindingTarget;
            if (TimeGUI::BeginCombo("##BindTargetCombo", targetPreview.c_str(), TimeGUIDimension::Grow()))
            {
                for (size_t i = 0; i < targetOptions.Num(); ++i)
                {
                    bool sel = (data.NewBindingTarget == targetOptions[i]);
                    if (TimeGUI::Selectable(targetOptions[i].c_str(), sel))
                        data.NewBindingTarget = targetOptions[i];
                }
                TimeGUI::EndCombo();
            }

            TimeGUI::BeginRow(4.0f);
            static const char *kOpNames[] = {"Direct",    "ToText", "FormatText",  "InvertBool", "BoolToVisible",
                                             "Normalize", "Negate", "ScaleOffset", "Clamp"};
            const char *opPreview =
                (data.NewBindingOp >= 0 && data.NewBindingOp < 9) ? kOpNames[data.NewBindingOp] : "Direct";
            if (TimeGUI::BeginCombo("##BindOpCombo", opPreview, TimeGUIDimension::Px(82.0f)))
            {
                for (int32 oi = 0; oi < 9; ++oi)
                {
                    bool sel = (data.NewBindingOp == oi);
                    if (TimeGUI::Selectable(kOpNames[oi], sel))
                        data.NewBindingOp = oi;
                }
                TimeGUI::EndCombo();
            }

            const float32 srcW = Max(60.0f, TimeGUI::GetAvailableRegion().x - 32.0f);
            TimeGUI::InputTextWithHint("##BindSource", "VM.Field...", data.NewBindingSource,
                                       TimeGUIDimension::Px(srcW));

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
            {
                TimeGUI::InputText("##BindFmt", data.NewBindingFormatParam, "Format (e.g. {0} HP)");
            }
            else if (selectedOp == EUIBindingOp::Normalize)
            {
                TimeGUI::DragFloat("Divisor##BindNorm", &data.NewBindingParamA, 1.0f, 0.001f, 100000.0f);
            }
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
            if (bindings.IsEmpty())
                TimeGUI::TextMuted("No ViewModel bindings.");
        }
        TimeGUI::EndPanel();
        TimeGUI::EndRow();
    };

    cfg.OnDrawPreviewFn = [](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        UIAssetTabData &data = GetOrLoadUIAssetTabData(tab);
        TERef<UIAsset> asset = data.Asset;
        UIDPIScaleSettings dpiSettings = asset ? asset->GetDPIScaleSettings() : UIDPIScaleSettings{};

        TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "UI Preview (Auto-Scale)");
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
        TimeGUI::TextMuted(TEString::Format("%.0fx%.0f | %.2fx", data.PreviewResolution.x,
                                            data.PreviewResolution.y, safeDpi));
        TimeGUI::EndRow();

        TEVector2 avail = TimeGUI::GetAvailableRegion();
        const float32 boxW = Max(120.0f, avail.x);
        const float32 boxH = Max(140.0f, avail.y - 4.0f);
        TimeGUI::InvisibleButton("##UIScreenCanvasPreview", TEVector2(boxW, boxH));
        const TEVector4 boxRect = TimeGUI::GetItemRect();
        const TEVector2 boxMin(boxRect.x, boxRect.y);
        const TEVector2 boxMax(boxRect.x + boxW, boxRect.y + boxH);

        TimeGUIDrawList dl = TimeGUI::GetDrawList();
        dl.PushClipRect(boxMin, boxMax);
        dl.AddRectFilled(boxMin, boxMax, TEColor(0.03f, 0.03f, 0.04f, 1.0f), 4.0f);

        // Letterbox exact target aspect ratio inside the preview well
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
        const float32 scale = canvasW / Max(1.0f, data.PreviewResolution.x);

        // Screen background & border frame (no world grid / no ground line)
        dl.AddRectFilled(cMin, cMax, TEColor(0.07f, 0.08f, 0.11f, 1.0f), 2.0f);
        dl.AddRect(cMin, cMax, TEColor(0.28f, 0.45f, 0.68f, 0.90f), 2.0f, 1.4f);

        // 90% Action-safe & 80% Title-safe dashed guides
        auto drawDashedRect = [&](float32 insetFrac, const TEColor &col)
        {
            const float32 ix = canvasW * insetFrac;
            const float32 iy = canvasH * insetFrac;
            const TEVector2 a(cMin.x + ix, cMin.y + iy);
            const TEVector2 b(cMax.x - ix, cMax.y - iy);
            const float32 dash = 5.0f;
            const float32 step = 9.0f;
            for (float32 x = a.x; x < b.x; x += step)
            {
                const float32 x2 = Min(b.x, x + dash);
                dl.AddLine(TEVector2(x, a.y), TEVector2(x2, a.y), col, 1.0f);
                dl.AddLine(TEVector2(x, b.y), TEVector2(x2, b.y), col, 1.0f);
            }
            for (float32 y = a.y; y < b.y; y += step)
            {
                const float32 y2 = Min(b.y, y + dash);
                dl.AddLine(TEVector2(a.x, y), TEVector2(a.x, y2), col, 1.0f);
                dl.AddLine(TEVector2(b.x, y), TEVector2(b.x, y2), col, 1.0f);
            }
        };
        drawDashedRect(0.05f, TEColor(0.35f, 0.65f, 0.90f, 0.35f));
        drawDashedRect(0.10f, TEColor(0.90f, 0.72f, 0.30f, 0.28f));

        // Render UI widget nodes scaled into target screen-space
        dl.PushClipRect(cMin, cMax);
        const TEArray<UIWidgetNodeDef> &nodes = asset ? asset->GetNodes() : TEArray<UIWidgetNodeDef>{};
        if (nodes.IsEmpty())
        {
            const TEString emptyMsg = "Empty UI Canvas";
            const TEVector2 ts = TimeGUI::CalcTextSize(emptyMsg);
            dl.AddText(TEVector2(cMin.x + (canvasW - ts.x) * 0.5f, cMin.y + (canvasH - ts.y) * 0.5f), emptyMsg,
                       TEColor(0.55f, 0.60f, 0.68f, 0.85f));
        }
        else
        {
            for (size_t i = 0; i < nodes.Num(); ++i)
            {
                const UIWidgetNodeDef &n = nodes[i];
                const float32 nx = cMin.x + n.Position.x * scale * safeDpi;
                const float32 ny = cMin.y + n.Position.y * scale * safeDpi;
                const float32 nw = Max(16.0f, n.Size.x * scale * safeDpi);
                const float32 nh = Max(12.0f, n.Size.y * scale * safeDpi);
                const TEVector2 wMin(nx, ny);
                const TEVector2 wMax(nx + nw, ny + nh);
                const TEColor baseCol(n.Color.x, n.Color.y, n.Color.z, n.Color.w);
                dl.AddRectFilled(wMin, wMax, TEColor(baseCol.r * 0.28f, baseCol.g * 0.28f, baseCol.b * 0.28f, baseCol.a),
                                 3.0f);
                dl.AddRect(wMin, wMax, baseCol, 3.0f, 1.0f);
                const TEString caption = n.Text.IsEmpty() ? n.ID : n.Text;
                if (!caption.IsEmpty())
                    dl.AddText(TEVector2(wMin.x + 5.0f, wMin.y + 3.0f), caption,
                               TEColor(0.92f, 0.94f, 0.98f, 1.0f));
            }
        }
        dl.PopClipRect();

        const TEString badge =
            TEString::Format("%.0fx%.0f  |  DPI %.2fx", data.PreviewResolution.x, data.PreviewResolution.y, safeDpi);
        dl.AddText(TEVector2(cMin.x + 6.0f, cMax.y - 18.0f), badge, TEColor(0.65f, 0.72f, 0.82f, 0.85f));
        dl.PopClipRect();
    };

    cfg.OnDrawInspectorFn = [cfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        if (!state.SelectedComponentClass.IsEmpty())
            DualViewTrait::DrawSelectedComponentInspector(tab, state, cfg);
        else
            DualViewTrait::DrawClassDefaults(tab, state, cfg);
    };

    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/UI/UIAssetIcon", min, max); };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetUIAssetTabDataMap().Remove(assetPath);
    };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(UIAsset, BuildUIAssetEditorDesc)

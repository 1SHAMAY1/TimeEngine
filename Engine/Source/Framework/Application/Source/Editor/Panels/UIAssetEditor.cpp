#include "PreRequisites.h"
#include "Editor/Panels/UIAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "ComponentRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Reflection/TEReflection.hpp"
#include "TEViewModel.hpp"
#include "TimeGUI.hpp"
#include "UIAsset.hpp"
#include "UIDPIScaler.hpp"
#include "UI/UIComponent.hpp"

TERef<UIAsset> UIAssetEditor::GetOrLoadAsset(EditorTab &tab)
{
    if (auto *existing = m_LoadedAssets.Find(tab.AssetPath))
    {
        if (*existing)
            return *existing;
    }

    TERef<UIAsset> asset = CreateRef<UIAsset>(tab.Title.IsEmpty() ? "NewUI" : tab.Title);
    if (!tab.AssetPath.IsEmpty())
    {
        asset->LoadFromFile(tab.AssetPath);
    }
    asset->EnsureDefaultComponents();
    m_LoadedAssets[tab.AssetPath] = asset;
    return asset;
}

void *UIAssetEditor::GetClassDefaultsData(EditorTab &tab)
{
    TERef<UIAsset> asset = GetOrLoadAsset(tab);
    return asset.get();
}

AssetComponentContainer *UIAssetEditor::GetAssetComponentContainer(EditorTab &tab)
{
    TERef<UIAsset> asset = GetOrLoadAsset(tab);
    return asset ? &asset->GetComponentContainer() : nullptr;
}

bool UIAssetEditor::IsComponentAllowedInHierarchy(const ComponentMetadata &meta) const { return meta.Category == "UI"; }

TEString UIAssetEditor::CreateDefaultTemplate(const TEString &name) const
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

bool UIAssetEditor::LoadSource(EditorTab &tab, TEString &outSource)
{
    TERef<UIAsset> asset = GetOrLoadAsset(tab);
    if (asset && !asset->GetTScriptSource().IsEmpty())
    {
        outSource = asset->GetTScriptSource();
        return true;
    }
    outSource = CreateDefaultTemplate(tab.Title.IsEmpty() ? "NewUI" : tab.Title);
    return true;
}

bool UIAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    TERef<UIAsset> asset = GetOrLoadAsset(tab);
    if (!asset)
        return false;
    asset->SetTScriptSource(source);
    if (!tab.AssetPath.IsEmpty())
        return asset->SaveToFile(tab.AssetPath);
    return true;
}

void UIAssetEditor::OnDrawMiddleBottom(EditorTab &tab, DualViewTabState &state)
{
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 leftW = avail.x * 0.52f;
    if (leftW < 140.0f)
        leftW = avail.x * 0.5f;

    TimeGUI::BeginChild("##UIAssetOutputLog", TEVector2(leftW, 0.0f), false);
    DrawOutputLog(state);
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    TimeGUI::BeginChild("##UIAssetViewModelBindings", TEVector2(0.0f, 0.0f), false);
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "ViewModel Bindings");
    TimeGUI::Separator();

    TERef<UIAsset> asset = GetOrLoadAsset(tab);
    if (asset)
    {
        // Step 1: Attached ViewModels picker
        auto &attachedVMs = asset->GetAttachedViewModelsMutable();
        TimeGUI::TextDisabled("ViewModels:");
        TimeGUI::SameLine();
        if (TimeGUI::SmallButton("+ ViewModel##PickVM"))
        {
            TimeGUI::OpenPopup("UIAssetAddVMPopup");
        }
        if (TimeGUI::BeginPopup("UIAssetAddVMPopup"))
        {
            TEArray<TEString> vmTypes = TEViewModelRegistry::Get().GetRegisteredTypes();
            if (vmTypes.IsEmpty())
            {
                TimeGUI::TextDisabled("No registered ViewModels.");
            }
            for (size_t i = 0; i < vmTypes.Num(); ++i)
            {
                if (TimeGUI::Selectable(vmTypes[i].c_str()))
                {
                    UIAssetViewModelRef vmRef;
                    vmRef.Alias = vmTypes[i];
                    vmRef.PathOrType = vmTypes[i];
                    vmRef.bIsAsset = false;
                    attachedVMs.Add(vmRef);
                    if (asset->GetDefaultViewModelType().IsEmpty())
                        asset->SetDefaultViewModelType(vmTypes[i]);
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
            }
            TimeGUI::EndPopup();
        }

        int32 rmVmIdx = -1;
        for (size_t i = 0; i < attachedVMs.Num(); ++i)
        {
            TimeGUI::PushID(static_cast<int32>(i) + 8800);
            TimeGUI::Text("%s (%s)", attachedVMs[i].Alias.c_str(), attachedVMs[i].PathOrType.c_str());
            TimeGUI::SameLine();
            if (TimeGUI::SmallButton("x##RmVM"))
                rmVmIdx = static_cast<int32>(i);
            TimeGUI::PopID();
        }
        if (rmVmIdx >= 0)
        {
            attachedVMs.RemoveAt(static_cast<size_t>(rmVmIdx));
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }

        TimeGUI::Separator();

        // Collect target properties from ECS UI components on this asset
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
                        {
                            targetOptions.Add(compName + "." + props[pi].GetName());
                        }
                    }
                }
            }
        }

        // Step 2: UE5-style binding row (Target <- [Converter] <- Source)
        if (m_NewBindingTarget.IsEmpty() && !targetOptions.IsEmpty())
            m_NewBindingTarget = targetOptions[0];

        float32 availW = TimeGUI::GetContentRegionAvail().x;
        float32 colW = Max(60.0f, (availW - 44.0f) / 3.0f);

        TimeGUI::SetNextItemWidth(colW);
        TEString targetPreview = m_NewBindingTarget.IsEmpty() ? "Target..." : m_NewBindingTarget;
        if (TimeGUI::BeginCombo("##BindTargetCombo", targetPreview.c_str()))
        {
            for (size_t i = 0; i < targetOptions.Num(); ++i)
            {
                bool sel = (m_NewBindingTarget == targetOptions[i]);
                if (TimeGUI::Selectable(targetOptions[i].c_str(), sel))
                    m_NewBindingTarget = targetOptions[i];
                if (sel)
                    TimeGUI::SetItemDefaultFocus();
            }
            TimeGUI::EndCombo();
        }

        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(colW);
        static const char *kOpNames[] = {"Direct",    "ToText", "FormatText",  "InvertBool", "BoolToVisible",
                                         "Normalize", "Negate", "ScaleOffset", "Clamp"};
        const char *opPreview = (m_NewBindingOp >= 0 && m_NewBindingOp < 9) ? kOpNames[m_NewBindingOp] : "Direct";
        if (TimeGUI::BeginCombo("##BindOpCombo", opPreview))
        {
            for (int32 oi = 0; oi < 9; ++oi)
            {
                bool sel = (m_NewBindingOp == oi);
                if (TimeGUI::Selectable(kOpNames[oi], sel))
                    m_NewBindingOp = oi;
                if (sel)
                    TimeGUI::SetItemDefaultFocus();
            }
            TimeGUI::EndCombo();
        }

        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(colW);
        TimeGUI::InputTextWithHint("##BindSource", "VM.Field...", m_NewBindingSource);

        TimeGUI::SameLine();
        if (TimeGUI::SmallButton("+##AddUIBind") && !m_NewBindingTarget.IsEmpty() && !m_NewBindingSource.IsEmpty())
        {
            UIBindingEntry entry;
            entry.TargetProperty = m_NewBindingTarget;
            entry.SourceField = m_NewBindingSource;
            entry.Op = static_cast<EUIBindingOp>(m_NewBindingOp);
            entry.FormatParam = m_NewBindingFormatParam;
            entry.ParamA = m_NewBindingParamA;
            entry.ParamB = m_NewBindingParamB;
            asset->AddBinding(entry);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }

        // Optional converter parameters
        EUIBindingOp selectedOp = static_cast<EUIBindingOp>(m_NewBindingOp);
        if (selectedOp == EUIBindingOp::FormatText)
        {
            TimeGUI::SetNextItemWidth(Max(80.0f, availW * 0.5f));
            TimeGUI::InputTextWithHint("##BindFmt", "Format (e.g. {0} HP)", m_NewBindingFormatParam);
        }
        else if (selectedOp == EUIBindingOp::Normalize)
        {
            TimeGUI::SetNextItemWidth(100.0f);
            TimeGUI::DragFloat("Divisor##BindNorm", &m_NewBindingParamA, 1.0f, 0.001f, 100000.0f);
        }
        else if (selectedOp == EUIBindingOp::ScaleOffset || selectedOp == EUIBindingOp::Clamp)
        {
            TimeGUI::SetNextItemWidth(90.0f);
            TimeGUI::DragFloat("A##BindA", &m_NewBindingParamA, 0.1f, -10000.0f, 10000.0f);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(90.0f);
            TimeGUI::DragFloat("B##BindB", &m_NewBindingParamB, 0.1f, -10000.0f, 10000.0f);
        }

        auto &bindings = asset->GetBindingsMutable();
        int32 removeIdx = -1;
        for (size_t i = 0; i < bindings.Num(); ++i)
        {
            TimeGUI::PushID(static_cast<int32>(i) + 9100);
            TimeGUI::Text("%s <- [%s] <- %s", bindings[i].TargetProperty.c_str(), UIBindingOpToString(bindings[i].Op),
                          bindings[i].SourceField.c_str());
            TimeGUI::SameLine();
            if (TimeGUI::SmallButton("x##RmBind"))
                removeIdx = static_cast<int32>(i);
            TimeGUI::PopID();
        }
        if (removeIdx >= 0)
        {
            bindings.RemoveAt(static_cast<size_t>(removeIdx));
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        if (bindings.IsEmpty())
        {
            TimeGUI::TextDisabled("No ViewModel bindings.");
        }
    }
    TimeGUI::EndChild();
}

void UIAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    TERef<UIAsset> asset = GetOrLoadAsset(tab);
    UIDPIScaleSettings dpiSettings = asset ? asset->GetDPIScaleSettings() : UIDPIScaleSettings{};

    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "UI Preview (9-Slice & Auto-Scale)");
    if (TimeGUI::SmallButton("1080p"))
        m_PreviewResolution = TEVector2(1920.0f, 1080.0f);
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("720p"))
        m_PreviewResolution = TEVector2(1280.0f, 720.0f);
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("9:16"))
        m_PreviewResolution = TEVector2(1080.0f, 1920.0f);
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("4K"))
        m_PreviewResolution = TEVector2(3840.0f, 2160.0f);

    float32 dpiScale = UIDPIScaler::ComputeScale(m_PreviewResolution.x, m_PreviewResolution.y, dpiSettings);
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("%.0fx%.0f | DPI %.2fx", m_PreviewResolution.x, m_PreviewResolution.y, dpiScale);

    float32 previewH = Max(140.0f, TimeGUI::GetContentRegionAvail().y - 4.0f);
    DrawECSViewportPreview(tab, state, "UI Canvas Preview", previewH);
}

void UIAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    if (!state.SelectedComponentClass.IsEmpty())
    {
        DrawSelectedComponentInspector(tab, state);
    }
    else
    {
        DrawClassDefaults(tab, state);
    }
}

void UIAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/UI/UIAssetIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(UIAssetEditor);

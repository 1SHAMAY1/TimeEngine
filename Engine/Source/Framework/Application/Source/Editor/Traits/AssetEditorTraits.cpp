#include "PreRequisites.h"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "CurveUtils.hpp"
#include "DataAsset.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "MathUtils.hpp"
#include "PropertyDrawers.hpp"
#include "Reflection/TEReflection.hpp"
#include "TEDataTable.hpp"
#include "TEStringTable.hpp"
#include "TScriptAutoComplete.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

// =============================================================================
// Tier 0 — Zero-Code Automatic Reflection Asset Editor Trait
// =============================================================================
void ReflectedAssetTrait::Draw(AssetEditorTabComponent &tab, const AssetEditorDescriptorComponent &desc)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle && !tab.AssetPath.IsEmpty())
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    const AssetTypeDescriptor *typeDesc = AssetTypeRegistry::Get().FindByName(desc.AssetType);
    if (tab.LoadedAssetHandle != NullAssetHandle && !world.HasAssetEntity(tab.LoadedAssetHandle))
    {
        if (!tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, desc.AssetType);
        if (!world.HasAssetEntity(tab.LoadedAssetHandle))
        {
            const TEString stem = tab.AssetPath.IsEmpty() ? desc.AssetType : tab.AssetPath.GetStem();
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, desc.AssetType, stem, tab.AssetPath);
        }
    }

    void *dataPtr = nullptr;
    if (desc.ResolveReflectedDataFn)
    {
        dataPtr = desc.ResolveReflectedDataFn(world, tab.LoadedAssetHandle);
    }
    else if (typeDesc && typeDesc->DataComponentID != NullComponentID && tab.LoadedAssetHandle != NullAssetHandle)
    {
        dataPtr = world.GetDataRaw(tab.LoadedAssetHandle, typeDesc->DataComponentID);
        if (!dataPtr && !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath))
        {
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, desc.AssetType);
            dataPtr = world.GetDataRaw(tab.LoadedAssetHandle, typeDesc->DataComponentID);
        }
        if (!dataPtr)
        {
            const TEString stem = tab.AssetPath.IsEmpty() ? desc.AssetType : tab.AssetPath.GetStem();
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, desc.AssetType, stem, tab.AssetPath);
            dataPtr = world.GetDataRaw(tab.LoadedAssetHandle, typeDesc->DataComponentID);
        }
    }

    const TEString titleText = desc.AssetType + ": " + (tab.Title.IsEmpty() ? tab.AssetPath.GetStem() : tab.Title);
    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), titleText);
    if (EditorUtils::SuccessIconButton("Save##ReflectedAssetSave", "UI/SaveIcon"))
    {
        if (desc.SaveFn ? desc.SaveFn(tab) : Save(tab))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    if (desc.DrawToolbarExtraFn)
        desc.DrawToolbarExtraFn(tab);
    TimeGUI::EndRow();

    TimeGUI::Separator();

    const TEString reflType = desc.ReflectedTypeName.IsEmpty() ? desc.AssetType : desc.ReflectedTypeName;
    if (!dataPtr)
    {
        TimeGUI::TextMuted("Unable to resolve reflected AssetWorld data for type: " + reflType);
        return;
    }

    if (TEPropertyDrawerRegistry::Get().DrawReflectedStruct(reflType, dataPtr))
    {
        tab.Dirty = true;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

bool ReflectedAssetTrait::Save(AssetEditorTabComponent &tab)
{
    if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
        return false;
    if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
    {
        tab.Dirty = false;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

AssetEditorDescriptorComponent ReflectedAssetTrait::BuildDescriptor(const TEString &assetType,
                                                                    const TEString &reflectedTypeName,
                                                                    const TEString &category,
                                                                    const TEString &description,
                                                                    const TEString &iconKey)
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = assetType;
    desc.Extension = ".teasset";
    desc.Category = category;
    desc.Description = description;
    desc.ReflectedTypeName = reflectedTypeName.IsEmpty() ? assetType : reflectedTypeName;
    desc.Traits = EAssetEditorTrait_ReflectedProperties;
    desc.CreateDefaultTemplateFn = [assetType](const TEString &name) -> TEString
    { return assetType + ": " + name + "\n"; };
    desc.DrawEditorFn = [assetType](AssetEditorTabComponent &tab)
    {
        if (const AssetEditorDescriptorComponent *live = EditorWorld::FindAssetEditor(assetType))
            ReflectedAssetTrait::Draw(tab, *live);
    };
    desc.SaveFn = [](AssetEditorTabComponent &tab) { return ReflectedAssetTrait::Save(tab); };
    if (!iconKey.IsEmpty())
    {
        desc.DrawIconFn = [iconKey](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
        { UIIconAtlas::Get().DrawIcon(dl, iconKey, min, max); };
    }
    return desc;
}

// =============================================================================
// Tier 1 — Stateless DataAsset Property Editor Trait
// =============================================================================
struct DataAssetTabUIState
{
    TEString NewPropName;
    TEString SelectedTypeName = "Float";
    TEContainerKind SelectedContainer = TEContainerKind::Single;
    TEString SelectedKeyType = "String";
};

static TEMap<TEString, DataAssetTabUIState> &GetDataAssetTabStates()
{
    static TEMap<TEString, DataAssetTabUIState> s_States;
    return s_States;
}

static TETypePickerFilter BuildEffectiveTypeFilter(const TEString &assetType, const TETypePickerFilter &base)
{
    TETypePickerFilter eff = base;
    if (!eff.AllowedTypes.IsEmpty())
    {
        const TEArray<TEString> extras = EditorWorld::GetExtendedAssetParamTypes(assetType);
        for (size_t i = 0; i < extras.Num(); ++i)
            eff.AddAllowedType(extras[i]);
    }
    return eff;
}

static bool IsTypeAllowed(const TETypePickerFilter &filter, const TEString &typeName)
{
    if (!filter.IsRestricted())
        return true;
    const TEReflectionRegistry &reg = TEReflectionRegistry::Get();
    if (const TETypeDescriptor *desc = reg.FindDescriptor(typeName))
        return filter.Matches(*desc, reg);
    for (size_t i = 0; i < filter.AllowedTypes.Num(); ++i)
    {
        if (filter.AllowedTypes[i].Equals(typeName, ESearchCase::IgnoreCase))
            return true;
    }
    return false;
}

static TEString PickDefaultAllowedType(const TETypePickerFilter &filter, const TEString &current)
{
    if (!current.IsEmpty() && IsTypeAllowed(filter, current))
        return current;
    if (!filter.AllowedTypes.IsEmpty())
        return filter.AllowedTypes[0];
    const TEReflectionRegistry &reg = TEReflectionRegistry::Get();
    TEArray<TETypeDescriptor> all = reg.GetAssignableTypes(filter.KindFlags);
    for (size_t i = 0; i < all.Num(); ++i)
    {
        if (filter.Matches(all[i], reg))
            return all[i].Name;
    }
    return current.IsEmpty() ? TEString("Float") : current;
}

void DataAssetTrait::CloseTab(const TEString &assetPath) { GetDataAssetTabStates().Remove(assetPath); }

void DataAssetTrait::ClearAllStates() { GetDataAssetTabStates().Clear(); }

void DataAssetTrait::PopulateGenericDefaults(DataAsset &asset)
{
    if (!asset.GetAllProperties().IsEmpty())
        return;

    DataPropertyValue displayName = DataPropertyValue::CreateDefaultForType("String", TEContainerKind::Single);
    displayName.SetStringVal(asset.GetName());
    asset.SetProperty("DisplayName", displayName);

    DataPropertyValue enabled = DataPropertyValue::CreateDefaultForType("Bool", TEContainerKind::Single);
    enabled.BoolVal = true;
    asset.SetProperty("Enabled", enabled);
}

void DataAssetTrait::Draw(AssetEditorTabComponent &tab, const DataAssetTraitConfig &cfg)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    DataAssetTabUIState &ui = GetDataAssetTabStates()[tab.AssetPath];
    const TETypePickerFilter effectiveFilter = BuildEffectiveTypeFilter(cfg.AssetType, cfg.TypeFilter);

    TERef<DataAsset> dataAsset = world.GetPayloadRef<DataAsset>(tab.LoadedAssetHandle);
    if (!dataAsset)
    {
        dataAsset = CreateRef<DataAsset>();
        bool loaded =
            !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath) && dataAsset->LoadFromFile(tab.AssetPath);
        if (!loaded)
        {
            TEString stem = tab.AssetPath.IsEmpty() ? cfg.AssetType : tab.AssetPath.GetStem();
            dataAsset->SetName(stem);
            dataAsset->SetDataAssetTypeName(cfg.AssetType);
            if (cfg.PopulateDefaultsFn)
                cfg.PopulateDefaultsFn(*dataAsset);
            else if (effectiveFilter.IsRestricted())
            {
                const TEString defaultType = PickDefaultAllowedType(effectiveFilter, "Float");
                dataAsset->SetProperty("Value",
                                       DataPropertyValue::CreateDefaultForType(defaultType, TEContainerKind::Single));
                if (IsTypeAllowed(effectiveFilter, "Bool"))
                {
                    DataPropertyValue enabled = DataPropertyValue::CreateDefaultForType("Bool", TEContainerKind::Single);
                    enabled.BoolVal = true;
                    dataAsset->SetProperty("Enabled", enabled);
                }
            }
            else
                PopulateGenericDefaults(*dataAsset);
        }
        world.SetPayloadRef<DataAsset>(tab.LoadedAssetHandle, dataAsset);
    }
    if (!dataAsset)
        return;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "DataAsset: " + dataAsset->GetName());
    TimeGUI::TextMuted("(Type: " + dataAsset->GetDataAssetTypeName() + ")");
    TimeGUI::EndRow();

    TimeGUI::Separator();

    ui.SelectedTypeName = PickDefaultAllowedType(effectiveFilter, ui.SelectedTypeName);
    if (!effectiveFilter.AllowsContainer(ui.SelectedContainer))
        ui.SelectedContainer = TEContainerKind::Single;

    if (EditorUtils::BeginCard("##DataAssetAddPropCard", "Add Property", true,
                               "Define a new reflected property with type and container kind."))
    {
        TimeGUI::InputText("##NewPropName", ui.NewPropName, "Property Name...");
        TimeGUI::BeginRow(6.0f, 0.0f, UIAlign::Center, UIRowFlags::Wrap);
        EditorUtils::DrawTypePicker("DataAssetNewProp", ui.SelectedTypeName, &ui.SelectedContainer, effectiveFilter,
                                    &ui.SelectedKeyType, 140.0f);
        if (EditorUtils::SuccessIconButton("Add Property", "UI/AddIcon"))
        {
            if (!ui.NewPropName.empty())
            {
                DataPropertyValue prop = DataPropertyValue::CreateDefaultForType(
                    ui.SelectedTypeName, ui.SelectedContainer, ui.SelectedKeyType);
                dataAsset->SetProperty(ui.NewPropName, prop);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                ui.NewPropName.Clear();
            }
        }

        if (EditorUtils::SuccessIconButton("Save Asset", "UI/SaveIcon"))
        {
            if (dataAsset->SaveToFile(tab.AssetPath))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        }
        TimeGUI::EndRow();
        EditorUtils::EndCard();
    }

    TEString propsHeader =
        "Properties (" + TEString::FromUInt64(TECast<uint64>(dataAsset->GetAllProperties().Num())) + ")";
    EditorUtils::BeginCard("##DataAssetPropsCard", propsHeader.c_str(), true,
                           "Edit, retype, or remove properties stored in this DataAsset.");

    TEArray<TEString> propsToRemove;
    bool modified = false;

    if (dataAsset->GetAllProperties().IsEmpty())
    {
        TimeGUI::TextMuted("No properties yet. Use Add Property above.");
    }
    else if (TimeGUI::BeginTable("##DataAssetPropsTable", 4))
    {
        TimeGUI::TableSetupColumn("", 34.0f);
        TimeGUI::TableSetupColumn("Property", 0.28f);
        TimeGUI::TableSetupColumn("Type", 0.26f);
        TimeGUI::TableSetupColumn("Value", 0.46f);
        TimeGUI::TableHeadersRow();

        for (auto &[key, val] : dataAsset->GetAllProperties())
        {
            TimeGUI::PushID(key);
            TimeGUI::TableNextRow(28.0f);

            TimeGUI::TableNextColumn();
            if (EditorUtils::DangerIconButton("##del_" + key, "UI/DeleteIcon", TEVector2(24.0f, 22.0f)))
            {
                propsToRemove.Add(key);
                modified = true;
            }

            TimeGUI::TableNextColumn();
            TEString typeName = val.GetTypeName();
            TEColor typeCol = EditorUtils::GetTypeColor(typeName);
            TimeGUI::TextColored(typeCol, key);
            if (TimeGUI::IsItemHovered())
                TimeGUI::SetTooltip(key + " (" + typeName + ")");

            if (effectiveFilter.IsRestricted() &&
                (!IsTypeAllowed(effectiveFilter, typeName) || !effectiveFilter.AllowsContainer(val.Container)))
            {
                TimeGUI::TextColored(TEColor(1.0f, 0.72f, 0.25f, 1.0f), "[!]");
                if (TimeGUI::IsItemHovered())
                    TimeGUI::SetTooltip("Type '" + typeName + "' is outside " + cfg.AssetType +
                                        "'s supported parameter filter.");
            }

            TimeGUI::TableNextColumn();
            TEString editType = val.GetTypeName();
            TEContainerKind editContainer = val.Container;
            TEString editKeyType = val.GetKeyTypeName();
            if (EditorUtils::DrawTypePicker("DataPropType_" + key, editType, &editContainer, effectiveFilter,
                                            &editKeyType))
            {
                val = DataPropertyValue::CreateDefaultForType(editType, editContainer, editKeyType);
                modified = true;
            }

            TimeGUI::TableNextColumn();
            if (EditorUtils::DrawPropertyValueEditor("##val_" + key, val, &modified))
                modified = true;

            TimeGUI::PopID();
        }
        TimeGUI::EndTable();
    }

    for (const auto &propName : propsToRemove)
        dataAsset->RemoveProperty(propName);

    EditorUtils::EndCard();

    if (modified)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    if (cfg.OnDrawPreviewFn)
    {
        TimeGUI::Separator();
        cfg.OnDrawPreviewFn(tab);
    }

    if (cfg.OnDrawCustomPanelFn)
    {
        TimeGUI::Separator();
        cfg.OnDrawCustomPanelFn(tab);
    }
}

bool DataAssetTrait::Save(AssetEditorTabComponent &tab)
{
    TERef<DataAsset> dataAsset = AssetWorld::Get().GetPayloadRef<DataAsset>(tab.LoadedAssetHandle);
    if (!dataAsset)
        return false;
    if (dataAsset->SaveToFile(tab.AssetPath))
    {
        tab.Dirty = false;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

AssetEditorDescriptorComponent DataAssetTrait::BuildDescriptor(const DataAssetTraitConfig &cfg)
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = cfg.AssetType;
    desc.Extension = ".teasset";
    desc.Category = cfg.Category;
    desc.Description = cfg.Description;
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.SupportsReimport = cfg.SupportsReimport;
    desc.ImportExtensions = cfg.ImportExtensions;
    desc.CanImportExtensionFn = cfg.CanImportExtensionFn;
    desc.ImportTargetExtensionFn = cfg.ImportTargetExtensionFn;
    desc.InitImportConfigFn = cfg.InitImportConfigFn;
    desc.DrawImportSettingsFn = cfg.DrawImportSettingsFn;
    desc.DrawThumbnailFn = cfg.DrawThumbnailFn;
    desc.ContextMenuFn = cfg.ContextMenuFn;
    desc.CustomThemeFn = cfg.CustomThemeFn;

    if (cfg.CreateDefaultTemplateFn)
    {
        desc.CreateDefaultTemplateFn = cfg.CreateDefaultTemplateFn;
    }
    else
    {
        TEString assetType = cfg.AssetType;
        desc.CreateDefaultTemplateFn = [assetType](const TEString &name) -> TEString
        { return "DataAsset: " + name + "\nType: " + assetType + "\nPropertyCount: 0\n"; };
    }

    if (cfg.DrawIconFn)
    {
        desc.DrawIconFn = cfg.DrawIconFn;
    }
    else if (!cfg.IconKey.IsEmpty())
    {
        TEString iconKey = cfg.IconKey;
        desc.DrawIconFn = [iconKey](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
        { UIIconAtlas::Get().DrawIcon(dl, iconKey, min, max); };
    }

    DataAssetTraitConfig captured = cfg;
    desc.DrawEditorFn = [captured](AssetEditorTabComponent &tab) { DataAssetTrait::Draw(tab, captured); };
    desc.SaveFn = [](AssetEditorTabComponent &tab) { return DataAssetTrait::Save(tab); };
    desc.OnCloseTabFn = [captured](const TEString &assetPath)
    {
        DataAssetTrait::CloseTab(assetPath);
        if (captured.OnCloseTabFn)
            captured.OnCloseTabFn(assetPath);
    };
    return desc;
}

// =============================================================================
// Tier 1 — Stateless Curve Canvas Trait
// =============================================================================
static TEMap<TEString, CurveEditorTabState> &GetCurveTabStates()
{
    static TEMap<TEString, CurveEditorTabState> s_States;
    return s_States;
}

CurveEditorTabState &CurveCanvasTrait::GetTabState(const TEString &assetPath) { return GetCurveTabStates()[assetPath]; }

void CurveCanvasTrait::CloseTab(const TEString &assetPath) { GetCurveTabStates().Remove(assetPath); }

void CurveCanvasTrait::ClearAllStates() { GetCurveTabStates().Clear(); }

static bool DrawCurveReflectedEnumCombo(const char *label, const TEString &enumName, int32 &value)
{
    const TEReflectedEnum *enumInfo = TEReflectionRegistry::Get().FindEnum(enumName);
    if (!enumInfo || enumInfo->Entries.IsEmpty())
        return false;

    TEString preview =
        enumInfo->Entries[0].DisplayName.IsEmpty() ? enumInfo->Entries[0].Name : enumInfo->Entries[0].DisplayName;
    for (size_t i = 0; i < enumInfo->Entries.Num(); ++i)
    {
        if (static_cast<int32>(enumInfo->Entries[i].Value) == value)
        {
            preview = enumInfo->Entries[i].DisplayName.IsEmpty() ? enumInfo->Entries[i].Name
                                                                 : enumInfo->Entries[i].DisplayName;
            break;
        }
    }

    bool changed = false;
    if (TimeGUI::BeginCombo(label, preview.c_str()))
    {
        for (size_t i = 0; i < enumInfo->Entries.Num(); ++i)
        {
            const auto &entry = enumInfo->Entries[i];
            const TEString &disp = entry.DisplayName.IsEmpty() ? entry.Name : entry.DisplayName;
            bool selected = (static_cast<int32>(entry.Value) == value);
            if (TimeGUI::Selectable(disp.c_str(), selected))
            {
                value = static_cast<int32>(entry.Value);
                changed = true;
            }
        }
        TimeGUI::EndCombo();
    }
    return changed;
}

bool CurveCanvasTrait::DrawWorkspace(AssetEditorTabComponent &tab, const TEString &title,
                                     TEArray<CurveChannelDesc> &channels, const TECurveColor *colorGradientPreview,
                                     const TEFunction<bool(AssetEditorTabComponent &)> &saveFn)
{
    CurveEditorTabState &st = GetTabState(tab.AssetPath);
    if (channels.IsEmpty())
        return false;

    if (st.SelectedChannel < 0 || st.SelectedChannel >= static_cast<int32>(channels.Num()))
        st.SelectedChannel = 0;

    bool modified = false;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), title);
    if (EditorUtils::SuccessIconButton("Save##CurveSave", "UI/SaveIcon"))
    {
        if (saveFn)
            saveFn(tab);
        else if (tab.LoadedAssetHandle != NullAssetHandle && !tab.AssetPath.IsEmpty() &&
                 AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    if (EditorUtils::SuccessIconButton("Add Key##CurveAddKey", "UI/AddIcon"))
    {
        TECurveFloat *active = channels[st.SelectedChannel].Curve;
        if (active)
        {
            float32 newT = 0.5f;
            if (!active->Keys.IsEmpty())
            {
                newT = Clamp(active->Keys[active->Keys.Num() - 1].Time + 0.25f, 0.0f, 1.0f);
                if (newT >= 1.0f && active->Keys.Num() >= 2)
                    newT = 0.5f * (active->Keys[0].Time + active->Keys[active->Keys.Num() - 1].Time);
            }
            active->AddKey(newT, active->Evaluate(newT), ECurveInterpMode::CubicBezier);
            st.SelectedKey = static_cast<int32>(active->Keys.Num()) - 1;
            modified = true;
        }
    }

    if (channels.Num() > 1)
    {
        for (size_t c = 0; c < channels.Num() && c < 4; ++c)
        {
            TimeGUI::PushID(static_cast<int32>(c) + 900);
            TimeGUI::Checkbox(channels[c].Name.c_str(), &st.ChannelVisible[c]);
            TimeGUI::PopID();
        }
    }

    if (TECurveFloat *active = channels[st.SelectedChannel].Curve)
    {
        int32 extrapVal = static_cast<int32>(active->Extrapolation);
        if (DrawCurveReflectedEnumCombo("##Extrap", "ECurveExtrapolation", extrapVal))
        {
            CurveUtils::SetExtrapolation(*active, static_cast<ECurveExtrapolation>(extrapVal));
            modified = true;
        }
    }

    if (TimeGUI::Button("Fit View##CurveFit"))
        st.ViewInitialized = false;
    TimeGUI::EndRow();

    TimeGUI::Separator();

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 inspectorW = Clamp(avail.x * 0.26f, 240.0f, 340.0f);
    float32 canvasW = Max(200.0f, avail.x - inspectorW - 8.0f);

    if (!st.ViewInitialized)
    {
        float32 dataMinT = 0.0f;
        float32 dataMaxT = 1.0f;
        float32 dataMinV = 0.0f;
        float32 dataMaxV = 1.0f;
        bool hasAny = false;
        for (size_t c = 0; c < channels.Num(); ++c)
        {
            if (c < 4 && !st.ChannelVisible[c])
                continue;
            if (!channels[c].Curve || channels[c].Curve->Keys.IsEmpty())
                continue;
            TEVector2 tRange = CurveUtils::GetTimeRange(*channels[c].Curve);
            TEVector2 vRange = CurveUtils::GetValueRange(*channels[c].Curve);
            if (!hasAny)
            {
                dataMinT = tRange.x;
                dataMaxT = tRange.y;
                dataMinV = vRange.x;
                dataMaxV = vRange.y;
                hasAny = true;
            }
            else
            {
                dataMinT = Min(dataMinT, tRange.x);
                dataMaxT = Max(dataMaxT, tRange.y);
                dataMinV = Min(dataMinV, vRange.x);
                dataMaxV = Max(dataMaxV, vRange.y);
            }
        }
        if (dataMaxT - dataMinT < 0.001f)
            dataMaxT = dataMinT + 1.0f;
        if (dataMaxV - dataMinV < 0.001f)
            dataMaxV = dataMinV + 1.0f;
        float32 padT = (dataMaxT - dataMinT) * 0.06f;
        float32 padV = (dataMaxV - dataMinV) * 0.14f;
        st.ViewMinT = dataMinT - padT;
        st.ViewMaxT = dataMaxT + padT;
        st.ViewMinV = dataMinV - padV;
        st.ViewMaxV = dataMaxV + padV;
        st.ViewInitialized = true;
    }

    float32 minT = st.ViewMinT;
    float32 maxT = st.ViewMaxT;
    float32 viewMinV = st.ViewMinV;
    float32 viewMaxV = st.ViewMaxV;

    TimeGUI::BeginRow(8.0f);
    TimeGUI::BeginPanel("##CurveCanvasPane", TEVector2(canvasW, avail.y), false);
    float32 gradH = colorGradientPreview ? 32.0f : 0.0f;
    float32 plotH = Max(160.0f, avail.y - gradH - (colorGradientPreview ? 14.0f : 4.0f));

    TimeGUI::BeginPanel("##CurvePlotArea", TEVector2(canvasW, plotH), true);
    TEVector2 sz = TimeGUI::GetAvailableRegion();
    if (sz.x < 40.0f)
        sz.x = canvasW;
    if (sz.y < 40.0f)
        sz.y = plotH;
    TimeGUI::InvisibleButton("##CurveCanvasInteract", sz);
    bool hovered = TimeGUI::IsItemHovered();
    TEVector4 canvasRect = TimeGUI::GetItemRect();
    TEVector2 p0(canvasRect.x, canvasRect.y);
    auto dl = TimeGUI::GetDrawList();

    dl.AddRectFilled(p0, TEVector2(p0.x + sz.x, p0.y + sz.y), TEColor(0.06f, 0.08f, 0.11f, 1.0f), 4.0f);

    const float32 axisLeftW = 46.0f;
    const float32 axisBotH = 22.0f;
    TEVector2 plotP0(p0.x + axisLeftW, p0.y + 6.0f);
    TEVector2 plotSz(Max(40.0f, sz.x - axisLeftW - 8.0f), Max(40.0f, sz.y - axisBotH - 6.0f));

    TEColor gridCol(0.15f, 0.19f, 0.25f, 0.65f);
    TEColor axisLineCol(0.30f, 0.36f, 0.45f, 0.90f);
    TEColor axisTextCol(0.62f, 0.70f, 0.80f, 0.95f);
    const int32 gridDivs = 6;
    for (int32 i = 0; i <= gridDivs; ++i)
    {
        float32 frac = static_cast<float32>(i) / static_cast<float32>(gridDivs);
        float32 gx = plotP0.x + frac * plotSz.x;
        float32 gy = plotP0.y + frac * plotSz.y;
        if (i > 0 && i < gridDivs)
        {
            dl.AddLine(TEVector2(gx, plotP0.y), TEVector2(gx, plotP0.y + plotSz.y), gridCol, 1.0f);
            dl.AddLine(TEVector2(plotP0.x, gy), TEVector2(plotP0.x + plotSz.x, gy), gridCol, 1.0f);
        }
        float32 tVal = minT + frac * (maxT - minT);
        dl.AddText(TEVector2(gx - 12.0f, plotP0.y + plotSz.y + 4.0f), TEString::FromFloat(tVal), axisTextCol);
        float32 vVal = viewMaxV - frac * (viewMaxV - viewMinV);
        dl.AddText(TEVector2(p0.x + 4.0f, gy - 6.0f), TEString::FromFloat(vVal), axisTextCol);
    }
    dl.AddLine(TEVector2(plotP0.x, plotP0.y), TEVector2(plotP0.x, plotP0.y + plotSz.y), axisLineCol, 1.5f);
    dl.AddLine(TEVector2(plotP0.x, plotP0.y + plotSz.y), TEVector2(plotP0.x + plotSz.x, plotP0.y + plotSz.y),
               axisLineCol, 1.5f);

    auto toScreen = [&](float32 t, float32 v) -> TEVector2
    {
        float32 nx = (t - minT) / (maxT - minT);
        float32 ny = 1.0f - (v - viewMinV) / (viewMaxV - viewMinV);
        return TEVector2(plotP0.x + nx * plotSz.x, plotP0.y + ny * plotSz.y);
    };

    if (viewMinV <= 0.0f && viewMaxV >= 0.0f)
        dl.AddLine(toScreen(minT, 0.0f), toScreen(maxT, 0.0f), TEColor(0.32f, 0.40f, 0.50f, 0.9f), 1.5f);
    if (minT <= 0.0f && maxT >= 0.0f)
        dl.AddLine(toScreen(0.0f, viewMinV), toScreen(0.0f, viewMaxV), TEColor(0.32f, 0.40f, 0.50f, 0.7f), 1.25f);

    const int32 kSamples = 96;
    for (size_t c = 0; c < channels.Num(); ++c)
    {
        if (c < 4 && !st.ChannelVisible[c])
            continue;
        TECurveFloat *curve = channels[c].Curve;
        if (!curve || curve->Keys.IsEmpty())
            continue;

        TEColor lineCol = channels[c].Color;
        TEVector2 prevPt = toScreen(minT, curve->Evaluate(minT));
        for (int32 s = 1; s <= kSamples; ++s)
        {
            float32 frac = static_cast<float32>(s) / static_cast<float32>(kSamples);
            float32 t = minT + frac * (maxT - minT);
            TEVector2 pt = toScreen(t, curve->Evaluate(t));
            dl.AddLine(prevPt, pt, lineCol, (static_cast<int32>(c) == st.SelectedChannel) ? 2.5f : 1.75f);
            prevPt = pt;
        }

        for (size_t k = 0; k < curve->Keys.Num(); ++k)
        {
            const TECurveKey &key = curve->Keys[k];
            TEVector2 kp = toScreen(key.Time, key.Value);
            bool isSel = (static_cast<int32>(c) == st.SelectedChannel && static_cast<int32>(k) == st.SelectedKey);
            float32 r = isSel ? 6.0f : 4.5f;
            dl.AddCircleFilled(kp, r, isSel ? TEColor(1.0f, 0.92f, 0.25f, 1.0f) : lineCol);
            dl.AddCircle(kp, r + 1.0f, TEColor(0.05f, 0.05f, 0.08f, 1.0f), 12, 1.5f);
        }
    }

    float32 handleDt = Max(0.08f, (maxT - minT) * 0.14f);
    TEVector2 arriveHandlePos(0.0f, 0.0f);
    TEVector2 leaveHandlePos(0.0f, 0.0f);
    bool hasTangentHandles = false;
    if (st.SelectedChannel >= 0 && st.SelectedChannel < static_cast<int32>(channels.Num()))
    {
        TECurveFloat *selCurve = channels[st.SelectedChannel].Curve;
        if (selCurve && st.SelectedKey >= 0 && st.SelectedKey < static_cast<int32>(selCurve->Keys.Num()))
        {
            const TECurveKey &sk = selCurve->Keys[st.SelectedKey];
            if (sk.InterpMode == ECurveInterpMode::CubicBezier)
            {
                hasTangentHandles = true;
                TEVector2 kp = toScreen(sk.Time, sk.Value);
                arriveHandlePos = toScreen(sk.Time - handleDt, sk.Value - sk.ArriveTangent * handleDt);
                leaveHandlePos = toScreen(sk.Time + handleDt, sk.Value + sk.LeaveTangent * handleDt);

                TEColor armCol(0.95f, 0.78f, 0.25f, 0.85f);
                TEColor knobFill(0.12f, 0.16f, 0.22f, 1.0f);
                TEColor knobRing(1.0f, 0.92f, 0.35f, 1.0f);
                dl.AddLine(kp, arriveHandlePos, armCol, 1.75f);
                dl.AddLine(kp, leaveHandlePos, armCol, 1.75f);
                dl.AddCircleFilled(arriveHandlePos, 4.5f, knobFill);
                dl.AddCircle(arriveHandlePos, 4.5f, knobRing, 10, 1.75f);
                dl.AddCircleFilled(leaveHandlePos, 4.5f, knobFill);
                dl.AddCircle(leaveHandlePos, 4.5f, knobRing, 10, 1.75f);
            }
        }
    }

    TEVector2 mouse = TimeGUI::GetMousePos();
    const bool canvasInputAllowed = TimeGUI::IsCurrentWindowInputAllowed();
    if (hovered && canvasInputAllowed && TimeGUI::IsMouseDoubleClicked(0))
    {
        TECurveFloat *active = channels[st.SelectedChannel].Curve;
        if (active)
        {
            float32 newT = minT + Clamp((mouse.x - plotP0.x) / Max(1.0f, plotSz.x), 0.0f, 1.0f) * (maxT - minT);
            float32 newV = viewMinV + (1.0f - Clamp((mouse.y - plotP0.y) / Max(1.0f, plotSz.y), 0.0f, 1.0f)) *
                                          (viewMaxV - viewMinV);
            CurveUtils::AddKey(*active, newT, newV, ECurveInterpMode::CubicBezier);
            CurveUtils::ComputeAutoTangents(*active);
            for (size_t k = 0; k < active->Keys.Num(); ++k)
            {
                if (Abs(active->Keys[k].Time - newT) < 0.0001f)
                {
                    st.SelectedKey = static_cast<int32>(k);
                    break;
                }
            }
            modified = true;
        }
    }
    else if (hovered && canvasInputAllowed && TimeGUI::IsMouseClicked(0))
    {
        bool hitTangent = false;
        if (hasTangentHandles)
        {
            float32 daX = mouse.x - arriveHandlePos.x;
            float32 daY = mouse.y - arriveHandlePos.y;
            float32 dlX = mouse.x - leaveHandlePos.x;
            float32 dlY = mouse.y - leaveHandlePos.y;
            if (daX * daX + daY * daY < 144.0f)
            {
                st.DraggingTangent = 1;
                hitTangent = true;
            }
            else if (dlX * dlX + dlY * dlY < 144.0f)
            {
                st.DraggingTangent = 2;
                hitTangent = true;
            }
        }

        if (!hitTangent)
        {
            float32 bestDistSq = 144.0f;
            int32 hitC = -1;
            int32 hitK = -1;
            for (size_t c = 0; c < channels.Num(); ++c)
            {
                if (c < 4 && !st.ChannelVisible[c])
                    continue;
                TECurveFloat *curve = channels[c].Curve;
                if (!curve)
                    continue;
                for (size_t k = 0; k < curve->Keys.Num(); ++k)
                {
                    TEVector2 kp = toScreen(curve->Keys[k].Time, curve->Keys[k].Value);
                    float32 dx = mouse.x - kp.x;
                    float32 dy = mouse.y - kp.y;
                    float32 d2 = dx * dx + dy * dy;
                    if (d2 < bestDistSq)
                    {
                        bestDistSq = d2;
                        hitC = static_cast<int32>(c);
                        hitK = static_cast<int32>(k);
                    }
                }
            }
            if (hitC >= 0 && hitK >= 0)
            {
                st.SelectedChannel = hitC;
                st.SelectedKey = hitK;
                st.DraggingChannel = hitC;
                st.DraggingKey = hitK;
            }
        }
    }

    if (st.DraggingTangent != 0)
    {
        if (TimeGUI::IsMouseDown(0) && st.SelectedChannel >= 0 &&
            st.SelectedChannel < static_cast<int32>(channels.Num()))
        {
            TECurveFloat *curve = channels[st.SelectedChannel].Curve;
            if (curve && st.SelectedKey >= 0 && st.SelectedKey < static_cast<int32>(curve->Keys.Num()))
            {
                TECurveKey &sk = curve->Keys[st.SelectedKey];
                float32 mouseT = minT + ((mouse.x - plotP0.x) / Max(1.0f, plotSz.x)) * (maxT - minT);
                float32 mouseV =
                    viewMinV + (1.0f - ((mouse.y - plotP0.y) / Max(1.0f, plotSz.y))) * (viewMaxV - viewMinV);
                float32 dt = mouseT - sk.Time;
                float32 dv = mouseV - sk.Value;
                if (st.DraggingTangent == 1)
                {
                    float32 slope = dv / Min(-0.01f, dt);
                    sk.ArriveTangent = slope;
                    if (sk.TangentMode == ECurveTangentMode::Auto)
                        sk.TangentMode = ECurveTangentMode::Aligned;
                    if (sk.TangentMode == ECurveTangentMode::Aligned)
                        sk.LeaveTangent = slope;
                }
                else
                {
                    float32 slope = dv / Max(0.01f, dt);
                    sk.LeaveTangent = slope;
                    if (sk.TangentMode == ECurveTangentMode::Auto)
                        sk.TangentMode = ECurveTangentMode::Aligned;
                    if (sk.TangentMode == ECurveTangentMode::Aligned)
                        sk.ArriveTangent = slope;
                }
                modified = true;
            }
        }
        else
        {
            st.DraggingTangent = 0;
        }
    }
    else if (st.DraggingChannel >= 0 && st.DraggingKey >= 0)
    {
        if (TimeGUI::IsMouseDown(0) && st.DraggingChannel < static_cast<int32>(channels.Num()))
        {
            TECurveFloat *curve = channels[st.DraggingChannel].Curve;
            if (curve && st.DraggingKey < static_cast<int32>(curve->Keys.Num()))
            {
                float32 newT = minT + Clamp((mouse.x - plotP0.x) / Max(1.0f, plotSz.x), 0.0f, 1.0f) * (maxT - minT);
                float32 newV = viewMinV + (1.0f - Clamp((mouse.y - plotP0.y) / Max(1.0f, plotSz.y), 0.0f, 1.0f)) *
                                              (viewMaxV - viewMinV);
                curve->Keys[st.DraggingKey].Time = newT;
                curve->Keys[st.DraggingKey].Value = newV;
                CurveUtils::ComputeAutoTangents(*curve);
                modified = true;
            }
        }
        else
        {
            if (st.DraggingChannel < static_cast<int32>(channels.Num()) && channels[st.DraggingChannel].Curve)
            {
                channels[st.DraggingChannel].Curve->SortKeys();
                CurveUtils::ComputeAutoTangents(*channels[st.DraggingChannel].Curve);
            }
            st.DraggingChannel = -1;
            st.DraggingKey = -1;
        }
    }
    TimeGUI::EndPanel();

    if (colorGradientPreview)
    {
        TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
        TimeGUI::BeginPanel("##ColorGradientStrip", TEVector2(canvasW, gradH), true);
        TEVector2 gsz = TimeGUI::GetAvailableRegion();
        if (gsz.x < 20.0f)
            gsz.x = canvasW;
        if (gsz.y < 10.0f)
            gsz.y = gradH;
        TimeGUI::Spacer(gsz);
        TEVector4 gradRect = TimeGUI::GetItemRect();
        TEVector2 gp0(gradRect.x, gradRect.y);
        auto gdl = TimeGUI::GetDrawList();
        const int32 kSlices = 64;
        float32 sliceW = gsz.x / static_cast<float32>(kSlices);
        for (int32 i = 0; i < kSlices; ++i)
        {
            float32 t = minT + (static_cast<float32>(i) + 0.5f) / static_cast<float32>(kSlices) * (maxT - minT);
            TEColor col = colorGradientPreview->Evaluate(t);
            col.r = Clamp(col.r, 0.0f, 1.0f);
            col.g = Clamp(col.g, 0.0f, 1.0f);
            col.b = Clamp(col.b, 0.0f, 1.0f);
            col.a = Clamp(col.a, 0.0f, 1.0f);
            gdl.AddRectFilled(TEVector2(gp0.x + i * sliceW, gp0.y),
                              TEVector2(gp0.x + (i + 1) * sliceW + 1.0f, gp0.y + gsz.y), col, 0.0f);
        }
        TimeGUI::EndPanel();
    }
    TimeGUI::EndPanel();

    TimeGUI::BeginPanel("##CurveInspectorPane", TEVector2(inspectorW, avail.y), true);
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Keyframe Inspector");
    TimeGUI::Separator();

    if (channels.Num() > 1)
    {
        if (TimeGUI::BeginCombo("Channel", channels[st.SelectedChannel].Name.c_str()))
        {
            for (size_t c = 0; c < channels.Num(); ++c)
            {
                if (TimeGUI::Selectable(channels[c].Name.c_str(), static_cast<int32>(c) == st.SelectedChannel))
                {
                    st.SelectedChannel = static_cast<int32>(c);
                    st.SelectedKey = 0;
                }
            }
            TimeGUI::EndCombo();
        }
    }

    TECurveFloat *active = channels[st.SelectedChannel].Curve;
    if (active && !active->Keys.IsEmpty())
    {
        if (st.SelectedKey < 0 || st.SelectedKey >= static_cast<int32>(active->Keys.Num()))
            st.SelectedKey = 0;

        TECurveKey &key = active->Keys[st.SelectedKey];
        if (TimeGUI::DragFloat("Time", &key.Time, 0.01f))
            modified = true;
        if (TimeGUI::DragFloat("Value", &key.Value, 0.01f))
            modified = true;
        if (TimeGUI::DragFloat("Arrive Tangent", &key.ArriveTangent, 0.05f))
            modified = true;
        if (TimeGUI::DragFloat("Leave Tangent", &key.LeaveTangent, 0.05f))
            modified = true;

        int32 interpVal = static_cast<int32>(key.InterpMode);
        if (DrawCurveReflectedEnumCombo("Interp Mode", "ECurveInterpMode", interpVal))
        {
            key.InterpMode = static_cast<ECurveInterpMode>(interpVal);
            CurveUtils::ComputeAutoTangents(*active);
            modified = true;
        }

        if (key.InterpMode == ECurveInterpMode::CubicBezier)
        {
            int32 tangentVal = static_cast<int32>(key.TangentMode);
            if (DrawCurveReflectedEnumCombo("Tangent Mode", "ECurveTangentMode", tangentVal))
            {
                key.TangentMode = static_cast<ECurveTangentMode>(tangentVal);
                CurveUtils::ComputeAutoTangents(*active);
                modified = true;
            }
        }

        if (active->Keys.Num() > 1 && EditorUtils::DangerIconButton("Delete Key##DelKey", "UI/DeleteIcon"))
        {
            active->Keys.RemoveAt(static_cast<size_t>(st.SelectedKey));
            st.SelectedKey = Max(0, st.SelectedKey - 1);
            modified = true;
        }

        TimeGUI::Separator();
        TimeGUI::TextMuted(TEString::Format("Keys (%zu)", active->Keys.Num()));
        for (size_t k = 0; k < active->Keys.Num(); ++k)
        {
            TimeGUI::PushID(static_cast<int32>(k) + 3000);
            TEString row = "Key " + TEString::FromInt(static_cast<int32>(k)) +
                           "  (t=" + TEString::FromFloat(active->Keys[k].Time) +
                           ", v=" + TEString::FromFloat(active->Keys[k].Value) + ")";
            if (TimeGUI::Selectable(row.c_str(), static_cast<int32>(k) == st.SelectedKey))
                st.SelectedKey = static_cast<int32>(k);
            TimeGUI::PopID();
        }
    }
    else
    {
        TimeGUI::TextMuted("No keyframes. Click Add Key.");
    }

    TimeGUI::EndPanel();
    TimeGUI::EndRow();

    if (modified)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    return modified;
}

static AssetEditorDescriptorComponent BuildBaseDataAssetEditorDesc()
{
    DataAssetTraitConfig cfg;
    cfg.AssetType = "DataAsset";
    cfg.Category = "Data";
    cfg.Description = "Generic typed property data asset";
    cfg.IconKey = "Assets/Data/DataAssetIcon";
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "DataAsset: " + name + "\nType: DataAsset\nPropertyCount: 0\n"; };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/DataAssetIcon", min, max); };
    return DataAssetTrait::BuildDescriptor(cfg);
}

static struct DataAssetCompletionRegistrar
{
    DataAssetCompletionRegistrar()
    {
        TScriptAutoComplete::RegisterCompletionSourceFn(
            "LoadedAssetProperties",
            [](const TEString &, const TEString &, const TEString &, TEArray<TScriptCompletionItem> &outItems)
            {
                AssetWorld &world = AssetWorld::Get();
                TEArray<AssetHandle> handles;
                world.GetAllHandles(handles);
                for (size_t i = 0; i < handles.Num(); ++i)
                {
                    const AssetHandle h = handles[i];
                    const AssetMetaComponent *meta = world.GetMeta(h);
                    const TEString assetName = (meta && !meta->Name.IsEmpty()) ? meta->Name : TEString("Asset");

                    if (const TERef<DataAsset> da = world.GetPayloadRef<DataAsset>(h))
                    {
                        for (const auto &[key, val] : da->GetAllProperties())
                        {
                            outItems.Add({assetName + "." + key, assetName + "." + key,
                                          "Asset Property (" + val.GetTypeName() + ")",
                                          TScriptCompletionKind::Property});
                        }
                    }
                    if (const TERef<TEDataTable> dt = world.GetPayloadRef<TEDataTable>(h))
                    {
                        for (const auto &rowName : dt->GetRowNames())
                        {
                            outItems.Add({assetName + "." + rowName, "\"" + rowName + "\"", "DataTable Row",
                                          TScriptCompletionKind::Property});
                        }
                    }
                    if (const TERef<TEStringTable> st = world.GetPayloadRef<TEStringTable>(h))
                    {
                        for (const auto &key : st->GetRowNames())
                        {
                            outItems.Add({assetName + "." + key, TEString("\"") + key + "\"", "StringTable Key",
                                          TScriptCompletionKind::Property});
                        }
                    }
                    if (meta && !meta->Name.IsEmpty() &&
                        (meta->TypeName == "UserStruct" || meta->TypeName == "UserEnum"))
                    {
                        outItems.Add({meta->Name, meta->Name, meta->TypeName + " Asset", TScriptCompletionKind::Type});
                    }
                }
            });
    }
} s_DataAssetCompletionRegistrar;

TE_REGISTER_ASSET_EDITOR_EXT(DataAsset, BuildBaseDataAssetEditorDesc)

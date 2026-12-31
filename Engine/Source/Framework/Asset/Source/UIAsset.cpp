#include "PreRequisites.h"
#include "UIAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "ViewModelAsset.hpp"
#include "EntityManager.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "UI/UIComponents.hpp"
#include "UI/UISystems.hpp"
#include "Utils/TEFileSystem.hpp"

// =============================================================================
// Decentralized UIAssetNodeSpawnerRegistry (Zero-Hardcode Pure-ECS Node Spawners)
// =============================================================================
struct UINodeSpawnerEntry
{
    TEString TypeName;
    UINodeSpawnFn SpawnFn;
};

static TEArray<UINodeSpawnerEntry> &GetUINodeSpawners()
{
    static TEArray<UINodeSpawnerEntry> s_Spawners;
    return s_Spawners;
}

static void EnsureBuiltInUINodeSpawners();

void UIAssetNodeSpawnerRegistry::Register(const TEString &nodeType, UINodeSpawnFn fn)
{
    if (nodeType.IsEmpty() || !fn)
        return;
    auto &spawners = GetUINodeSpawners();
    for (size_t i = 0; i < spawners.Num(); ++i)
    {
        if (spawners[i].TypeName == nodeType)
        {
            spawners[i].SpawnFn = TEMove(fn);
            return;
        }
    }
    spawners.Add({nodeType, TEMove(fn)});
}

bool UIAssetNodeSpawnerRegistry::Unregister(const TEString &nodeType)
{
    auto &spawners = GetUINodeSpawners();
    for (size_t i = 0; i < spawners.Num(); ++i)
    {
        if (spawners[i].TypeName == nodeType)
        {
            spawners.RemoveAt(i);
            return true;
        }
    }
    return false;
}

bool UIAssetNodeSpawnerRegistry::Has(const TEString &nodeType)
{
    EnsureBuiltInUINodeSpawners();
    auto &spawners = GetUINodeSpawners();
    for (size_t i = 0; i < spawners.Num(); ++i)
    {
        if (spawners[i].TypeName == nodeType)
            return true;
    }
    return false;
}

bool UIAssetNodeSpawnerRegistry::Spawn(const TEString &nodeType, EntityManager &em, uint64_t entity,
                                       const UIWidgetNodeDef &def)
{
    EnsureBuiltInUINodeSpawners();
    auto &spawners = GetUINodeSpawners();
    for (size_t i = 0; i < spawners.Num(); ++i)
    {
        if (spawners[i].TypeName == nodeType)
        {
            spawners[i].SpawnFn(em, entity, def);
            return true;
        }
    }
    return false;
}

TEArray<TEString> UIAssetNodeSpawnerRegistry::GetRegisteredTypes()
{
    EnsureBuiltInUINodeSpawners();
    TEArray<TEString> out;
    auto &spawners = GetUINodeSpawners();
    out.Reserve(spawners.Num());
    for (size_t i = 0; i < spawners.Num(); ++i)
        out.Add(spawners[i].TypeName);
    return out;
}

static TEColor Vec4ToTEColor(const TEVector4 &v) { return TEColor(v.x, v.y, v.z, v.w); }

static void SpawnImageOrBorderNode(EntityManager &em, uint64_t entity, const UIWidgetNodeDef &def)
{
    auto *img = em.AddComponent<HUDImageComponent>(entity);
    if (!img)
        return;
    img->AssetPath = def.TexturePath;
    img->TextureHandle = static_cast<UITextureID>(def.TextureID);
    img->Tint = Vec4ToTEColor(def.Color);
    img->NineSliceBordersPx = TEVector4(def.NineSliceMargins.Left, def.NineSliceMargins.Top, def.NineSliceMargins.Right,
                                        def.NineSliceMargins.Bottom);
    img->Rounding = (def.Type == "UIBorder") ? 6.0f : 0.0f;
}

static void SpawnTextNode(EntityManager &em, uint64_t entity, const UIWidgetNodeDef &def)
{
    auto *txt = em.AddComponent<HUDTextComponent>(entity);
    if (!txt)
        return;
    txt->Text = def.Text.IsEmpty() ? def.ID : def.Text;
    txt->Color = Vec4ToTEColor(def.Color);
}

static void SpawnButtonNode(EntityManager &em, uint64_t entity, const UIWidgetNodeDef &def)
{
    auto *btn = em.AddComponent<HUDButtonComponent>(entity);
    if (btn)
    {
        btn->Label = def.Text.IsEmpty() ? def.ID : def.Text;
        btn->NormalColor = Vec4ToTEColor(def.Color);
        if (!def.InputActionName.IsEmpty() && def.InputActionName != "_")
            btn->OnClickAction = def.InputActionName;
    }
    auto *nav = em.AddComponent<HUDNavComponent>(entity);
    if (nav)
        nav->Focusable = true;
}

static void SpawnGaugeNode(EntityManager &em, uint64_t entity, const UIWidgetNodeDef &def)
{
    auto *gauge = em.AddComponent<HUDGaugeComponent>(entity);
    if (!gauge)
        return;
    gauge->Min = def.MinValue;
    gauge->Max = (def.MaxValue > def.MinValue) ? def.MaxValue : 1.0f;
    gauge->Value = (def.Type == "UIProgressBar" && def.Value <= 0.0f) ? 0.65f : def.Value;
    gauge->FillColor = Vec4ToTEColor(def.Color);
    gauge->Kind = EUIGaugeKind::LinearBar;
}

static void SpawnCheckBoxNode(EntityManager &em, uint64_t entity, const UIWidgetNodeDef &def)
{
    auto *btn = em.AddComponent<HUDButtonComponent>(entity);
    if (btn)
    {
        btn->Label = def.Text.IsEmpty() ? def.ID : def.Text;
        if (!def.InputActionName.IsEmpty() && def.InputActionName != "_")
            btn->OnClickAction = def.InputActionName;
    }
    auto *nav = em.AddComponent<HUDNavComponent>(entity);
    if (nav)
        nav->Focusable = true;
}

static void SpawnContainerNode(EntityManager &em, uint64_t entity, const UIWidgetNodeDef &def)
{
    // Pure layout container entity carries HUDRectComponent (already attached); only attach HUDImageComponent if tinted
    if (def.Color.w > 0.01f && (def.Type == "UIBorder" || def.TextureID != 0 || !def.TexturePath.IsEmpty()))
        SpawnImageOrBorderNode(em, entity, def);
}

static void EnsureBuiltInUINodeSpawners()
{
    static bool s_Initialized = false;
    if (s_Initialized)
        return;
    s_Initialized = true;

    UIAssetNodeSpawnerRegistry::Register("UIBorder", SpawnImageOrBorderNode);
    UIAssetNodeSpawnerRegistry::Register("UIImage", SpawnImageOrBorderNode);
    UIAssetNodeSpawnerRegistry::Register("UIText", SpawnTextNode);
    UIAssetNodeSpawnerRegistry::Register("UIButton", SpawnButtonNode);
    UIAssetNodeSpawnerRegistry::Register("UIProgressBar", SpawnGaugeNode);
    UIAssetNodeSpawnerRegistry::Register("UISlider", SpawnGaugeNode);
    UIAssetNodeSpawnerRegistry::Register("UICheckBox", SpawnCheckBoxNode);
    UIAssetNodeSpawnerRegistry::Register("UIToggleSwitch", SpawnCheckBoxNode);
    UIAssetNodeSpawnerRegistry::Register("UICanvasPanel", SpawnContainerNode);
    UIAssetNodeSpawnerRegistry::Register("UIHorizontalBox", SpawnContainerNode);
    UIAssetNodeSpawnerRegistry::Register("UIVerticalBox", SpawnContainerNode);
    UIAssetNodeSpawnerRegistry::Register("UIScrollBox", SpawnContainerNode);
    UIAssetNodeSpawnerRegistry::Register("UIGridPanel", SpawnContainerNode);
    UIAssetNodeSpawnerRegistry::Register("UIOverlay", SpawnContainerNode);
    UIAssetNodeSpawnerRegistry::Register("UISpacer", SpawnContainerNode);
}

// =============================================================================
// UIAsset Implementation
// =============================================================================
UIAsset::UIAsset() {}

UIAsset::UIAsset(const TEString &name) : m_Name(name) {}

void UIAsset::EnsureDefaultComponents()
{
    m_Components.EnsureInitialized("UIRoot");
    EntityManager *em = m_Components.GetEntityManager();
    EntityID rootId = m_Components.GetRootID();
    if (em && rootId != 0 && !em->HasComponent<HUDCanvasComponent>(rootId))
    {
        auto *canvas = em->AddComponent<HUDCanvasComponent>(rootId);
        if (canvas)
        {
            canvas->ReferenceSize = m_DesignResolution;
            canvas->InputConfig = m_InputConfig;
        }
    }
}

static HUDDataValue UIVarToHUDDataValue(const DataPropertyValue &dv)
{
    switch (dv.Type)
    {
    case EDataPropertyType::Bool:
        return HUDDataValue::FromBool(dv.BoolVal);
    case EDataPropertyType::Int:
        return HUDDataValue::FromInt(static_cast<int64_t>(dv.IntVal));
    case EDataPropertyType::Float:
        return HUDDataValue::FromFloat(dv.FloatVal);
    case EDataPropertyType::Double:
        return HUDDataValue::FromDouble(dv.DoubleVal);
    case EDataPropertyType::Color:
        return HUDDataValue::FromColor(dv.ColorVal);
    case EDataPropertyType::Enum:
        return HUDDataValue::FromInt(static_cast<int64_t>(dv.EnumVal));
    case EDataPropertyType::String:
        return HUDDataValue::FromString(dv.Complex ? dv.Complex->StringVal : TEString(""));
    default:
        return HUDDataValue::FromString(dv.ToString());
    }
}

bool UIAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    m_Nodes.Clear();
    m_Variables.Clear();
    m_AttachedViewModels.Clear();
    m_DefaultViewModelType = "";
    TEString ecsText;

    bool ok = TEFileSystem::ForEachLine(
        path,
        [this, &ecsText](const TEString &line)
        {
            TEString trimmed = line.Trim();
            if (trimmed.empty() || trimmed.StartsWith("#"))
                return true;

            if (trimmed.StartsWith("ViewModel: "))
            {
                TEString vmType = trimmed.Mid(11).Trim();
                m_DefaultViewModelType = (vmType == "None") ? TEString("") : vmType;
                return true;
            }
            if (trimmed.StartsWith("AttachedVM: "))
            {
                TEArray<TEString> parts = trimmed.Mid(12).Split("|");
                if (parts.Num() >= 2)
                {
                    UIAssetViewModelRef vmRef;
                    vmRef.Alias = parts[0];
                    vmRef.PathOrType = parts[1];
                    vmRef.bIsAsset = (parts.Num() < 3 || parts[2] == "1");
                    m_AttachedViewModels.Add(vmRef);
                }
                return true;
            }
            if (trimmed.StartsWith("Var: "))
            {
                TEArray<TEString> parts = trimmed.Mid(5).Split("|");
                if (parts.Num() >= 3)
                {
                    UIAssetVariableDef vdef;
                    vdef.Name = parts[0];
                    vdef.Value = DataPropertyValue::FromString(DataPropertyValue::TypeFromTypeName(parts[1]), parts[2],
                                                               parts[1]);
                    m_Variables.Add(vdef);
                }
                return true;
            }
            if (trimmed.StartsWith("Bind: "))
            {
                TEArray<TEString> parts = trimmed.Mid(6).Split("|");
                if (parts.Num() >= 3)
                {
                    int idx = parts[0].ToInt();
                    if (idx >= 0 && idx < static_cast<int>(m_Nodes.Num()))
                    {
                        UIBindingEntry b;
                        b.TargetProperty = parts[1];
                        b.SourceField = parts[2];
                        b.TwoWay = (parts.Num() >= 4 && parts[3] == "1");
                        if (parts.Num() >= 5)
                            b.Op = UIBindingOpFromString(parts[4]);
                        if (parts.Num() >= 6)
                            b.FormatParam = parts[5];
                        if (parts.Num() >= 7)
                            b.ParamA = parts[6].ToFloat();
                        if (parts.Num() >= 8)
                            b.ParamB = parts[7].ToFloat();
                        m_Nodes[static_cast<size_t>(idx)].Bindings.Add(b);
                    }
                }
                return true;
            }
            if (trimmed.StartsWith("Slice: "))
            {
                TEArray<TEString> parts = trimmed.Mid(7).Split("|");
                if (parts.Num() >= 5)
                {
                    int idx = parts[0].ToInt();
                    if (idx >= 0 && idx < static_cast<int>(m_Nodes.Num()))
                    {
                        m_Nodes[static_cast<size_t>(idx)].NineSliceMargins =
                            UIMargin(parts[1].ToFloat(), parts[2].ToFloat(), parts[3].ToFloat(), parts[4].ToFloat());
                    }
                }
                return true;
            }
            if (trimmed.StartsWith("Pad: "))
            {
                TEArray<TEString> parts = trimmed.Mid(5).Split("|");
                if (parts.Num() >= 5)
                {
                    int idx = parts[0].ToInt();
                    if (idx >= 0 && idx < static_cast<int>(m_Nodes.Num()))
                    {
                        m_Nodes[static_cast<size_t>(idx)].Padding =
                            UIMargin(parts[1].ToFloat(), parts[2].ToFloat(), parts[3].ToFloat(), parts[4].ToFloat());
                    }
                }
                return true;
            }
            if (trimmed.StartsWith("Slot: "))
            {
                TEArray<TEString> parts = trimmed.Mid(6).Split("|");
                if (parts.Num() >= 13)
                {
                    int idx = parts[0].ToInt();
                    if (idx >= 0 && idx < static_cast<int>(m_Nodes.Num()))
                    {
                        UICanvasSlot &slot = m_Nodes[static_cast<size_t>(idx)].CanvasSlot;
                        slot.Anchors.Minimum = TEVector2(parts[1].ToFloat(), parts[2].ToFloat());
                        slot.Anchors.Maximum = TEVector2(parts[3].ToFloat(), parts[4].ToFloat());
                        slot.Offsets =
                            UIMargin(parts[5].ToFloat(), parts[6].ToFloat(), parts[7].ToFloat(), parts[8].ToFloat());
                        slot.Alignment = TEVector2(parts[9].ToFloat(), parts[10].ToFloat());
                        slot.ZOrder = parts[11].ToInt();
                        slot.bAutoSize = (parts[12] == "1");
                    }
                }
                return true;
            }
            if (trimmed.StartsWith("TexPath: "))
            {
                TEArray<TEString> parts = trimmed.Mid(9).Split("|");
                if (parts.Num() >= 2)
                {
                    int idx = parts[0].ToInt();
                    if (idx >= 0 && idx < static_cast<int>(m_Nodes.Num()))
                    {
                        m_Nodes[static_cast<size_t>(idx)].TexturePath = parts[1];
                    }
                }
                return true;
            }
            if (trimmed.StartsWith("SubWidget: "))
            {
                TEArray<TEString> parts = trimmed.Mid(11).Split("|");
                if (parts.Num() >= 2)
                {
                    int idx = parts[0].ToInt();
                    if (idx >= 0 && idx < static_cast<int>(m_Nodes.Num()))
                    {
                        m_Nodes[static_cast<size_t>(idx)].SubWidgetAssetPath = parts[1];
                    }
                }
                return true;
            }
            if (trimmed.StartsWith("Override: "))
            {
                TEArray<TEString> parts = trimmed.Mid(10).Split("|");
                if (parts.Num() >= 4)
                {
                    int idx = parts[0].ToInt();
                    if (idx >= 0 && idx < static_cast<int>(m_Nodes.Num()))
                    {
                        UIAssetVariableDef ov;
                        ov.Name = parts[1];
                        ov.Value = DataPropertyValue::FromString(DataPropertyValue::TypeFromTypeName(parts[2]),
                                                                 parts[3], parts[2]);
                        m_Nodes[static_cast<size_t>(idx)].InstanceOverrides.Add(ov);
                    }
                }
                return true;
            }
            if (trimmed.StartsWith("ECSNode: ") || trimmed.StartsWith("ECSComp: ") || trimmed.StartsWith("ECSProp: "))
            {
                ecsText += trimmed + "\n";
                return true;
            }
            if (trimmed.StartsWith("Node: "))
            {
                TEString content = trimmed.Mid(6);
                auto parts = content.Split(" ");
                if (parts.Num() >= 14)
                {
                    UIWidgetNodeDef node;
                    node.Type = parts[0];
                    node.ID = parts[1];
                    node.Position.x = parts[2].ToFloat();
                    node.Position.y = parts[3].ToFloat();
                    node.Size.x = parts[4].ToFloat();
                    node.Size.y = parts[5].ToFloat();
                    node.Color.x = parts[6].ToFloat();
                    node.Color.y = parts[7].ToFloat();
                    node.Color.z = parts[8].ToFloat();
                    node.Color.w = parts[9].ToFloat();
                    node.Value = parts[10].ToFloat();
                    node.MinValue = parts[11].ToFloat();
                    node.MaxValue = parts[12].ToFloat();
                    node.ParentIndex = parts[13].ToInt();

                    if (parts.Num() > 14)
                    {
                        size_t textStart = 14;
                        if (parts.Num() > 17 && parts[14].StartsWith("TEX:") && parts[15].StartsWith("ACT:") &&
                            parts[16].StartsWith("SCR:"))
                        {
                            node.TextureID = static_cast<uint32_t>(parts[14].Mid(4).ToInt());
                            node.InputActionName = parts[15].Mid(4);
                            node.TScriptPath = parts[16].Mid(4);
                            textStart = 17;
                        }

                        TEString textCombined;
                        for (size_t p = textStart; p < parts.Num(); ++p)
                        {
                            if (p > textStart)
                                textCombined += " ";
                            textCombined += parts[p];
                        }
                        node.Text = textCombined;
                    }
                    m_Nodes.Add(node);
                }
            }
            return true;
        });

    if (!ecsText.IsEmpty())
        m_Components.DeserializeFromText(ecsText);
    return ok;
}

bool UIAsset::SaveToFile(const TEString &path)
{
    TEString output = "UIAsset: " + (m_Name.IsEmpty() ? TEString("NewUIAsset") : m_Name) + "\n";
    output += "# TimeEngine UI Layout Asset (.teasset)\n";
    if (!m_DefaultViewModelType.IsEmpty())
        output += "ViewModel: " + m_DefaultViewModelType + "\n";

    for (size_t i = 0; i < m_AttachedViewModels.Num(); ++i)
    {
        const auto &vmr = m_AttachedViewModels[i];
        output += "AttachedVM: " + vmr.Alias + "|" + vmr.PathOrType + "|" + (vmr.bIsAsset ? "1" : "0") + "\n";
    }

    for (size_t i = 0; i < m_Variables.Num(); ++i)
    {
        const auto &v = m_Variables[i];
        output += "Var: " + v.Name + "|" + v.Value.GetTypeName() + "|" + v.Value.ToString() + "\n";
    }

    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        const auto &n = m_Nodes[i];
        TEString texTag = "TEX:" + TEString::FromInt(static_cast<int>(n.TextureID));
        TEString actTag = "ACT:" + (n.InputActionName.empty() ? "_" : n.InputActionName);
        TEString scrTag = "SCR:" + (n.TScriptPath.empty() ? "_" : n.TScriptPath);

        output += "Node: " + n.Type + " " + n.ID + " " + TEString::FromFloat(n.Position.x) + " " +
                  TEString::FromFloat(n.Position.y) + " " + TEString::FromFloat(n.Size.x) + " " +
                  TEString::FromFloat(n.Size.y) + " " + TEString::FromFloat(n.Color.x) + " " +
                  TEString::FromFloat(n.Color.y) + " " + TEString::FromFloat(n.Color.z) + " " +
                  TEString::FromFloat(n.Color.w) + " " + TEString::FromFloat(n.Value) + " " +
                  TEString::FromFloat(n.MinValue) + " " + TEString::FromFloat(n.MaxValue) + " " +
                  TEString::FromInt(n.ParentIndex) + " " + texTag + " " + actTag + " " + scrTag + " " + n.Text + "\n";

        if (n.NineSliceMargins.Left != 0.0f || n.NineSliceMargins.Top != 0.0f || n.NineSliceMargins.Right != 0.0f ||
            n.NineSliceMargins.Bottom != 0.0f)
        {
            output += "Slice: " + TEString::FromInt(static_cast<int>(i)) + "|" +
                      TEString::FromFloat(n.NineSliceMargins.Left) + "|" + TEString::FromFloat(n.NineSliceMargins.Top) +
                      "|" + TEString::FromFloat(n.NineSliceMargins.Right) + "|" +
                      TEString::FromFloat(n.NineSliceMargins.Bottom) + "\n";
        }
        output += "Pad: " + TEString::FromInt(static_cast<int>(i)) + "|" + TEString::FromFloat(n.Padding.Left) + "|" +
                  TEString::FromFloat(n.Padding.Top) + "|" + TEString::FromFloat(n.Padding.Right) + "|" +
                  TEString::FromFloat(n.Padding.Bottom) + "\n";
        const auto &sl = n.CanvasSlot;
        output += "Slot: " + TEString::FromInt(static_cast<int>(i)) + "|" + TEString::FromFloat(sl.Anchors.Minimum.x) +
                  "|" + TEString::FromFloat(sl.Anchors.Minimum.y) + "|" + TEString::FromFloat(sl.Anchors.Maximum.x) +
                  "|" + TEString::FromFloat(sl.Anchors.Maximum.y) + "|" + TEString::FromFloat(sl.Offsets.Left) + "|" +
                  TEString::FromFloat(sl.Offsets.Top) + "|" + TEString::FromFloat(sl.Offsets.Right) + "|" +
                  TEString::FromFloat(sl.Offsets.Bottom) + "|" + TEString::FromFloat(sl.Alignment.x) + "|" +
                  TEString::FromFloat(sl.Alignment.y) + "|" + TEString::FromInt(sl.ZOrder) + "|" +
                  (sl.bAutoSize ? "1" : "0") + "\n";
        if (!n.TexturePath.IsEmpty())
        {
            output += "TexPath: " + TEString::FromInt(static_cast<int>(i)) + "|" + n.TexturePath + "\n";
        }
        if (!n.SubWidgetAssetPath.IsEmpty())
        {
            output += "SubWidget: " + TEString::FromInt(static_cast<int>(i)) + "|" + n.SubWidgetAssetPath + "\n";
            for (size_t ov = 0; ov < n.InstanceOverrides.Num(); ++ov)
            {
                const auto &v = n.InstanceOverrides[ov];
                output += "Override: " + TEString::FromInt(static_cast<int>(i)) + "|" + v.Name + "|" +
                          v.Value.GetTypeName() + "|" + v.Value.ToString() + "\n";
            }
        }
        for (size_t b = 0; b < n.Bindings.Num(); ++b)
        {
            const auto &be = n.Bindings[b];
            output += "Bind: " + TEString::FromInt(static_cast<int>(i)) + "|" + be.TargetProperty + "|" +
                      be.SourceField + "|" + (be.TwoWay ? "1" : "0") + "|" + UIBindingOpToString(be.Op) + "|" +
                      be.FormatParam + "|" + TEString::FromFloat(be.ParamA) + "|" + TEString::FromFloat(be.ParamB) +
                      "\n";
        }
    }

    output += m_Components.SerializeToText();
    return TEFileSystem::WriteAllText(path, output);
}

void UIAsset::CreateDefaultOnDisk(const TEString &path)
{
    TEString baseName = "NewUI";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    UIAsset asset(finalPath.GetStem());
    UIWidgetNodeDef rootBorder;
    rootBorder.Type = "UIBorder";
    rootBorder.ID = "Root";
    rootBorder.Size = {360.0f, 240.0f};
    rootBorder.Color = {0.14f, 0.17f, 0.24f, 0.96f};
    rootBorder.ParentIndex = -1;
    asset.m_Nodes.Add(rootBorder);

    UIWidgetNodeDef btn;
    btn.Type = "UIButton";
    btn.ID = "SubmitBtn";
    btn.Text = "Click Me";
    btn.Size = {140.0f, 36.0f};
    btn.ParentIndex = 0;
    asset.m_Nodes.Add(btn);

    asset.SaveToFile(finalPath);
}

static HUDBindingComponent MakeHUDBindingFromEntry(const UIBindingEntry &entry)
{
    HUDBindingComponent comp;
    comp.SourceComponent = entry.SourceComponent;
    comp.SourceField = entry.SourceField;
    comp.TargetProperty = entry.TargetProperty;
    comp.Op = entry.Op;
    comp.FormatPattern = entry.FormatParam;
    comp.ParamA = entry.ParamA;
    comp.ParamB = entry.ParamB;
    comp.TwoWay = entry.TwoWay;
    return comp;
}

uint64_t UIAsset::SpawnIntoECS(EntityManager &em, uint64_t parentEntity, int recursionDepth,
                               const TESet<TEString> *visitedPaths) const
{
    if (m_Nodes.Num() == 0 || recursionDepth >= 16)
        return 0;

    TEArray<EntityID> createdEntities;
    createdEntities.Reserve(m_Nodes.Num());

    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        const auto &def = m_Nodes[i];
        EntityID entity = 0;

        // Composable UserWidget (UIAsset inside UIAsset) with CDO -> Instance Override separation & cycle guard
        if (!def.SubWidgetAssetPath.IsEmpty())
        {
            const bool hasCycle = (visitedPaths && visitedPaths->Contains(def.SubWidgetAssetPath));
            if (!hasCycle && TEFileSystem::Exists(def.SubWidgetAssetPath))
            {
                UIAsset subAsset;
                if (subAsset.LoadFromFile(def.SubWidgetAssetPath))
                {
                    auto &subVars = subAsset.GetVariablesMutable();
                    for (size_t ov = 0; ov < def.InstanceOverrides.Num(); ++ov)
                    {
                        const auto &ovDef = def.InstanceOverrides[ov];
                        bool matched = false;
                        for (size_t sv = 0; sv < subVars.Num(); ++sv)
                        {
                            if (subVars[sv].Name == ovDef.Name)
                            {
                                subVars[sv].Value = ovDef.Value;
                                matched = true;
                                break;
                            }
                        }
                        if (!matched)
                            subVars.Add(ovDef);
                    }
                    TESet<TEString> nextVisited;
                    if (visitedPaths)
                        nextVisited = *visitedPaths;
                    nextVisited.Add(def.SubWidgetAssetPath);
                    entity = subAsset.SpawnIntoECS(em, 0, recursionDepth + 1, &nextVisited);
                }
            }

            if (entity == 0)
            {
                entity = em.CreateEntity();
                if (auto *tag = em.AddComponent<TagComponent>(entity))
                    tag->Tag = def.ID;
                em.AddComponent<TransformComponent>(entity);
                auto *img = em.AddComponent<HUDImageComponent>(entity);
                if (img)
                {
                    img->Tint = TEColor(0.28f, 0.16f, 0.18f, 0.90f);
                    img->Rounding = 4.0f;
                }
            }
        }
        else
        {
            entity = em.CreateEntity();
            if (auto *tag = em.AddComponent<TagComponent>(entity))
                tag->Tag = def.ID;
            em.AddComponent<TransformComponent>(entity);

            if (!UIAssetNodeSpawnerRegistry::Spawn(def.Type, em, entity, def))
            {
                // Fallback for unknown custom type: attach visual image rect
                SpawnImageOrBorderNode(em, entity, def);
            }
        }

        auto *rc = em.GetComponent<HUDRectComponent>(entity);
        if (!rc)
            rc = em.AddComponent<HUDRectComponent>(entity);
        if (rc)
        {
            rc->AnchorMin = def.CanvasSlot.Anchors.Minimum;
            rc->AnchorMax = def.CanvasSlot.Anchors.Maximum;
            rc->Pivot = def.CanvasSlot.Alignment;
            rc->ZOrder = def.CanvasSlot.ZOrder;
            rc->Offset = (def.CanvasSlot.Offsets.Left != 0.0f || def.CanvasSlot.Offsets.Top != 0.0f)
                             ? TEVector2(def.CanvasSlot.Offsets.Left, def.CanvasSlot.Offsets.Top)
                             : def.Position;
            rc->Size = (def.Size.x > 0.0f || def.Size.y > 0.0f)
                           ? def.Size
                           : TEVector2(def.CanvasSlot.Offsets.Right, def.CanvasSlot.Offsets.Bottom);
            rc->Padding = TEVector4(def.Padding.Left, def.Padding.Top, def.Padding.Right, def.Padding.Bottom);
            if (rc->AnchorMin.x != rc->AnchorMax.x)
                rc->Padding.z = def.CanvasSlot.Offsets.Right;
            if (rc->AnchorMin.y != rc->AnchorMax.y)
                rc->Padding.w = def.CanvasSlot.Offsets.Bottom;
        }

        if (def.Bindings.Num() == 1)
        {
            if (auto *bind = em.AddComponent<HUDBindingComponent>(entity))
                *bind = MakeHUDBindingFromEntry(def.Bindings[0]);
        }
        else if (def.Bindings.Num() > 1)
        {
            if (auto *list = em.AddComponent<HUDBindingListComponent>(entity))
            {
                for (size_t b = 0; b < def.Bindings.Num(); ++b)
                    list->Bindings.Add(MakeHUDBindingFromEntry(def.Bindings[b]));
            }
        }

        createdEntities.Add(entity);
    }

    EntityID rootEntity = 0;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        const int pIndex = m_Nodes[i].ParentIndex;
        if (pIndex >= 0 && pIndex < static_cast<int>(createdEntities.Num()))
        {
            if (auto *tc = em.GetComponent<TransformComponent>(createdEntities[i]))
                tc->Parent = createdEntities[static_cast<size_t>(pIndex)];
        }
        else if (rootEntity == 0 && createdEntities[i] != 0)
        {
            rootEntity = createdEntities[i];
        }
    }

    if (rootEntity == 0 && createdEntities.Num() > 0)
        rootEntity = createdEntities[0];

    if (rootEntity == 0)
        return 0;

    if (parentEntity != 0)
    {
        if (auto *tc = em.GetComponent<TransformComponent>(rootEntity))
            tc->Parent = parentEntity;
    }

    if (recursionDepth == 0)
    {
        auto *canvas = em.GetComponent<HUDCanvasComponent>(rootEntity);
        if (!canvas)
            canvas = em.AddComponent<HUDCanvasComponent>(rootEntity);
        if (canvas)
        {
            canvas->ReferenceSize = m_DesignResolution;
            canvas->InputConfig = m_InputConfig;
            canvas->Visible = true;
            canvas->Active = true;
        }
    }

    // Zero-overhead data store: attach HUDDataStoreComponent ONLY if local variables exist
    if (!m_Variables.IsEmpty())
    {
        auto *store = em.GetComponent<HUDDataStoreComponent>(rootEntity);
        if (!store)
            store = em.AddComponent<HUDDataStoreComponent>(rootEntity);
        if (store)
        {
            for (size_t v = 0; v < m_Variables.Num(); ++v)
                store->SetValue(m_Variables[v].Name, UIVarToHUDDataValue(m_Variables[v].Value));
        }
    }

    // Load any optional attached ViewModelAsset (.teasset) files as child HUDDataStoreComponent entities
    for (size_t i = 0; i < m_AttachedViewModels.Num(); ++i)
    {
        const auto &vmr = m_AttachedViewModels[i];
        if (!vmr.bIsAsset || vmr.Alias.IsEmpty() || vmr.PathOrType.IsEmpty())
            continue;
        EntityID storeEnt = em.CreateEntity();
        if (auto *tag = em.AddComponent<TagComponent>(storeEnt))
            tag->Tag = TEString("HUDDataStore_") + vmr.Alias;
        if (auto *tc = em.AddComponent<TransformComponent>(storeEnt))
            tc->Parent = rootEntity;
        if (auto *store = em.AddComponent<HUDDataStoreComponent>(storeEnt))
        {
            store->StoreName = vmr.Alias;
            ViewModelAsset::LoadIntoDataStore(vmr.PathOrType, *store);
        }
    }

    // Run initial binding sync for all newly created entities
    for (size_t i = 0; i < createdEntities.Num(); ++i)
    {
        const EntityID ent = createdEntities[i];
        if (auto *bind = em.GetComponent<HUDBindingComponent>(ent))
            UIBindingSystem::EvaluateBinding(em, ent, *bind);
        if (auto *list = em.GetComponent<HUDBindingListComponent>(ent))
        {
            for (size_t b = 0; b < list->Bindings.Num(); ++b)
                UIBindingSystem::EvaluateBinding(em, ent, list->Bindings[b]);
        }
    }

    return rootEntity;
}

uint64_t UIAsset::SpawnAssetIntoECS(EntityManager &em, const TEString &uiAssetPath, uint64_t parentEntity)
{
    UIAsset asset;
    if (!asset.LoadFromFile(uiAssetPath))
        return 0;
    return asset.SpawnIntoECS(em, parentEntity);
}

void UIAsset::DespawnFromECS(EntityManager &em, uint64_t rootEntity)
{
    if (rootEntity == 0 || !em.IsValid(rootEntity))
        return;

    TEArray<EntityID> toDestroy;
    toDestroy.Add(rootEntity);

    // Iteratively gather all descendants whose TransformComponent::Parent points into toDestroy
    bool added = true;
    while (added)
    {
        added = false;
        em.ForEachAliveEntity(
            [&](EntityID id)
            {
                for (size_t k = 0; k < toDestroy.Num(); ++k)
                {
                    if (toDestroy[k] == id)
                        return;
                }
                if (auto *tc = em.GetComponent<TransformComponent>(id))
                {
                    for (size_t k = 0; k < toDestroy.Num(); ++k)
                    {
                        if (tc->Parent == toDestroy[k])
                        {
                            toDestroy.Add(id);
                            added = true;
                            return;
                        }
                    }
                }
            });
    }

    for (size_t i = toDestroy.Num(); i > 0; --i)
    {
        if (em.IsValid(toDestroy[i - 1]))
            em.DestroyEntity(Entity(toDestroy[i - 1], &em));
    }
}

static AssetTypeDescriptor MakeUIAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "UIAsset";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<UIAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/2D/UIAssetIcon.png";
    desc.DefaultHoverDescription = "TimeEngine UI Layout Asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<UIAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<UIAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<UIAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcAsset = w.GetPayloadRef<UIAsset>(src);
        if (!srcAsset)
            return false;
        auto clone = CreateRef<UIAsset>(srcAsset->GetName());
        clone->SetDefaultViewModelType(srcAsset->GetDefaultViewModelType());
        clone->GetNodesMutable() = srcAsset->GetNodes();
        clone->GetVariablesMutable() = srcAsset->GetVariables();
        clone->GetAttachedViewModelsMutable() = srcAsset->GetAttachedViewModels();
        w.SetPayloadRef<UIAsset>(dst, clone);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<UIAsset>(name.IsEmpty() ? "NewUIAsset" : name);
        w.SetPayloadRef<UIAsset>(h, asset);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        UIAsset::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(UIAsset, MakeUIAssetDescriptor())

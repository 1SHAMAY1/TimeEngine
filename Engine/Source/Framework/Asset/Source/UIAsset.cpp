#include "PreRequisites.h"
#include "UIAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "ViewModelAsset.hpp"
#include "TEViewModel.hpp"
#include "UI/UIComponent.hpp"
#include "UIWidgetRegistry.hpp"
#include "Widgets/UICoreWidgets.hpp"
#include "Utils/TEFileSystem.hpp"

UIAsset::UIAsset() {}

UIAsset::UIAsset(const TEString &name) : m_Name(name) {}

void UIAsset::EnsureDefaultComponents()
{
    m_Components.EnsureInitialized("UIRoot");
    EntityManager *em = m_Components.GetEntityManager();
    EntityID rootId = m_Components.GetRootID();
    if (em && rootId != 0 && !em->HasComponent<UICanvasComponent>(rootId))
    {
        auto *canvas = em->AddComponent<UICanvasComponent>(rootId);
        if (canvas)
        {
            canvas->ReferenceResolution = m_DesignResolution;
            canvas->ScaleRule = static_cast<int>(m_DPIScaleRule);
        }
    }
}

static TScriptValue DataValueToScriptValue(const DataPropertyValue &dv)
{
    switch (dv.Type)
    {
    case EDataPropertyType::Bool:
        return TScriptValue::Bool(dv.BoolVal);
    case EDataPropertyType::Int:
        return TScriptValue::Number(static_cast<double>(dv.IntVal));
    case EDataPropertyType::Float:
        return TScriptValue::Number(static_cast<double>(dv.FloatVal));
    case EDataPropertyType::Double:
        return TScriptValue::Number(dv.DoubleVal);
    case EDataPropertyType::Vector2:
        return TScriptValue::Vec2(dv.Vec2Val);
    case EDataPropertyType::Vector3:
        return TScriptValue::Vec3(dv.Vec3Val);
    case EDataPropertyType::Vector4:
        return TScriptValue::Vec4(dv.Vec4Val);
    case EDataPropertyType::Color:
        return TScriptValue::Vec4(dv.ColorVal.ToVector4());
    case EDataPropertyType::Enum:
        return TScriptValue::Number(static_cast<double>(dv.EnumVal));
    case EDataPropertyType::String:
        return TScriptValue::String(dv.Complex ? dv.Complex->StringVal : TEString(""));
    default:
        return TScriptValue::String(dv.ToString());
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

TERef<UIWidget> UIAsset::InstantiateWidgetTree(int recursionDepth, const TESet<TEString> *visitedPaths) const
{
    if (m_Nodes.Num() == 0 || recursionDepth >= 16)
        return nullptr;

    TEArray<TERef<UIWidget>> createdWidgets;
    createdWidgets.Reserve(m_Nodes.Num());

    // Zero-overhead optional ViewModel: allocate ONLY if a type is specified or local vars exist
    TERef<TEViewModel> vm = nullptr;
    if (!m_DefaultViewModelType.IsEmpty())
        vm = TEViewModelRegistry::Get().Create(m_DefaultViewModelType);
    if (!vm && (!m_Variables.IsEmpty() || !m_DefaultViewModelType.IsEmpty()))
        vm = CreateRef<TEViewModel>();
    if (vm)
    {
        for (size_t v = 0; v < m_Variables.Num(); ++v)
            vm->SetFieldValue(m_Variables[v].Name, DataValueToScriptValue(m_Variables[v].Value), false);
    }

    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        const auto &def = m_Nodes[i];
        TERef<UIWidget> widget = nullptr;

        // Composable UserWidget (UIAsset inside UIAsset) with CDO -> Instance Override separation & cycle guard
        if (!def.SubWidgetAssetPath.IsEmpty())
        {
            bool hasCycle = (visitedPaths && visitedPaths->Contains(def.SubWidgetAssetPath));
            if (!hasCycle && TEFileSystem::Exists(def.SubWidgetAssetPath))
            {
                UIAsset subAsset;
                if (subAsset.LoadFromFile(def.SubWidgetAssetPath))
                {
                    // Apply per-instance overrides on top of subAsset's loaded CDO defaults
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
                    widget = subAsset.InstantiateWidgetTree(recursionDepth + 1, &nextVisited);
                }
            }
            if (!widget)
            {
                auto placeholder = CreateRef<UIBorder>(TEVector4(0.28f, 0.16f, 0.18f, 0.90f),
                                                       TEVector4(0.85f, 0.32f, 0.32f, 1.0f), 4.0f, def.ID);
                widget = placeholder;
            }
        }
        else
        {
            widget = UIWidgetRegistry::Get().Create(def.Type, def.ID);
            if (!widget)
            {
                auto border = CreateRef<UIBorder>(def.Color, TEVector4(0.24f, 0.30f, 0.42f, 1.0f), 6.0f, def.ID);
                widget = border;
            }
        }

        if (def.SubWidgetAssetPath.IsEmpty())
        {
            if (def.Type == "UIBorder")
            {
                auto border = StaticCastRef<UIBorder>(widget);
                border->SetCustomBackgroundColor(def.Color);
                border->SetCustomBorderColor(def.Color.w <= 0.01f ? TEVector4(0.0f, 0.0f, 0.0f, 0.0f)
                                                                  : TEVector4(0.26f, 0.34f, 0.48f, 1.0f));
                border->SetCustomRounding(6.0f);
                border->SetPaddingMargin(def.Padding);
                if (def.TextureID != 0)
                    border->SetNineSliceTexture(def.TextureID, def.NineSliceMargins);
            }
            else if (def.Type == "UIButton")
            {
                auto btn = StaticCastRef<UIButton>(widget);
                btn->SetLabel(def.Text.empty() ? def.ID : def.Text);
                btn->SetCustomNormalColor(def.Color);
                if (!def.InputActionName.empty() && def.InputActionName != "_")
                    btn->SetInputActionName(def.InputActionName);
                if (def.TextureID != 0)
                    btn->SetNineSliceTexture(def.TextureID, def.NineSliceMargins);
            }
            else if (def.Type == "UISlider")
            {
                auto slider = StaticCastRef<UISlider>(widget);
                slider->SetRange(def.MinValue, def.MaxValue);
                slider->SetValue(def.Value);
            }
            else if (def.Type == "UIText")
            {
                auto txt = StaticCastRef<UIText>(widget);
                txt->SetText(def.Text.empty() ? def.ID : def.Text);
                txt->SetColor(def.Color);
            }
            else if (def.Type == "UIImage")
            {
                auto img = StaticCastRef<UIImage>(widget);
                img->SetTintColor(def.Color);
                if (def.TextureID != 0)
                    img->SetTexture(def.TextureID, def.NineSliceMargins);
            }
            else if (def.Type == "UIProgressBar")
            {
                auto pb = StaticCastRef<UIProgressBar>(widget);
                pb->SetPercent(def.Value > 0.0f ? def.Value : 0.65f);
                pb->SetFillColor(def.Color);
            }
            else if (def.Type == "UICheckBox")
            {
                auto cb = StaticCastRef<UICheckBox>(widget);
                cb->SetLabel(def.Text.empty() ? def.ID : def.Text);
                cb->SetChecked(def.Value > 0.5f);
            }
        }

        if (widget)
        {
            widget->SetPosition(def.Position);
            widget->SetSize(def.Size);
            widget->SetCanvasSlot(def.CanvasSlot);
            if (!def.TScriptPath.empty() && def.TScriptPath != "_")
                widget->BindScript(def.TScriptPath);
            for (size_t b = 0; b < def.Bindings.Num(); ++b)
                widget->AddBinding(def.Bindings[b]);
        }
        createdWidgets.Add(widget);
    }

    TERef<UIWidget> rootWidget = nullptr;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        int pIndex = m_Nodes[i].ParentIndex;
        if (pIndex >= 0 && pIndex < static_cast<int>(createdWidgets.Num()))
        {
            if (createdWidgets[pIndex] && createdWidgets[i])
                createdWidgets[pIndex]->AddChild(createdWidgets[i]);
        }
        else if (!rootWidget && createdWidgets[i])
        {
            rootWidget = createdWidgets[i];
        }
    }

    TERef<UIWidget> result = rootWidget ? rootWidget : (createdWidgets.Num() > 0 ? createdWidgets[0] : nullptr);
    if (result)
    {
        if (m_InputConfig.HasExplicitConfig)
            result->SetInputConfig(m_InputConfig);

        if (vm)
            result->SetViewModel(vm);

        // Bind any optional attached ViewModels (ViewModelAsset .teasset or C++ TEViewModel subclasses)
        for (size_t i = 0; i < m_AttachedViewModels.Num(); ++i)
        {
            const auto &vmr = m_AttachedViewModels[i];
            if (vmr.Alias.IsEmpty() || vmr.PathOrType.IsEmpty())
                continue;
            TERef<TEViewModel> attached = vmr.bIsAsset ? ViewModelAsset::CreateFromPath(vmr.PathOrType)
                                                       : TEViewModelRegistry::Get().Create(vmr.PathOrType);
            if (attached)
                result->BindViewModel(vmr.Alias, attached);
        }

        result->SyncBindingsFromViewModel();
    }
    return result;
}

TERef<UIWidget> UIAsset::CreateWidget(const TEString &uiAssetPath)
{
    UIAsset asset;
    if (!asset.LoadFromFile(uiAssetPath))
        return nullptr;
    return asset.InstantiateWidgetTree();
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

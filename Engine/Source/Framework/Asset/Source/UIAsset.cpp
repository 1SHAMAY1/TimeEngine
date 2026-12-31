#include "PreRequisites.h"
#include "UIAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "EntityManager.hpp"
#include "Project/Project.hpp"
#include "TScriptAsset.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "UI/UIComponents.hpp"
#include "UI/UISystems.hpp"
#include "Utils/TEFileSystem.hpp"
#include "ViewModelAsset.hpp"

static TEString ResolveUIAssetDiskPath(const TEString &rawPath)
{
    if (rawPath.IsEmpty())
        return "";
    if (TEFileSystem::Exists(rawPath))
        return rawPath;
    if (auto proj = Project::GetActive())
    {
        const TEString assetRel = proj->GetAssetDirectory() / rawPath;
        if (TEFileSystem::Exists(assetRel))
            return assetRel;
        const TEString projRel = proj->GetProjectDirectory() / rawPath;
        if (TEFileSystem::Exists(projRel))
            return projRel;
    }
    const TEString resRel = TEString("Resources") / rawPath;
    if (TEFileSystem::Exists(resRel))
        return resRel;
    return rawPath;
}

static bool HasExecutableTScript(const TEString &source)
{
    if (source.IsEmpty())
        return false;
    const TEString stripped = TScriptAsset::StripEditorSections(source);
    const TEArray<TEString> lines = stripped.Split("\n");
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        const TEString t = lines[i].Trim();
        if (!t.IsEmpty() && !t.StartsWith("//"))
            return true;
    }
    return false;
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

UIAsset::UIAsset() {}

UIAsset::UIAsset(const TEString &name) : m_Name(name) {}

void UIAsset::EnsureDefaultComponents()
{
    m_Components.EnsureInitialized("UIRoot");
    EntityManager *em = m_Components.GetEntityManager();
    EntityID rootId = m_Components.GetRootID();
    if (em && rootId != 0)
    {
        if (!em->HasComponent<HUDCanvasComponent>(rootId))
        {
            auto *canvas = em->AddComponent<HUDCanvasComponent>(rootId);
            if (canvas)
            {
                canvas->ReferenceSize = m_DesignResolution;
                canvas->ScaleRule = m_DPIScaleRule;
                canvas->InputConfig = m_InputConfig;
            }
        }
        if (!em->HasComponent<HUDRectComponent>(rootId))
        {
            auto *rc = em->AddComponent<HUDRectComponent>(rootId);
            if (rc)
            {
                rc->AnchorMin = {0.0f, 0.0f};
                rc->AnchorMax = {1.0f, 1.0f};
                rc->Offset = {0.0f, 0.0f};
                rc->Padding = {0.0f, 0.0f, 0.0f, 0.0f};
                rc->Size = m_DesignResolution;
            }
        }
    }
}

bool UIAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    TEString fullText = TEFileSystem::ReadAllText(path);
    if (fullText.IsEmpty())
        return false;

    m_Variables.Clear();
    m_AttachedViewModels.Clear();
    m_Bindings.Clear();
    m_DefaultViewModelType = "";
    m_TScriptSource.Clear();
    m_Components.Clear();

    TEString headerPart = fullText;
    const int scriptMarker = fullText.Find("---TSCRIPT---");
    if (scriptMarker >= 0)
    {
        headerPart = fullText.Left(scriptMarker);
        TEString tail = fullText.Mid(scriptMarker + 13);
        if (tail.StartsWith("\r\n"))
            tail = tail.Mid(2);
        else if (tail.StartsWith("\n"))
            tail = tail.Mid(1);
        m_TScriptSource = tail;
    }

    TEString ecsText;
    TEArray<TEString> lines = headerPart.Split("\n");
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString trimmed = lines[i].Trim();
        if (trimmed.empty() || trimmed.StartsWith("#"))
            continue;

        if (trimmed.StartsWith("UIAsset: "))
        {
            m_Name = trimmed.Mid(9).Trim();
        }
        else if (trimmed.StartsWith("DesignResolution: "))
        {
            TEArray<TEString> parts = trimmed.Mid(18).Trim().Split(" ");
            if (parts.Num() >= 2)
                m_DesignResolution = TEVector2(parts[0].ToFloat(), parts[1].ToFloat());
        }
        else if (trimmed.StartsWith("DPIScaleRule: "))
        {
            m_DPIScaleRule = static_cast<EUIDPIScaleRule>(trimmed.Mid(14).Trim().ToInt());
        }
        else if (trimmed.StartsWith("InputConfig: "))
        {
            TEArray<TEString> parts = trimmed.Mid(13).Split("|");
            if (parts.Num() >= 6)
            {
                m_InputConfig.InputMode = static_cast<EUIInputMode>(parts[0].ToInt());
                m_InputConfig.CursorLockMode = static_cast<ECursorLockMode>(parts[1].ToInt());
                m_InputConfig.ShowCursor = (parts[2] == "1");
                m_InputConfig.IgnoreMoveInput = (parts[3] == "1");
                m_InputConfig.IgnoreLookInput = (parts[4] == "1");
                m_InputConfig.HasExplicitConfig = (parts[5] == "1");
            }
        }
        else if (trimmed.StartsWith("ViewModel: "))
        {
            TEString vmType = trimmed.Mid(11).Trim();
            m_DefaultViewModelType = (vmType == "None") ? TEString("") : vmType;
        }
        else if (trimmed.StartsWith("AttachedVM: "))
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
        }
        else if (trimmed.StartsWith("Var: "))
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
        }
        else if (trimmed.StartsWith("AssetBind: "))
        {
            TEArray<TEString> parts = trimmed.Mid(11).Split("|");
            if (parts.Num() >= 3)
            {
                UIBindingEntry b;
                b.TargetProperty = parts[0];
                b.SourceComponent = parts[1];
                b.SourceField = parts[2];
                if (parts.Num() >= 4)
                    b.TwoWay = (parts[3] == "1");
                if (parts.Num() >= 5)
                    b.Op = UIBindingOpFromString(parts[4]);
                if (parts.Num() >= 6)
                    b.FormatParam = parts[5];
                if (parts.Num() >= 7)
                    b.ParamA = parts[6].ToFloat();
                if (parts.Num() >= 8)
                    b.ParamB = parts[7].ToFloat();
                m_Bindings.Add(b);
            }
        }
        else if (trimmed.StartsWith("ECSNode: ") || trimmed.StartsWith("ECSComp: ") || trimmed.StartsWith("ECSProp: "))
        {
            ecsText += trimmed + "\n";
        }
    }

    if (!ecsText.IsEmpty())
        m_Components.DeserializeFromText(ecsText);
    return true;
}

bool UIAsset::SaveToFile(const TEString &path)
{
    TEString output = "UIAsset: " + (m_Name.IsEmpty() ? TEString("NewUIAsset") : m_Name) + "\n";
    output += "# TimeEngine Pure-ECS UI Layout Asset (.teasset)\n";
    output += "DesignResolution: " + TEString::FromFloat(m_DesignResolution.x) + " " +
              TEString::FromFloat(m_DesignResolution.y) + "\n";
    output += "DPIScaleRule: " + TEString::FromInt(static_cast<int>(m_DPIScaleRule)) + "\n";
    output += "InputConfig: " + TEString::FromInt(static_cast<int>(m_InputConfig.InputMode)) + "|" +
              TEString::FromInt(static_cast<int>(m_InputConfig.CursorLockMode)) + "|" +
              (m_InputConfig.ShowCursor ? "1" : "0") + "|" + (m_InputConfig.IgnoreMoveInput ? "1" : "0") + "|" +
              (m_InputConfig.IgnoreLookInput ? "1" : "0") + "|" + (m_InputConfig.HasExplicitConfig ? "1" : "0") + "\n";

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

    for (size_t i = 0; i < m_Bindings.Num(); ++i)
    {
        const auto &be = m_Bindings[i];
        output += "AssetBind: " + be.TargetProperty + "|" + be.SourceComponent + "|" + be.SourceField + "|" +
                  (be.TwoWay ? "1" : "0") + "|" + UIBindingOpToString(be.Op) + "|" + be.FormatParam + "|" +
                  TEString::FromFloat(be.ParamA) + "|" + TEString::FromFloat(be.ParamB) + "\n";
    }

    output += m_Components.SerializeToText();

    if (!m_TScriptSource.IsEmpty())
    {
        output += "---TSCRIPT---\n";
        output += m_TScriptSource;
        if (!m_TScriptSource.EndsWith("\n"))
            output += "\n";
    }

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
    asset.EnsureDefaultComponents();
    EntityManager *em = asset.m_Components.GetEntityManager();
    EntityID rootId = asset.m_Components.GetRootID();

    if (em && rootId != 0)
    {
        EntityID panelId = asset.m_Components.CreateChildNode("Panel", rootId);
        if (auto *prc = em->AddComponent<HUDRectComponent>(panelId))
        {
            prc->AnchorMin = {0.5f, 0.5f};
            prc->AnchorMax = {0.5f, 0.5f};
            prc->Pivot = {0.5f, 0.5f};
            prc->Offset = {0.0f, 0.0f};
            prc->Size = {360.0f, 220.0f};
        }
        if (auto *img = em->AddComponent<HUDImageComponent>(panelId))
        {
            img->Tint = TEColor(0.08f, 0.11f, 0.17f, 0.92f);
            img->BorderColor = TEColor(0.32f, 0.52f, 0.85f, 0.65f);
            img->BorderWidth = 1.5f;
            img->Rounding = 8.0f;
        }
        if (auto *grp = em->AddComponent<HUDLayoutGroupComponent>(panelId))
        {
            grp->Mode = EUILayoutMode::Vertical;
            grp->Spacing = 12.0f;
            grp->ContentPadding = {24.0f, 24.0f, 24.0f, 24.0f};
            grp->HAlign = EUITextHAlign::Center;
        }

        EntityID titleId = asset.m_Components.CreateChildNode("TitleText", panelId);
        if (auto *trc = em->AddComponent<HUDRectComponent>(titleId))
        {
            trc->Size = {300.0f, 36.0f};
            trc->ZOrder = 1;
        }
        if (auto *txt = em->AddComponent<HUDTextComponent>(titleId))
        {
            txt->Text = "NEW UI WIDGET";
            txt->FontSize = 22.0f;
            txt->HAlign = EUITextHAlign::Center;
        }

        EntityID btnId = asset.m_Components.CreateChildNode("SubmitBtn", panelId);
        if (auto *brc = em->AddComponent<HUDRectComponent>(btnId))
        {
            brc->Size = {180.0f, 44.0f};
            brc->ZOrder = 2;
        }
        if (auto *btn = em->AddComponent<HUDButtonComponent>(btnId))
        {
            btn->Label = "Click Me";
            btn->OnClickAction = "UI_Submit";
        }
        em->AddComponent<HUDNavComponent>(btnId);
    }

    asset.SaveToFile(finalPath);
}

uint64_t UIAsset::SpawnIntoECS(EntityManager &em, uint64_t parentEntity, int recursionDepth,
                               const TESet<TEString> *visitedPaths) const
{
    if (!m_Components.IsInitialized() || m_Components.GetNodes().IsEmpty() || recursionDepth >= 16)
        return 0;

    TEMap<EntityID, EntityID> idMap;
    m_Components.CloneInto(em, parentEntity, idMap);

    const EntityID *rootPtr = idMap.Find(m_Components.GetRootID());
    EntityID rootEntity = rootPtr ? *rootPtr : 0;
    if (rootEntity == 0)
        return 0;

    TEArray<EntityID> createdEntities;
    const auto &nodes = m_Components.GetNodes();
    for (size_t i = 0; i < nodes.Num(); ++i)
    {
        if (const EntityID *mapped = idMap.Find(nodes[i].ID))
        {
            createdEntities.Add(*mapped);
            if (!nodes[i].Visible)
            {
                if (auto *rc = em.GetComponent<HUDRectComponent>(*mapped))
                    rc->Visible = false;
            }
        }
    }

    // Recursively spawn any embedded HUDSubWidgetComponent trees (CDO immutability + cycle guard)
    for (size_t i = 0; i < createdEntities.Num(); ++i)
    {
        const EntityID ent = createdEntities[i];
        auto *sub = em.GetComponent<HUDSubWidgetComponent>(ent);
        if (!sub || sub->SubWidgetAssetPath.IsEmpty())
            continue;

        const TEString resolvedPath = ResolveUIAssetDiskPath(sub->SubWidgetAssetPath);
        const bool hasCycle =
            (visitedPaths && (visitedPaths->Contains(sub->SubWidgetAssetPath) || visitedPaths->Contains(resolvedPath)));

        EntityID childRoot = 0;
        if (!hasCycle && TEFileSystem::Exists(resolvedPath))
        {
            UIAsset subAsset;
            if (subAsset.LoadFromFile(resolvedPath))
            {
                const auto overrides = sub->ParseOverrides();
                auto &subVars = subAsset.GetVariablesMutable();
                for (size_t ov = 0; ov < overrides.Num(); ++ov)
                {
                    bool matched = false;
                    for (size_t sv = 0; sv < subVars.Num(); ++sv)
                    {
                        if (subVars[sv].Name == overrides[ov].Key)
                        {
                            subVars[sv].Value = DataPropertyValue::FromString(
                                subVars[sv].Value.Type, overrides[ov].Value, subVars[sv].Value.GetTypeName());
                            matched = true;
                            break;
                        }
                    }
                    if (!matched)
                    {
                        UIAssetVariableDef added;
                        added.Name = overrides[ov].Key;
                        added.Value = DataPropertyValue::FromString(EDataPropertyType::String, overrides[ov].Value,
                                                                    "String");
                        subVars.Add(added);
                    }
                }

                TESet<TEString> nextVisited;
                if (visitedPaths)
                    nextVisited = *visitedPaths;
                nextVisited.Add(sub->SubWidgetAssetPath);
                nextVisited.Add(resolvedPath);
                childRoot = subAsset.SpawnIntoECS(em, ent, recursionDepth + 1, &nextVisited);
            }
        }

        if (childRoot != 0)
        {
            // Nested sub-widgets share their host screen's root HUDCanvasComponent (no nested DPI scaler).
            if (em.HasComponent<HUDCanvasComponent>(childRoot))
                em.RemoveComponent<HUDCanvasComponent>(childRoot);
            sub->SpawnedRootEntity = static_cast<uint64_t>(childRoot);
            sub->SpawnedAssetPath = sub->SubWidgetAssetPath;
        }
        else if (!em.HasComponent<HUDImageComponent>(ent))
        {
            if (auto *img = em.AddComponent<HUDImageComponent>(ent))
            {
                img->Tint = TEColor(0.28f, 0.16f, 0.18f, 0.90f);
                img->Rounding = 4.0f;
            }
        }
    }

    if (recursionDepth == 0)
    {
        auto *canvas = em.GetComponent<HUDCanvasComponent>(rootEntity);
        if (!canvas)
            canvas = em.AddComponent<HUDCanvasComponent>(rootEntity);
        if (canvas)
        {
            canvas->ReferenceSize = m_DesignResolution;
            canvas->ScaleRule = m_DPIScaleRule;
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

    // Spawn any attached ViewModelAsset (.teasset) files as child HUDDataStoreComponent entities
    for (size_t i = 0; i < m_AttachedViewModels.Num(); ++i)
    {
        const auto &vmr = m_AttachedViewModels[i];
        if (!vmr.bIsAsset || vmr.Alias.IsEmpty() || vmr.PathOrType.IsEmpty())
            continue;
        const TEString vmPath = ResolveUIAssetDiskPath(vmr.PathOrType);
        EntityID storeEnt = em.CreateEntity();
        if (auto *tag = em.AddComponent<TagComponent>(storeEnt))
            tag->Tag = TEString("HUDDataStore_") + vmr.Alias;
        if (auto *tc = em.AddComponent<TransformComponent>(storeEnt))
            tc->Parent = rootEntity;
        if (auto *store = em.AddComponent<HUDDataStoreComponent>(storeEnt))
        {
            store->StoreName = vmr.Alias;
            ViewModelAsset::LoadIntoDataStore(vmPath, *store);
        }
    }

    // Attach HUDScriptComponent only when executable TScript exists (coexists seamlessly with ViewModels)
    if (HasExecutableTScript(m_TScriptSource))
    {
        auto *scriptComp = em.GetComponent<HUDScriptComponent>(rootEntity);
        if (!scriptComp)
            scriptComp = em.AddComponent<HUDScriptComponent>(rootEntity);
        if (scriptComp)
        {
            scriptComp->ScriptSource = m_TScriptSource;
            scriptComp->Enabled = true;
        }
    }

    // Apply top-level asset bindings to rootEntity
    if (m_Bindings.Num() == 1)
    {
        if (auto *bind = em.GetComponent<HUDBindingComponent>(rootEntity))
            *bind = MakeHUDBindingFromEntry(m_Bindings[0]);
        else if (auto *newBind = em.AddComponent<HUDBindingComponent>(rootEntity))
            *newBind = MakeHUDBindingFromEntry(m_Bindings[0]);
    }
    else if (m_Bindings.Num() > 1)
    {
        auto *list = em.GetComponent<HUDBindingListComponent>(rootEntity);
        if (!list)
            list = em.AddComponent<HUDBindingListComponent>(rootEntity);
        if (list)
        {
            for (size_t b = 0; b < m_Bindings.Num(); ++b)
                list->Bindings.Add(MakeHUDBindingFromEntry(m_Bindings[b]));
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
    const TEString resolved = ResolveUIAssetDiskPath(uiAssetPath);
    if (!asset.LoadFromFile(resolved))
        return 0;
    return asset.SpawnIntoECS(em, parentEntity);
}

void UIAsset::DespawnFromECS(EntityManager &em, uint64_t rootEntity)
{
    if (rootEntity == 0 || !em.IsValid(rootEntity))
        return;

    TEArray<EntityID> toDestroy;
    toDestroy.Add(rootEntity);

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
        HUDScriptSystem::ResetEntity(static_cast<uint64_t>(toDestroy[i - 1]));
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
    desc.DefaultHoverDescription = "TimeEngine Pure-ECS UI Layout Asset";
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
        clone->SetTScriptSource(srcAsset->GetTScriptSource());
        clone->SetInputConfig(srcAsset->GetInputConfig());
        clone->m_DesignResolution = srcAsset->m_DesignResolution;
        clone->m_DPIScaleRule = srcAsset->m_DPIScaleRule;
        clone->GetVariablesMutable() = srcAsset->GetVariables();
        clone->GetAttachedViewModelsMutable() = srcAsset->GetAttachedViewModels();
        clone->GetBindingsMutable() = srcAsset->GetBindings();
        clone->GetComponentContainer().DeserializeFromText(srcAsset->GetComponentContainer().SerializeToText());
        w.SetPayloadRef<UIAsset>(dst, clone);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<UIAsset>(name.IsEmpty() ? "NewUIAsset" : name);
        asset->EnsureDefaultComponents();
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

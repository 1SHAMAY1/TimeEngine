#include "PreRequisites.h"
#include "UI/UISystems.hpp"
#include "Scene.hpp"
#include "CanvasLayerComponent.hpp"
#include "TransformComponent.hpp"
#include "Reflection/TEReflection.hpp"
#include "Plugin/GameplayMessageBus.hpp"

// =============================================================================
// Shared Runtime State for Pure-ECS Gameplay HUD Pipeline
// =============================================================================
struct UISystemRuntimeState
{
    TimeHUDAnim AnimTable;
    TimeHUDNav NavSystem;
    TimeHUDScene SharedScene;
    uint64_t FrameCounter = 0;
    float ElapsedTime = 0.0f;

    UISystemRuntimeState() : SharedScene(1024u) {}
};

static UISystemRuntimeState &GetUISystemState()
{
    static UISystemRuntimeState s_State;
    return s_State;
}

static uint64_t HashUIStr(const TEString &s) { return TimeHUD::HashID(s); }

// =============================================================================
// HUDDataStoreComponent (Flat Non-Virtual SoA POD Store)
// =============================================================================
int32_t HUDDataStoreComponent::FindSlotByHash(uint64_t hash) const
{
    for (size_t i = 0; i < KeyHashes.Num(); ++i)
    {
        if (KeyHashes[i] == hash)
            return static_cast<int32_t>(i);
    }
    return -1;
}

int32_t HUDDataStoreComponent::FindSlot(const TEString &key) const
{
    if (key.IsEmpty())
        return -1;
    const uint64_t h = HashUIStr(key);
    for (size_t i = 0; i < KeyHashes.Num(); ++i)
    {
        if (KeyHashes[i] == h && Keys[i] == key)
            return static_cast<int32_t>(i);
    }
    return -1;
}

void HUDDataStoreComponent::SetValue(const TEString &key, const HUDDataValue &val)
{
    if (key.IsEmpty())
        return;
    const int32_t existing = FindSlot(key);
    if (existing >= 0)
    {
        const size_t idx = static_cast<size_t>(existing);
        if (Values[idx].Equals(val))
            return;
        Values[idx] = val;
        DirtyMask.SetBit(static_cast<uint32_t>(idx));
        ++Version;
        return;
    }

    const uint32_t newSlot = static_cast<uint32_t>(Keys.Num());
    KeyHashes.Add(HashUIStr(key));
    Keys.Add(key);
    Values.Add(val);
    DirtyMask.SetBit(newSlot);
    ++Version;
}

const HUDDataValue *HUDDataStoreComponent::GetValue(const TEString &key) const
{
    const int32_t slot = FindSlot(key);
    return (slot >= 0) ? &Values[static_cast<size_t>(slot)] : nullptr;
}

const HUDDataValue *HUDDataStoreComponent::GetValueBySlot(int32_t slot) const
{
    if (slot < 0 || static_cast<size_t>(slot) >= Values.Num())
        return nullptr;
    return &Values[static_cast<size_t>(slot)];
}

void HUDDataStoreComponent::Clear()
{
    KeyHashes.Clear();
    Keys.Clear();
    Values.Clear();
    DirtyMask.ClearAll();
    ++Version;
}

// =============================================================================
// UIBindingSystem (Zero-Alloc Cached Reflected ECS / HUDDataStore -> HUD Target)
// =============================================================================
static EHUDValueKind MapReflectedTypeNameToKind(const TEString &typeName)
{
    if (typeName == "bool")
        return EHUDValueKind::Bool;
    if (typeName == "int" || typeName == "int32" || typeName == "int32_t")
        return EHUDValueKind::Int32;
    if (typeName == "int64" || typeName == "int64_t" || typeName == "long long")
        return EHUDValueKind::Int64;
    if (typeName == "float" || typeName == "float32")
        return EHUDValueKind::Float;
    if (typeName == "double" || typeName == "float64")
        return EHUDValueKind::Double;
    if (typeName == "TEString")
        return EHUDValueKind::String;
    if (typeName == "TEColor")
        return EHUDValueKind::Color;
    return EHUDValueKind::None;
}

static bool ReadReflectedFieldFast(const void *compRaw, size_t offset, EHUDValueKind kind, uint64_t &outHash,
                                   bool hasCached, uint64_t prevHash, HUDDataValue &outValue)
{
    const void *ptr = reinterpret_cast<const void *>(reinterpret_cast<uintptr_t>(compRaw) + offset);
    switch (kind)
    {
    case EHUDValueKind::Bool:
    {
        bool b = false;
        memcpy(&b, ptr, sizeof(bool));
        const uint64_t h = b ? 0xB0010001ull : 0xB0010000ull;
        if (hasCached && h == prevHash)
            return false;
        outHash = h;
        outValue = HUDDataValue::FromBool(b);
        return true;
    }
    case EHUDValueKind::Int32:
    {
        int32_t v = 0;
        memcpy(&v, ptr, sizeof(int32_t));
        const uint64_t h = 0x1032000000000000ull | static_cast<uint32_t>(v);
        if (hasCached && h == prevHash)
            return false;
        outHash = h;
        outValue = HUDDataValue::FromInt32(v);
        return true;
    }
    case EHUDValueKind::Int64:
    {
        int64_t v = 0;
        memcpy(&v, ptr, sizeof(int64_t));
        const uint64_t h = static_cast<uint64_t>(v) ^ 0x10649E3779B97F4Aull;
        if (hasCached && h == prevHash)
            return false;
        outHash = h;
        outValue = HUDDataValue::FromInt(v);
        return true;
    }
    case EHUDValueKind::Float:
    {
        uint32_t bits = 0;
        memcpy(&bits, ptr, sizeof(uint32_t));
        const uint64_t h = 0xF032000000000000ull | static_cast<uint64_t>(bits);
        if (hasCached && h == prevHash)
            return false;
        float v = 0.0f;
        memcpy(&v, &bits, sizeof(float));
        outHash = h;
        outValue = HUDDataValue::FromFloat(v);
        return true;
    }
    case EHUDValueKind::Double:
    {
        uint64_t bits = 0;
        memcpy(&bits, ptr, sizeof(uint64_t));
        const uint64_t h = bits ^ 0xD0649E3779B97F4Aull;
        if (hasCached && h == prevHash)
            return false;
        double v = 0.0;
        memcpy(&v, &bits, sizeof(double));
        outHash = h;
        outValue = HUDDataValue::FromDouble(v);
        return true;
    }
    case EHUDValueKind::String:
    {
        const TEString *s = reinterpret_cast<const TEString *>(ptr);
        const uint64_t h = HashUIStr(*s);
        if (hasCached && h == prevHash)
            return false;
        outHash = h;
        outValue = HUDDataValue::FromString(*s);
        return true;
    }
    case EHUDValueKind::Color:
    {
        TEColor c;
        memcpy(&c, ptr, sizeof(TEColor));
        HUDDataValue dv = HUDDataValue::FromColor(c);
        const uint64_t h = dv.ComputeHash();
        if (hasCached && h == prevHash)
            return false;
        outHash = h;
        outValue = dv;
        return true;
    }
    default:
        return false;
    }
}

static void WriteReflectedFieldFast(void *compRaw, size_t offset, EHUDValueKind kind, const HUDDataValue &val)
{
    void *ptr = reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(compRaw) + offset);
    switch (kind)
    {
    case EHUDValueKind::Bool:
    {
        const bool b = val.AsBool();
        memcpy(ptr, &b, sizeof(bool));
        break;
    }
    case EHUDValueKind::Int32:
    {
        const int32_t v = static_cast<int32_t>(val.AsInt64());
        memcpy(ptr, &v, sizeof(int32_t));
        break;
    }
    case EHUDValueKind::Int64:
    {
        const int64_t v = val.AsInt64();
        memcpy(ptr, &v, sizeof(int64_t));
        break;
    }
    case EHUDValueKind::Float:
    {
        const float v = val.AsFloat();
        memcpy(ptr, &v, sizeof(float));
        break;
    }
    case EHUDValueKind::Double:
    {
        const double v = val.AsDouble();
        memcpy(ptr, &v, sizeof(double));
        break;
    }
    case EHUDValueKind::String:
    {
        *reinterpret_cast<TEString *>(ptr) = val.ToString();
        break;
    }
    case EHUDValueKind::Color:
    {
        if (val.Kind == EHUDValueKind::Color)
            memcpy(ptr, &val.ColorVal, sizeof(TEColor));
        break;
    }
    default:
        break;
    }
}

static EntityID FindEntityWithComponent(EntityManager &em, EntityID startEntity, ComponentID compID)
{
    if (startEntity != 0 && em.IsValid(startEntity) && em.GetComponentRaw(startEntity, compID) != nullptr)
        return startEntity;

    // Walk up parent hierarchy first (scoped local/parent lookup)
    EntityID cur = startEntity;
    for (int depth = 0; depth < 32 && cur != 0; ++depth)
    {
        auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
        if (em.IsValid(cur) && em.GetComponentRaw(cur, compID) != nullptr)
            return cur;
    }

    // Scene-wide fallback: first alive entity carrying compID
    EntityID found = 0;
    em.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (found == 0 && em.GetComponentRaw(id, compID) != nullptr)
                found = id;
        });
    return found;
}

static EntityID FindDataStoreEntity(EntityManager &em, EntityID startEntity, const TEString &storeName,
                                    const TEString &fieldName, int32_t &outSlot)
{
    outSlot = -1;

    auto matchStore = [&](EntityID id) -> bool
    {
        auto *st = em.GetComponent<HUDDataStoreComponent>(id);
        if (!st)
            return false;
        if (!storeName.IsEmpty() && st->StoreName != storeName)
            return false;
        const int32_t slot = st->FindSlot(fieldName);
        if (slot < 0)
            return false;
        outSlot = slot;
        return true;
    };

    // 1. Self & ancestor chain
    EntityID cur = startEntity;
    for (int depth = 0; depth < 32 && cur != 0; ++depth)
    {
        if (matchStore(cur))
            return cur;
        auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
    }

    // 2. Scene-wide HUDDataStoreComponent search
    EntityID found = 0;
    ComponentQuery<HUDDataStoreComponent> query(em);
    query.ForEach(
        [&](EntityID id, HUDDataStoreComponent &st)
        {
            if (found != 0)
                return;
            if (!storeName.IsEmpty() && st.StoreName != storeName)
                return;
            const int32_t slot = st.FindSlot(fieldName);
            if (slot >= 0)
            {
                found = id;
                outSlot = slot;
            }
        });
    return found;
}

static void ResolveBindingSource(EntityManager &em, EntityID targetEntity, HUDBindingComponent &bind)
{
    TEString compName = bind.SourceComponent;
    TEString storeName = bind.StoreName;
    TEString fieldName = bind.SourceField;

    // Support "Prefix.Field" syntax in SourceField when explicit component/store isn't separated
    if (compName.IsEmpty() && storeName.IsEmpty())
    {
        const size_t dotPos = fieldName.Find(".");
        if (dotPos != TEString::npos && dotPos > 0 && dotPos + 1 < fieldName.Length())
        {
            const TEString prefix = fieldName.Substr(0, dotPos);
            const TEString rhs = fieldName.Substr(dotPos + 1);
            if (ComponentRegistry::Get().GetMetadata(prefix) != nullptr)
                compName = prefix;
            else
                storeName = prefix;
            fieldName = rhs;
        }
    }

    // Try Reflected ECS Component source first if specified
    if (!compName.IsEmpty())
    {
        const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadata(compName);
        const TEClass *cls = TEReflectionRegistry::Get().FindClass(compName);
        if (meta && cls)
        {
            if (const TEProperty *prop = cls->FindProperty(fieldName))
            {
                const EHUDValueKind kind = MapReflectedTypeNameToKind(prop->GetTypeName());
                if (kind != EHUDValueKind::None)
                {
                    EntityID srcEnt = (bind.SourceEntity != 0 && em.IsValid(bind.SourceEntity) &&
                                       em.GetComponentRaw(bind.SourceEntity, meta->ID) != nullptr)
                                          ? bind.SourceEntity
                                          : FindEntityWithComponent(em, targetEntity, meta->ID);
                    if (srcEnt != 0)
                    {
                        bind.CachedSourceKind = EHUDSourceKind::ReflectedComponent;
                        bind.CachedSourceEntity = srcEnt;
                        bind.CachedSourceCompID = meta->ID;
                        bind.CachedFieldOffset = prop->GetOffset();
                        bind.CachedFieldKind = kind;
                        return;
                    }
                }
            }
        }
    }

    // Try HUDDataStoreComponent source
    int32_t slot = -1;
    EntityID startEnt = (bind.SourceEntity != 0 && em.IsValid(bind.SourceEntity)) ? bind.SourceEntity : targetEntity;
    EntityID storeEnt = FindDataStoreEntity(em, startEnt, storeName, fieldName, slot);
    if (storeEnt != 0 && slot >= 0)
    {
        bind.CachedSourceKind = EHUDSourceKind::DataStore;
        bind.CachedSourceEntity = storeEnt;
        bind.CachedDataSlot = slot;
    }
}

static void ResolveBindingTarget(HUDBindingComponent &bind)
{
    if (bind.TargetProperty == "Text")
    {
        bind.CachedTargetKind = EHUDTargetKind::Text;
        return;
    }
    if (bind.TargetProperty == "Value" || bind.TargetProperty == "Percent")
    {
        bind.CachedTargetKind = EHUDTargetKind::Value;
        return;
    }
    if (bind.TargetProperty == "Visible")
    {
        bind.CachedTargetKind = EHUDTargetKind::Visible;
        return;
    }
    if (bind.TargetProperty == "Label")
    {
        bind.CachedTargetKind = EHUDTargetKind::Label;
        return;
    }
    if (bind.TargetProperty == "Color")
    {
        bind.CachedTargetKind = EHUDTargetKind::Color;
        return;
    }

    const size_t dotPos = bind.TargetProperty.Find(".");
    if (dotPos != TEString::npos && dotPos > 0 && dotPos + 1 < bind.TargetProperty.Length())
    {
        const TEString compName = bind.TargetProperty.Substr(0, dotPos);
        const TEString propName = bind.TargetProperty.Substr(dotPos + 1);
        const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadata(compName);
        const TEClass *cls = TEReflectionRegistry::Get().FindClass(compName);
        if (meta && cls)
        {
            if (const TEProperty *prop = cls->FindProperty(propName))
            {
                const EHUDValueKind kind = MapReflectedTypeNameToKind(prop->GetTypeName());
                if (kind != EHUDValueKind::None)
                {
                    bind.CachedTargetKind = EHUDTargetKind::ReflectedGeneric;
                    bind.CachedTargetCompID = meta->ID;
                    bind.CachedTargetOffset = prop->GetOffset();
                    bind.CachedTargetFieldKind = kind;
                }
            }
        }
    }
}

HUDDataValue UIBindingSystem::ApplyBindingOp(const HUDBindingComponent &bind, const HUDDataValue &rawVal)
{
    switch (bind.Op)
    {
    case EUIBindingOp::Direct:
        return rawVal;
    case EUIBindingOp::ToText:
        return HUDDataValue::FromString(rawVal.ToString());
    case EUIBindingOp::FormatText:
    {
        const TEString valStr = rawVal.ToString();
        if (bind.FormatPattern.IsEmpty())
            return HUDDataValue::FromString(valStr);
        TEString out = bind.FormatPattern;
        const size_t pos = out.Find("{0}");
        if (pos != TEString::npos)
            out = out.Substr(0, pos) + valStr + out.Substr(pos + 3);
        else
            out += valStr;
        return HUDDataValue::FromString(out);
    }
    case EUIBindingOp::InvertBool:
        return HUDDataValue::FromBool(!rawVal.AsBool());
    case EUIBindingOp::BoolToVisible:
        return HUDDataValue::FromBool(rawVal.AsBool());
    case EUIBindingOp::Normalize:
    {
        const float denom = (Abs(bind.ParamA) > 0.00001f) ? bind.ParamA : 100.0f;
        return HUDDataValue::FromFloat(Clamp(rawVal.AsFloat() / denom, 0.0f, 1.0f));
    }
    case EUIBindingOp::Negate:
        return HUDDataValue::FromFloat(-rawVal.AsFloat());
    case EUIBindingOp::ScaleOffset:
        return HUDDataValue::FromFloat(rawVal.AsFloat() * bind.ParamA + bind.ParamB);
    case EUIBindingOp::Clamp:
        return HUDDataValue::FromFloat(Clamp(rawVal.AsFloat(), bind.ParamA, bind.ParamB));
    default:
        return rawVal;
    }
}

void UIBindingSystem::EvaluateBinding(EntityManager &em, uint64_t targetEntity, HUDBindingComponent &bind)
{
    if (bind.SourceField.IsEmpty() || bind.TargetProperty.IsEmpty())
        return;

    if (bind.CachedSourceKind == EHUDSourceKind::Unresolved)
        ResolveBindingSource(em, targetEntity, bind);
    if (bind.CachedSourceKind == EHUDSourceKind::Unresolved)
        return;

    if (bind.CachedTargetKind == EHUDTargetKind::Unresolved)
        ResolveBindingTarget(bind);
    if (bind.CachedTargetKind == EHUDTargetKind::Unresolved)
        return;

    HUDDataValue rawVal;
    if (bind.CachedSourceKind == EHUDSourceKind::ReflectedComponent)
    {
        const void *compRaw = em.GetComponentRaw(bind.CachedSourceEntity, bind.CachedSourceCompID);
        if (!compRaw)
        {
            bind.InvalidateCache();
            return;
        }
        uint64_t nextHash = 0;
        if (!ReadReflectedFieldFast(compRaw, bind.CachedFieldOffset, bind.CachedFieldKind, nextHash,
                                    bind.HasCachedValue, bind.LastValueHash, rawVal))
            return; // Unchanged: 0 heap allocations, 0 reflection lookups
        bind.LastValueHash = nextHash;
        bind.HasCachedValue = true;
    }
    else if (bind.CachedSourceKind == EHUDSourceKind::DataStore)
    {
        auto *store = em.GetComponent<HUDDataStoreComponent>(bind.CachedSourceEntity);
        if (!store)
        {
            bind.InvalidateCache();
            return;
        }
        if (bind.HasCachedValue && store->Version == bind.LastDataStoreVersion)
            return; // Store unchanged: single integer compare, 0 allocations

        const HUDDataValue *slotVal = store->GetValueBySlot(bind.CachedDataSlot);
        if (!slotVal)
        {
            bind.InvalidateCache();
            return;
        }
        const uint64_t nextHash = slotVal->ComputeHash();
        bind.LastDataStoreVersion = store->Version;
        if (bind.HasCachedValue && nextHash == bind.LastValueHash)
            return; // Other key in store changed, this slot unchanged
        bind.LastValueHash = nextHash;
        bind.HasCachedValue = true;
        rawVal = *slotVal;
    }

    const HUDDataValue outVal = ApplyBindingOp(bind, rawVal);

    switch (bind.CachedTargetKind)
    {
    case EHUDTargetKind::Text:
    {
        if (auto *txt = em.GetComponent<HUDTextComponent>(targetEntity))
        {
            if (bind.Op == EUIBindingOp::Direct && !bind.FormatPattern.IsEmpty())
            {
                const TEString valStr = outVal.ToString();
                TEString formatted = bind.FormatPattern;
                const size_t pos = formatted.Find("{0}");
                if (pos != TEString::npos)
                    formatted = formatted.Substr(0, pos) + valStr + formatted.Substr(pos + 3);
                txt->Text = formatted;
            }
            else
            {
                txt->Text = outVal.ToString();
            }
        }
        break;
    }
    case EHUDTargetKind::Value:
    {
        if (auto *gauge = em.GetComponent<HUDGaugeComponent>(targetEntity))
            gauge->Value = outVal.AsFloat();
        break;
    }
    case EHUDTargetKind::Visible:
    {
        if (auto *rect = em.GetComponent<HUDRectComponent>(targetEntity))
            rect->Visible = outVal.AsBool();
        break;
    }
    case EHUDTargetKind::Label:
    {
        if (auto *btn = em.GetComponent<HUDButtonComponent>(targetEntity))
            btn->Label = outVal.ToString();
        break;
    }
    case EHUDTargetKind::Color:
    {
        if (outVal.Kind == EHUDValueKind::Color)
        {
            if (auto *img = em.GetComponent<HUDImageComponent>(targetEntity))
                img->Tint = outVal.ColorVal;
            if (auto *txt = em.GetComponent<HUDTextComponent>(targetEntity))
                txt->Color = outVal.ColorVal;
            if (auto *gauge = em.GetComponent<HUDGaugeComponent>(targetEntity))
                gauge->FillColor = outVal.ColorVal;
        }
        break;
    }
    case EHUDTargetKind::ReflectedGeneric:
    {
        if (void *dstRaw = em.GetComponentRaw(targetEntity, bind.CachedTargetCompID))
            WriteReflectedFieldFast(dstRaw, bind.CachedTargetOffset, bind.CachedTargetFieldKind, outVal);
        break;
    }
    default:
        break;
    }
}

void UIBindingSystem::PushDataStoreToLayout(const HUDDataStoreComponent &store, TimeHUDLayout &layout, bool dirtyOnly)
{
    auto pushSlot = [&](uint32_t slotIdx)
    {
        if (slotIdx >= store.Keys.Num())
            return;
        const TEString &key = store.Keys[slotIdx];
        const HUDDataValue &val = store.Values[slotIdx];
        switch (val.Kind)
        {
        case EHUDValueKind::Bool:
            layout.SetBool(key, val.AsBool());
            break;
        case EHUDValueKind::Int32:
        case EHUDValueKind::Int64:
            layout.SetInt(key, static_cast<int32_t>(val.AsInt64()));
            break;
        case EHUDValueKind::Float:
        case EHUDValueKind::Double:
            layout.SetFloat(key, val.AsFloat());
            break;
        case EHUDValueKind::String:
            layout.SetText(key, val.StringVal);
            break;
        case EHUDValueKind::Color:
            layout.SetColor(key, val.ColorVal);
            break;
        default:
            break;
        }
    };

    if (dirtyOnly)
    {
        if (!store.DirtyMask.IsAnySet())
            return;
        store.DirtyMask.ForEachSetBit(pushSlot);
    }
    else
    {
        for (uint32_t i = 0; i < static_cast<uint32_t>(store.Keys.Num()); ++i)
            pushSlot(i);
    }
}

void UIBindingSystem::Update(EntityManager &em)
{
    ComponentQuery<HUDBindingComponent> singleQuery(em);
    singleQuery.ForEach([&em](EntityID id, HUDBindingComponent &bind) { EvaluateBinding(em, id, bind); });

    ComponentQuery<HUDBindingListComponent> listQuery(em);
    listQuery.ForEach(
        [&em](EntityID id, HUDBindingListComponent &list)
        {
            for (size_t i = 0; i < list.Bindings.Num(); ++i)
                EvaluateBinding(em, id, list.Bindings[i]);
        });
}

// =============================================================================
// UILayoutSystem (Anchor + Pivot + Parent Chain -> ScreenRect)
// =============================================================================
static UIRect ResolveSingleRect(const HUDRectComponent &rc, const UIRect &parentRect, float scale)
{
    const float x0 = parentRect.X + rc.AnchorMin.x * parentRect.W + rc.Offset.x * scale;
    const float y0 = parentRect.Y + rc.AnchorMin.y * parentRect.H + rc.Offset.y * scale;
    const float x1 = parentRect.X + rc.AnchorMax.x * parentRect.W - rc.Padding.z * scale;
    const float y1 = parentRect.Y + rc.AnchorMax.y * parentRect.H - rc.Padding.w * scale;

    const bool hPinned = (rc.AnchorMin.x == rc.AnchorMax.x);
    const bool vPinned = (rc.AnchorMin.y == rc.AnchorMax.y);

    UIRect out{};
    if (hPinned)
    {
        out.W = rc.Size.x * scale;
        out.X = x0 - rc.Pivot.x * out.W;
    }
    else
    {
        out.W = Max(0.0f, x1 - x0);
        out.X = x0;
    }

    if (vPinned)
    {
        out.H = rc.Size.y * scale;
        out.Y = y0 - rc.Pivot.y * out.H;
    }
    else
    {
        out.H = Max(0.0f, y1 - y0);
        out.Y = y0;
    }
    return out;
}

void UILayoutSystem::Update(EntityManager &em, const UIRect &viewportRect)
{
    float scale = 1.0f;
    ComponentQuery<HUDCanvasComponent> canvasQuery(em);
    canvasQuery.ForEach(
        [&viewportRect, &scale](EntityID, HUDCanvasComponent &canvas)
        {
            if (canvas.Visible && canvas.Active && canvas.ScaleMode == EUIScaleMode::ScaleWithViewport &&
                canvas.ReferenceSize.y > 0.0f && viewportRect.H > 0.0f)
            {
                scale = viewportRect.H / canvas.ReferenceSize.y;
            }
        });

    ComponentQuery<HUDRectComponent> rectQuery(em);
    rectQuery.ForEach(
        [&em, &viewportRect, scale](EntityID id, HUDRectComponent &rc)
        {
            UIRect parentRect = viewportRect;
            if (auto *tc = em.GetComponent<TransformComponent>(id))
            {
                if (tc->Parent != 0)
                {
                    if (auto *parentRC = em.GetComponent<HUDRectComponent>(tc->Parent))
                    {
                        if (parentRC->ScreenRect.W > 0.0f && parentRC->ScreenRect.H > 0.0f)
                            parentRect = parentRC->ScreenRect;
                    }
                }
            }
            rc.ScreenRect = ResolveSingleRect(rc, parentRect, scale);
            rc.DirtyFlags = 0u;
        });
}

// =============================================================================
// UIAnimSystem (ForgeAnim Exponential Decay & Spring Dynamics)
// =============================================================================
void UIAnimSystem::Update(EntityManager &em, TimeHUDAnim &animTable, float dt, uint64_t frameIndex)
{
    animTable.BeginFrame(frameIndex);
    ComponentQuery<HUDAnimComponent> query(em);
    query.ForEach(
        [&em, &animTable, dt](EntityID id, HUDAnimComponent &anim)
        {
            if (!anim.Playing)
                return;

            const TEString key =
                anim.AnimId.IsEmpty() ? (TEString("UIAnim_") + TEString::FromInt64(static_cast<uint64_t>(id))) : anim.AnimId;
            if (anim.Curve == static_cast<uint32_t>(TimeHUDAnimCurve::CritDampedSpring))
                anim.CurrentValue = animTable.SpringFloat(key, anim.TargetValue, anim.DurationOrSpeed, 1.0f, dt);
            else
                anim.CurrentValue = animTable.AnimateFloat(key, anim.TargetValue, anim.DurationOrSpeed, dt);

            if (anim.TargetField == static_cast<uint32_t>(TimeHUDAnimField::RadialProgress) ||
                anim.TargetField == static_cast<uint32_t>(TimeHUDAnimField::WidthFrac))
            {
                if (auto *gauge = em.GetComponent<HUDGaugeComponent>(id))
                    gauge->Value = anim.CurrentValue;
            }
            else if (anim.TargetField == static_cast<uint32_t>(TimeHUDAnimField::Opacity))
            {
                if (auto *img = em.GetComponent<HUDImageComponent>(id))
                    img->Tint.a = Clamp(anim.CurrentValue, 0.0f, 1.0f);
                if (auto *txt = em.GetComponent<HUDTextComponent>(id))
                    txt->Color.a = Clamp(anim.CurrentValue, 0.0f, 1.0f);
            }
        });
}

// =============================================================================
// UINavSystem (ForgeNav Spatial Focus Navigation + Pure-ECS Modal Screen Stack)
// =============================================================================
static void SetScreenEntityActive(EntityManager &em, uint64_t screenEntity, bool active)
{
    if (screenEntity == 0 || !em.IsValid(screenEntity))
        return;
    if (auto *rc = em.GetComponent<HUDRectComponent>(screenEntity))
        rc->Visible = active;
    if (auto *cv = em.GetComponent<HUDCanvasComponent>(screenEntity))
    {
        cv->Visible = active;
        cv->Active = active;
    }
}

void UINavSystem::PushScreen(EntityManager &em, uint64_t hostCanvasEntity, uint64_t screenEntity)
{
    if (hostCanvasEntity == 0 || screenEntity == 0 || !em.IsValid(hostCanvasEntity) || !em.IsValid(screenEntity))
        return;
    auto *host = em.GetComponent<HUDCanvasComponent>(hostCanvasEntity);
    if (!host)
        return;

    if (!host->ScreenStack.IsEmpty())
        SetScreenEntityActive(em, host->ScreenStack[host->ScreenStack.Num() - 1], false);

    host->ScreenStack.Add(screenEntity);
    SetScreenEntityActive(em, screenEntity, true);
}

uint64_t UINavSystem::PopScreen(EntityManager &em, uint64_t hostCanvasEntity)
{
    if (hostCanvasEntity == 0 || !em.IsValid(hostCanvasEntity))
        return 0;
    auto *host = em.GetComponent<HUDCanvasComponent>(hostCanvasEntity);
    if (!host || host->ScreenStack.IsEmpty())
        return 0;

    const uint64_t popped = host->ScreenStack[host->ScreenStack.Num() - 1];
    host->ScreenStack.RemoveAt(host->ScreenStack.Num() - 1);
    SetScreenEntityActive(em, popped, false);

    if (!host->ScreenStack.IsEmpty())
        SetScreenEntityActive(em, host->ScreenStack[host->ScreenStack.Num() - 1], true);

    return popped;
}

uint64_t UINavSystem::GetActiveScreen(const EntityManager &em, uint64_t hostCanvasEntity)
{
    if (hostCanvasEntity == 0 || !em.IsValid(hostCanvasEntity))
        return 0;
    const auto *host = em.GetComponent<HUDCanvasComponent>(hostCanvasEntity);
    if (!host || host->ScreenStack.IsEmpty())
        return 0;
    return host->ScreenStack[host->ScreenStack.Num() - 1];
}

size_t UINavSystem::GetScreenStackDepth(const EntityManager &em, uint64_t hostCanvasEntity)
{
    if (hostCanvasEntity == 0 || !em.IsValid(hostCanvasEntity))
        return 0;
    const auto *host = em.GetComponent<HUDCanvasComponent>(hostCanvasEntity);
    return host ? host->ScreenStack.Num() : 0;
}

void UINavSystem::ClearScreenStack(EntityManager &em, uint64_t hostCanvasEntity)
{
    if (hostCanvasEntity == 0 || !em.IsValid(hostCanvasEntity))
        return;
    auto *host = em.GetComponent<HUDCanvasComponent>(hostCanvasEntity);
    if (!host)
        return;
    for (size_t i = 0; i < host->ScreenStack.Num(); ++i)
        SetScreenEntityActive(em, host->ScreenStack[i], false);
    host->ScreenStack.Clear();
}

void UINavSystem::Update(EntityManager &em, TimeHUDNav &nav)
{
    nav.BeginFrame();
    const uint64_t focusedId = nav.GetFocusedID();
    ComponentQuery<HUDNavComponent> query(em);
    query.ForEach(
        [&em, &nav, focusedId](EntityID id, HUDNavComponent &navComp)
        {
            if (!navComp.Focusable)
                return;
            auto *rc = em.GetComponent<HUDRectComponent>(id);
            if (!rc || !rc->Visible)
                return;
            const uint64_t itemId = static_cast<uint64_t>(id);
            nav.RegisterFocusable(itemId, rc->ScreenRect);
            navComp.Focused = (focusedId == itemId);
        });
}

uint64_t UINavSystem::Navigate(EntityManager &em, TimeHUDNav &nav, TimeHUDNavDir dir)
{
    const uint64_t cur = nav.GetFocusedID();
    if (cur != 0)
    {
        if (auto *curNav = em.GetComponent<HUDNavComponent>(static_cast<EntityID>(cur)))
        {
            uint64_t explicitTarget = 0;
            switch (dir)
            {
            case TimeHUDNavDir::Up:
                explicitTarget = curNav->NavUpEntity;
                break;
            case TimeHUDNavDir::Down:
                explicitTarget = curNav->NavDownEntity;
                break;
            case TimeHUDNavDir::Left:
                explicitTarget = curNav->NavLeftEntity;
                break;
            case TimeHUDNavDir::Right:
                explicitTarget = curNav->NavRightEntity;
                break;
            default:
                break;
            }
            if (explicitTarget != 0)
            {
                nav.SetFocusedID(explicitTarget);
                return explicitTarget;
            }
        }
    }
    return nav.MoveFocus(cur, dir);
}

// =============================================================================
// UIRenderSystem (TimeHUDScene D-GUI + TimeHUDLayout + Pure-ECS Entities)
// =============================================================================
struct SortedUIEntity
{
    EntityID ID = 0;
    int32_t ZOrder = 0;
};

static bool IsEntityHierarchyVisible(EntityManager &em, EntityID id)
{
    EntityID cur = id;
    for (int depth = 0; depth < 32 && cur != 0; ++depth)
    {
        if (auto *rc = em.GetComponent<HUDRectComponent>(cur))
        {
            if (!rc->Visible)
                return false;
        }
        if (auto *cv = em.GetComponent<HUDCanvasComponent>(cur))
        {
            if (!cv->Visible || !cv->Active)
                return false;
        }
        auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
    }
    return true;
}

void UIRenderSystem::Render(EntityManager &em, const UIRect &viewportRect, TimeHUDScene &sharedScene, TimeHUDNav &nav,
                            float elapsedTimeSeconds)
{
    TimeHUD::PushViewportClip(viewportRect);

    // 1. Render CanvasLayerComponents sorted by LayerOrder (D-GUI Scene + TimeHUDLayout)
    struct CanvasEntry
    {
        CanvasLayerComponent *Comp = nullptr;
        int32_t Order = 0;
    };
    TEArray<CanvasEntry> canvases;
    ComponentQuery<CanvasLayerComponent> canvasQuery(em);
    canvasQuery.ForEach(
        [&canvases](EntityID, CanvasLayerComponent &cl)
        {
            if (cl.Visible)
                canvases.Add({&cl, cl.LayerOrder});
        });
    canvases.StableSortBy([](const CanvasEntry &a, const CanvasEntry &b) { return a.Order < b.Order; });
    for (size_t i = 0; i < canvases.Num(); ++i)
        canvases[i].Comp->Draw();

    // 2. Collect visible pure-ECS UI entities sorted by ZOrder
    TEArray<SortedUIEntity> sorted;
    ComponentQuery<HUDRectComponent> rectQuery(em);
    rectQuery.ForEach(
        [&em, &sorted](EntityID id, HUDRectComponent &rc)
        {
            if (rc.Visible && IsEntityHierarchyVisible(em, id))
                sorted.Add({id, rc.ZOrder});
        });
    sorted.StableSortBy([](const SortedUIEntity &a, const SortedUIEntity &b) { return a.ZOrder < b.ZOrder; });

    const UIDrawList dl = TimeHUD::GetDrawList();
    const TEVector2 mousePos = TimeHUD::GetMousePos();
    const bool mouseDown = TimeHUD::IsMouseDown(0);
    const bool mouseClicked = TimeHUD::IsMouseClicked(0);

    bool usedGpuScene = false;
    for (size_t i = 0; i < sorted.Num(); ++i)
    {
        const EntityID id = sorted[i].ID;
        auto *rc = em.GetComponent<HUDRectComponent>(id);
        if (!rc)
            continue;
        const UIRect &r = rc->ScreenRect;
        const TEVector2 pMin(r.X, r.Y);
        const TEVector2 pMax(r.X + r.W, r.Y + r.H);

        // HUDImageComponent (9-slice / textured quad / SDF rounded rect or GPU-retained slot)
        if (auto *img = em.GetComponent<HUDImageComponent>(id))
        {
            if (img->TextureHandle != 0)
            {
                if (img->NineSliceBordersPx.x > 0.0f || img->NineSliceBordersPx.y > 0.0f ||
                    img->NineSliceBordersPx.z > 0.0f || img->NineSliceBordersPx.w > 0.0f)
                {
                    TimeHUDNineSlice::Draw(img->TextureHandle, r, img->NineSliceBordersPx, img->TextureSize, img->Tint);
                }
                else
                {
                    dl.AddImage(img->TextureHandle, pMin, pMax, img->UVMin, img->UVMax, img->Tint);
                }
            }
            else if (auto *slot = em.GetComponent<HUDSlotComponent>(id); slot && slot->UseGpuScene)
            {
                if (slot->SceneSlot == TIME_HUD_INVALID_SLOT)
                    slot->SceneSlot = sharedScene.AllocSlot();
                if (slot->SceneSlot != TIME_HUD_INVALID_SLOT)
                {
                    sharedScene.WriteRoundedRect(slot->SceneSlot, pMin, TEVector2(r.W, r.H), img->Rounding, img->Tint);
                    usedGpuScene = true;
                }
            }
            else
            {
                dl.AddRectFilled(pMin, pMax, img->Tint, img->Rounding);
            }
        }

        // HUDGaugeComponent (LinearBar / RadialArc / Ring)
        if (auto *gauge = em.GetComponent<HUDGaugeComponent>(id))
        {
            const float frac = gauge->NormalizedFraction();
            if (gauge->Kind == EUIGaugeKind::LinearBar)
            {
                dl.AddRectFilled(pMin, pMax, gauge->TrackColor, gauge->CornerRadius);
                if (frac > 0.001f)
                {
                    const float fillW = Max(gauge->CornerRadius * 2.0f, r.W * frac);
                    dl.AddRectFilled(pMin, TEVector2(r.X + Min(r.W, fillW), pMax.y), gauge->FillColor,
                                     gauge->CornerRadius);
                }
            }
            else
            {
                const float radius = Min(r.W, r.H) * 0.5f;
                const TEVector2 center(r.X + r.W * 0.5f, r.Y + r.H * 0.5f);
                const float innerFrac = (gauge->Kind == EUIGaugeKind::Ring) ? gauge->InnerRadiusFrac : 0.0f;
                dl.AddRadialGauge(center, radius, 1.0f, innerFrac, gauge->StartAngleRad, gauge->TrackColor,
                                  gauge->Clockwise);
                if (frac > 0.001f)
                    dl.AddRadialGauge(center, radius, frac, innerFrac, gauge->StartAngleRad, gauge->FillColor,
                                      gauge->Clockwise);
            }
        }

        // HUDButtonComponent (hit-test + 9-slice skin / SDF styling + label + GameplayMessageBus event)
        if (auto *btn = em.GetComponent<HUDButtonComponent>(id))
        {
            btn->WasClicked = false;
            const bool hovered = btn->Enabled && r.Contains(mousePos);
            if (!btn->Enabled)
                btn->State = EUIButtonVisualState::Disabled;
            else if (hovered && mouseDown)
                btn->State = EUIButtonVisualState::Pressed;
            else if (hovered)
                btn->State = EUIButtonVisualState::Hovered;
            else
                btn->State = EUIButtonVisualState::Normal;

            if (hovered && mouseClicked)
            {
                btn->WasClicked = true;
                if (!btn->OnClickAction.IsEmpty())
                {
                    GameplayMessagePayload payload;
                    payload.SetInt("EntityID", static_cast<int64>(id));
                    payload.SetString("Action", btn->OnClickAction);
                    payload.SetString("Label", btn->Label);
                    GameplayMessageBus::Get().Broadcast(btn->OnClickAction, payload);
                }
            }

            const UINineSlice *activeSkin = &btn->NormalSkin;
            if (btn->State == EUIButtonVisualState::Pressed && btn->PressedSkin.IsValid())
                activeSkin = &btn->PressedSkin;
            else if (btn->State == EUIButtonVisualState::Hovered && btn->HoverSkin.IsValid())
                activeSkin = &btn->HoverSkin;

            if (activeSkin->IsValid())
            {
                TimeHUDNineSlice::Draw(*activeSkin, r);
            }
            else
            {
                TEColor fill = btn->NormalColor;
                if (btn->State == EUIButtonVisualState::Pressed)
                    fill = btn->PressedColor;
                else if (btn->State == EUIButtonVisualState::Hovered)
                    fill = btn->HoverColor;
                else if (btn->State == EUIButtonVisualState::Disabled)
                    fill.a *= 0.45f;
                dl.AddRoundedRectWithBorder(pMin, pMax, btn->Rounding, fill, 1.0f, btn->BorderColor);
            }

            if (!btn->Label.IsEmpty())
            {
                const TEVector2 tSz = TimeHUDFont::MeasureText(btn->Label, 13.5f);
                const TEVector2 tPos(r.X + (r.W - tSz.x) * 0.5f, r.Y + (r.H - tSz.y) * 0.5f);
                TimeHUDFont::DrawText(tPos, btn->Label, 13.5f, btn->TextColor);
            }
        }

        // HUDTextComponent (honors FontPath + FontSize via TimeHUDFont)
        if (auto *txt = em.GetComponent<HUDTextComponent>(id))
        {
            if (!txt->FontPath.IsEmpty() && txt->FontPath != txt->CachedFontPath)
            {
                txt->CachedFont = TimeHUDFont::LoadFromFile(txt->FontPath, txt->FontSize);
                txt->CachedFontPath = txt->FontPath;
            }
            if (!txt->Text.IsEmpty())
            {
                const TEVector2 tSz = TimeHUDFont::MeasureText(txt->Text, txt->FontSize, txt->CachedFont);
                float tx = r.X;
                float ty = r.Y;
                if (txt->HAlign == EUITextHAlign::Center)
                    tx = r.X + (r.W - tSz.x) * 0.5f;
                else if (txt->HAlign == EUITextHAlign::Right)
                    tx = r.X + r.W - tSz.x;
                if (txt->VAlign == EUITextVAlign::Center)
                    ty = r.Y + (r.H - tSz.y) * 0.5f;
                else if (txt->VAlign == EUITextVAlign::Bottom)
                    ty = r.Y + r.H - tSz.y;
                TimeHUDFont::DrawText(TEVector2(tx, ty), txt->Text, txt->FontSize, txt->Color, txt->CachedFont);
            }
        }

        // HUDNavComponent focus ring
        if (auto *navComp = em.GetComponent<HUDNavComponent>(id))
        {
            if (navComp->Focused && navComp->ShowFocusRing)
                nav.DrawFocusRing(r, 6.0f);
        }

        // HUDSemanticsComponent (0 cost when semantics disabled)
        if (TimeHUDSemantics::IsEnabled())
        {
            if (auto *sem = em.GetComponent<HUDSemanticsComponent>(id))
            {
                TimeHUDSemantics::EmitNode(static_cast<uint64_t>(id), 0u, static_cast<TimeHUDSemanticRole>(sem->Role),
                                           r, sem->Label);
            }
        }
    }

    if (usedGpuScene || sharedScene.ActiveSpan() > 0)
        sharedScene.SyncAndRender(elapsedTimeSeconds);

    TimeHUD::PopViewportClip();
}

// =============================================================================
// UISystemPipeline
// =============================================================================
void UISystemPipeline::Tick(Scene &scene, float dt)
{
    auto &state = GetUISystemState();
    state.FrameCounter++;
    state.ElapsedTime += dt;

    EntityManager &em = scene.GetEntityManager();

    // Sync CanvasLayerComponents + push dirty HUDDataStoreComponent fields into loaded TimeHUDLayouts
    ComponentQuery<CanvasLayerComponent> canvasQuery(em);
    canvasQuery.ForEach(
        [&em, dt](EntityID id, CanvasLayerComponent &cl)
        {
            cl.Tick(dt);
            if (cl.Visible && cl.HasHUDLayout())
            {
                if (auto *store = em.GetComponent<HUDDataStoreComponent>(id); store && store->IsDirty())
                    UIBindingSystem::PushDataStoreToLayout(*store, *cl.GetHUDLayout(), true);
            }
        });

    // Tick pure-ECS gameplay UI systems
    UIBindingSystem::Update(em);
    UIAnimSystem::Update(em, state.AnimTable, dt, state.FrameCounter);

    // Clear dirty bits on data stores after layouts and bindings consumed them
    ComponentQuery<HUDDataStoreComponent> storeQuery(em);
    storeQuery.ForEach([](EntityID, HUDDataStoreComponent &st) { st.ClearDirty(); });
}

void UISystemPipeline::Render(Scene &scene, const UIRect &viewportRect)
{
    auto &state = GetUISystemState();
    EntityManager &em = scene.GetEntityManager();
    UILayoutSystem::Update(em, viewportRect);
    UINavSystem::Update(em, state.NavSystem);
    UIRenderSystem::Render(em, viewportRect, state.SharedScene, state.NavSystem, state.ElapsedTime);
}

void UISystemPipeline::TickAndRender(Scene &scene, float dt, const UIRect &viewportRect)
{
    Tick(scene, dt);
    Render(scene, viewportRect);
}

TimeHUDNav &UISystemPipeline::GetNav() { return GetUISystemState().NavSystem; }
TimeHUDScene &UISystemPipeline::GetSharedHUDScene() { return GetUISystemState().SharedScene; }

void UISystemPipeline::ResetRuntimeState()
{
    auto &state = GetUISystemState();
    state.AnimTable.Reset();
    state.NavSystem.Reset();
    state.SharedScene.Clear();
    state.FrameCounter = 0;
    state.ElapsedTime = 0.0f;
}

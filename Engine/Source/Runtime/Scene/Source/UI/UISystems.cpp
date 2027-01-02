#include "PreRequisites.h"
#include "UI/UISystems.hpp"
#include "UI/UIMaterialRenderer.hpp"
#include "AssetManager.hpp"
#include "CanvasLayerComponent.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TESet.hpp"
#include "InputRouting.hpp"
#include "Plugin/GameplayMessageBus.hpp"
#include "Project/Project.hpp"
#include "Reflection/TEReflection.hpp"
#include "RenderCommand.hpp"
#include "RendererAPI.hpp"
#include "Scene.hpp"
#include "SceneManager.hpp"
#include "TagComponent.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Texture.hpp"
#include "TransformComponent.hpp"
#include "UIAsset.hpp"
#include "UIDPIScaler.hpp"
#include "UIWidgetComponent.hpp"
#include "Utils/TEFileSystem.hpp"

// =============================================================================
// Shared Runtime State for Pure-ECS Gameplay HUD Pipeline
// =============================================================================
struct HUDScriptRuntimeEntry
{
    TERef<TScriptInstance> Instance;
    TEString LoadedSource;
    TEString LoadedAssetPath;
    uint64_t LastStoreVersion = 0;
    bool ReadyDispatched = false;
};

struct PendingUIFontRequest
{
    TEString Key;
    TEString TTFPath;
    float PixelSize = 14.0f;
};

struct UISystemRuntimeState
{
    TEMutex AssetMutex;
    uint64_t AssetCacheGeneration = 0;

    TimeHUDAnim AnimTable;
    TimeHUDNav NavSystem;
    TimeHUDScene SharedScene;
    bool PendingSceneSync = false;
    float PendingSceneTime = 0.0f;

    TEMap<TEString, TERef<Texture>> TextureCache;
    TESet<TEString> PendingTextureLoads;
    TEArray<TERef<Texture>> RetiredTextures;

    TEMap<TEString, TEString> FontAssetToTTF;
    TEMap<TEString, UIFontHandle> FontHandleCache;
    TEMap<TEString, PendingUIFontRequest> PendingFontLoads;
    TEArray<UIFontHandle> RetiredFonts;

    TEMap<uint64_t, HUDScriptRuntimeEntry> ScriptInstances;
    TEMap<uint64_t, TEString> StackedScreenPaths;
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

static TEString ResolveUIResourcePath(const TEString &rawPath)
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

// WidgetThread-safe: never performs GPU texture loads or AssetManager::LoadAsset inline.
static TERef<Texture> LoadCachedUITexture(const TEString &rawPath)
{
    if (rawPath.IsEmpty() || RendererAPI::GetAPI() == GraphicsAPI::None)
        return nullptr;

    auto &state = GetUISystemState();
    TELockGuard<TEMutex> lock(state.AssetMutex);
    if (auto *existing = state.TextureCache.Find(rawPath))
        return *existing;

    state.PendingTextureLoads.Add(rawPath);
    return nullptr;
}

static TEString ResolveFontTTFPath(const TEString &rawPath)
{
    if (rawPath.IsEmpty())
        return "";
    auto &state = GetUISystemState();
    {
        TELockGuard<TEMutex> lock(state.AssetMutex);
        if (const TEString *cached = state.FontAssetToTTF.Find(rawPath))
            return *cached;
    }

    const TEString resolved = ResolveUIResourcePath(rawPath);
    TEString finalTTF = resolved;
    if (resolved.EndsWith(".teasset") && TEFileSystem::Exists(resolved))
    {
        TEString extracted;
        TEFileSystem::ForEachLine(resolved,
                                  [&extracted](const TEString &line)
                                  {
                                      const TEString t = line.Trim();
                                      if (t.StartsWith("SourcePath: "))
                                      {
                                          extracted = t.Mid(12).Trim();
                                          return false;
                                      }
                                      return true;
                                  });
        if (!extracted.IsEmpty())
        {
            if (TEFileSystem::Exists(extracted))
            {
                finalTTF = extracted;
            }
            else
            {
                const TEString sibling = resolved.GetParentPath() / extracted.GetFilename();
                finalTTF = TEFileSystem::Exists(sibling) ? sibling : ResolveUIResourcePath(extracted);
            }
        }
    }

    TELockGuard<TEMutex> lock(state.AssetMutex);
    state.FontAssetToTTF[rawPath] = finalTTF;
    return finalTTF;
}

// WidgetThread-safe: only reads cached handles and enqueues font atlas baking for RenderThread.
static UIFontHandle EnsureUIFontLoaded(const TEString &fontPath, float fontSize, UIFontHandle &cachedFont,
                                       TEString &cachedFontPath, float &cachedFontSize)
{
    if (fontPath.IsEmpty() || RendererAPI::GetAPI() == GraphicsAPI::None)
        return UI_DEFAULT_FONT;
    const float clampedSize = Max(6.0f, fontSize);
    if (fontPath == cachedFontPath && Abs(clampedSize - cachedFontSize) <= 0.25f && cachedFont != UI_DEFAULT_FONT)
        return cachedFont;

    const TEString ttf = ResolveFontTTFPath(fontPath);
    if (ttf.IsEmpty())
        return UI_DEFAULT_FONT;

    const int32_t quantizedPx = static_cast<int32_t>(clampedSize + 0.5f);
    const TEString fontKey = ttf + "#" + TEString::FromInt(quantizedPx);

    auto &state = GetUISystemState();
    TELockGuard<TEMutex> lock(state.AssetMutex);
    if (const UIFontHandle *existing = state.FontHandleCache.Find(fontKey))
    {
        cachedFont = *existing;
        cachedFontPath = fontPath;
        cachedFontSize = clampedSize;
        return *existing;
    }

    PendingUIFontRequest &req = state.PendingFontLoads[fontKey];
    req.Key = fontKey;
    req.TTFPath = ttf;
    req.PixelSize = static_cast<float>(quantizedPx);
    return UI_DEFAULT_FONT;
}

static void EnsureButtonSkinLoaded(const TEString &path, const TEVector4 &sliceBorders, UINineSlice &outSlice)
{
    if (path.IsEmpty())
        return;
    if (TERef<Texture> tex = LoadCachedUITexture(path))
    {
        outSlice.Texture = static_cast<UITextureID>(tex->GetRendererID());
        outSlice.BorderPx = sliceBorders;
        const float w = static_cast<float>(tex->GetWidth());
        const float h = static_cast<float>(tex->GetHeight());
        if (w > 0.0f && h > 0.0f)
        {
            outSlice.BorderUV =
                TEVector4(sliceBorders.x / w, sliceBorders.y / h, sliceBorders.z / w, sliceBorders.w / h);
        }
    }
}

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
// UILayoutSystem (Per-Canvas DPI + Depth Sort + HUDLayoutGroup + SizeToContent)
// =============================================================================
float UILayoutSystem::ComputeCanvasScale(const HUDCanvasComponent &canvas, const UIRect &viewportRect)
{
    if (canvas.ScaleMode == EUIScaleMode::PixelPerfect)
        return 1.0f;
    UIDPIScaleSettings settings;
    settings.ReferenceResolution = canvas.ReferenceSize;
    settings.ScaleRule = canvas.ScaleRule;
    return UIDPIScaler::ComputeScale(viewportRect.W, viewportRect.H, settings);
}

static float ResolveEntityCanvasScale(EntityManager &em, EntityID id, const UIRect &viewportRect)
{
    // Always use the outermost (root) visible/active HUDCanvasComponent so nested sub-widgets
    // inherit the host screen's DPI scale instead of scaling against their own tiny DesignResolution.
    const HUDCanvasComponent *rootCanvas = nullptr;
    EntityID cur = id;
    for (int depth = 0; depth < 32 && cur != 0; ++depth)
    {
        if (auto *cv = em.GetComponent<HUDCanvasComponent>(cur))
        {
            if (cv->Visible && cv->Active)
                rootCanvas = cv;
        }
        auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
    }
    return rootCanvas ? UILayoutSystem::ComputeCanvasScale(*rootCanvas, viewportRect) : 1.0f;
}

static int32_t ComputeHierarchyDepth(EntityManager &em, EntityID id)
{
    int32_t depth = 0;
    EntityID cur = id;
    for (int step = 0; step < 32 && cur != 0; ++step)
    {
        auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0 || !em.IsValid(tc->Parent))
            break;
        ++depth;
        cur = tc->Parent;
    }
    return depth;
}

static UIRect ResolveSingleRect(const HUDRectComponent &rc, const UIRect &parentRect, float scale,
                                const TEVector2 *contentSizeOverride = nullptr)
{
    const float x0 = parentRect.X + rc.AnchorMin.x * parentRect.W + rc.Offset.x * scale;
    const float y0 = parentRect.Y + rc.AnchorMin.y * parentRect.H + rc.Offset.y * scale;
    const float x1 = parentRect.X + rc.AnchorMax.x * parentRect.W - rc.Padding.z * scale;
    const float y1 = parentRect.Y + rc.AnchorMax.y * parentRect.H - rc.Padding.w * scale;

    const bool hPinned = (rc.AnchorMin.x == rc.AnchorMax.x);
    const bool vPinned = (rc.AnchorMin.y == rc.AnchorMax.y);

    const float targetW =
        (contentSizeOverride && contentSizeOverride->x > 0.0f) ? contentSizeOverride->x : rc.Size.x * scale;
    const float targetH =
        (contentSizeOverride && contentSizeOverride->y > 0.0f) ? contentSizeOverride->y : rc.Size.y * scale;

    UIRect out{};
    if (hPinned)
    {
        out.W = targetW;
        out.X = x0 - rc.Pivot.x * out.W;
    }
    else
    {
        out.W = Max(0.0f, x1 - x0);
        out.X = x0;
    }

    if (vPinned)
    {
        out.H = targetH;
        out.Y = y0 - rc.Pivot.y * out.H;
    }
    else
    {
        out.H = Max(0.0f, y1 - y0);
        out.Y = y0;
    }
    return out;
}

static void LayoutGroupChildren(EntityManager &em, EntityID parentId, const HUDRectComponent &parentRC,
                                const HUDLayoutGroupComponent &group, const TEArray<EntityID> &directChildren,
                                float scale, TESet<EntityID> &outLayoutManaged)
{
    if (group.Mode == EUILayoutMode::Free || directChildren.IsEmpty())
        return;

    struct ChildItem
    {
        EntityID ID = 0;
        int32_t ZOrder = 0;
    };
    TEArray<ChildItem> visible;
    for (size_t i = 0; i < directChildren.Num(); ++i)
    {
        const EntityID cid = directChildren[i];
        if (auto *crc = em.GetComponent<HUDRectComponent>(cid); crc && crc->Visible)
            visible.Add({cid, crc->ZOrder});
    }
    if (visible.IsEmpty())
        return;

    visible.StableSortBy([](const ChildItem &a, const ChildItem &b)
                         { return (a.ZOrder != b.ZOrder) ? (a.ZOrder < b.ZOrder) : (a.ID < b.ID); });

    const float padL = group.ContentPadding.x * scale;
    const float padT = group.ContentPadding.y * scale;
    const float padR = group.ContentPadding.z * scale;
    const float padB = group.ContentPadding.w * scale;
    const float gap = group.Spacing * scale;

    const float innerX = parentRC.ScreenRect.X + padL;
    const float innerY = parentRC.ScreenRect.Y + padT;
    const float innerW = Max(0.0f, parentRC.ScreenRect.W - padL - padR);
    const float innerH = Max(0.0f, parentRC.ScreenRect.H - padT - padB);

    if (group.Mode == EUILayoutMode::Overlay)
    {
        for (size_t i = 0; i < visible.Num(); ++i)
        {
            if (auto *crc = em.GetComponent<HUDRectComponent>(visible[i].ID))
            {
                crc->ScreenRect = {innerX, innerY, innerW, innerH};
                crc->DirtyFlags = 0u;
                outLayoutManaged.Add(visible[i].ID);
            }
        }
        return;
    }

    if (group.Mode == EUILayoutMode::Vertical)
    {
        float cursorY = innerY;
        for (size_t i = 0; i < visible.Num(); ++i)
        {
            auto *crc = em.GetComponent<HUDRectComponent>(visible[i].ID);
            if (!crc)
                continue;
            const bool stretchX = (crc->AnchorMin.x != crc->AnchorMax.x);
            const float cw = stretchX ? innerW : Min(innerW, Max(1.0f, crc->Size.x * scale));
            const float ch = Max(1.0f, crc->Size.y * scale);
            float cx = innerX;
            if (!stretchX)
            {
                if (group.HAlign == EUITextHAlign::Center)
                    cx = innerX + (innerW - cw) * 0.5f;
                else if (group.HAlign == EUITextHAlign::Right)
                    cx = innerX + innerW - cw;
            }
            crc->ScreenRect = {cx, cursorY, cw, ch};
            crc->DirtyFlags = 0u;
            outLayoutManaged.Add(visible[i].ID);
            cursorY += ch + gap;
        }
        return;
    }

    if (group.Mode == EUILayoutMode::Horizontal)
    {
        float cursorX = innerX;
        for (size_t i = 0; i < visible.Num(); ++i)
        {
            auto *crc = em.GetComponent<HUDRectComponent>(visible[i].ID);
            if (!crc)
                continue;
            const bool stretchY = (crc->AnchorMin.y != crc->AnchorMax.y);
            const float cw = Max(1.0f, crc->Size.x * scale);
            const float ch = stretchY ? innerH : Min(innerH, Max(1.0f, crc->Size.y * scale));
            float cy = innerY;
            if (!stretchY)
            {
                if (group.VAlign == EUITextVAlign::Center)
                    cy = innerY + (innerH - ch) * 0.5f;
                else if (group.VAlign == EUITextVAlign::Bottom)
                    cy = innerY + innerH - ch;
            }
            crc->ScreenRect = {cursorX, cy, cw, ch};
            crc->DirtyFlags = 0u;
            outLayoutManaged.Add(visible[i].ID);
            cursorX += cw + gap;
        }
        return;
    }

    if (group.Mode == EUILayoutMode::Grid)
    {
        const int32_t cols = Max(1, group.GridColumns);
        const int32_t rows =
            Max(1, static_cast<int32_t>((visible.Num() + static_cast<size_t>(cols) - 1) / static_cast<size_t>(cols)));
        const float cellW = Max(1.0f, (innerW - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols));
        const float cellH = Max(1.0f, (innerH - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows));
        for (size_t i = 0; i < visible.Num(); ++i)
        {
            auto *crc = em.GetComponent<HUDRectComponent>(visible[i].ID);
            if (!crc)
                continue;
            const int32_t col = static_cast<int32_t>(i) % cols;
            const int32_t row = static_cast<int32_t>(i) / cols;
            crc->ScreenRect = {innerX + col * (cellW + gap), innerY + row * (cellH + gap), cellW, cellH};
            crc->DirtyFlags = 0u;
            outLayoutManaged.Add(visible[i].ID);
        }
    }
    (void)parentId;
}

void UILayoutSystem::Update(EntityManager &em, const UIRect &viewportRect)
{
    struct LayoutItem
    {
        EntityID ID = 0;
        EntityID ParentID = 0;
        int32_t Depth = 0;
        float Scale = 1.0f;
    };

    TEArray<LayoutItem> items;
    TEMap<EntityID, TEArray<EntityID>> childrenByParent;

    ComponentQuery<HUDRectComponent> rectQuery(em);
    rectQuery.ForEach(
        [&](EntityID id, HUDRectComponent &)
        {
            EntityID parentId = 0;
            if (auto *tc = em.GetComponent<TransformComponent>(id))
            {
                if (tc->Parent != 0 && em.IsValid(tc->Parent))
                    parentId = tc->Parent;
            }
            LayoutItem item;
            item.ID = id;
            item.ParentID = parentId;
            item.Depth = ComputeHierarchyDepth(em, id);
            item.Scale = ResolveEntityCanvasScale(em, id, viewportRect);
            items.Add(item);
            if (parentId != 0)
                childrenByParent[parentId].Add(id);
        });

    items.StableSortBy([](const LayoutItem &a, const LayoutItem &b)
                       { return (a.Depth != b.Depth) ? (a.Depth < b.Depth) : (a.ID < b.ID); });

    TESet<EntityID> layoutManaged;
    for (size_t i = 0; i < items.Num(); ++i)
    {
        const LayoutItem &item = items[i];
        auto *rc = em.GetComponent<HUDRectComponent>(item.ID);
        if (!rc)
            continue;

        if (!layoutManaged.Contains(item.ID))
        {
            UIRect parentRect = viewportRect;
            if (item.ParentID != 0)
            {
                if (auto *parentRC = em.GetComponent<HUDRectComponent>(item.ParentID))
                    parentRect = parentRC->ScreenRect;
            }

            TEVector2 contentSize(0.0f, 0.0f);
            const TEVector2 *contentPtr = nullptr;
            if (rc->SizeToContent)
            {
                if (auto *txt = em.GetComponent<HUDTextComponent>(item.ID); txt && !txt->Text.IsEmpty())
                {
                    const UIFontHandle font =
                        EnsureUIFontLoaded(txt->FontPath, txt->FontSize * item.Scale, txt->CachedFont,
                                           txt->CachedFontPath, txt->CachedFontSize);
                    contentSize = TimeHUDFont::MeasureText(txt->Text, txt->FontSize * item.Scale, font);
                    contentSize.x += (rc->Padding.x + rc->Padding.z) * item.Scale;
                    contentSize.y += (rc->Padding.y + rc->Padding.w) * item.Scale;
                    contentPtr = &contentSize;
                }
            }

            rc->ScreenRect = ResolveSingleRect(*rc, parentRect, item.Scale, contentPtr);
            rc->DirtyFlags = 0u;
        }

        if (auto *group = em.GetComponent<HUDLayoutGroupComponent>(item.ID);
            group && group->Mode != EUILayoutMode::Free)
        {
            if (auto *kids = childrenByParent.Find(item.ID))
                LayoutGroupChildren(em, item.ID, *rc, *group, *kids, item.Scale, layoutManaged);
        }
    }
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

            const TEString key = anim.AnimId.IsEmpty()
                                     ? (TEString("UIAnim_") + TEString::FromInt64(static_cast<uint64_t>(id)))
                                     : anim.AnimId;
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

static void ApplyCanvasInputConfig(const UIInputConfig &cfg)
{
    if (!cfg.HasExplicitConfig)
        return;
    InputPolicy &policy = InputRouting::GetState().EffectivePolicy;
    policy.CursorLockMode = cfg.CursorLockMode;
    policy.ShowCursor = cfg.ShowCursor;
    policy.IgnoreMoveInput = cfg.IgnoreMoveInput;
    policy.IgnoreLookInput = cfg.IgnoreLookInput;
    if (cfg.InputMode == EUIInputMode::UIOnly)
    {
        policy.AllowGameplayKeyboard = false;
        policy.AllowGameplayMouse = false;
    }
    else if (cfg.InputMode == EUIInputMode::GameOnly)
    {
        policy.AllowGameplayKeyboard = true;
        policy.AllowGameplayMouse = true;
    }
    else
    {
        policy.AllowGameplayKeyboard = !cfg.IgnoreMoveInput;
        policy.AllowGameplayMouse = !cfg.IgnoreLookInput;
    }
}

static void RecordStackedScreenPath(uint64_t screenEntity, const TEString &resolvedPath)
{
    if (screenEntity == 0 || resolvedPath.IsEmpty())
        return;
    auto &state = GetUISystemState();
    TELockGuard<TEMutex> lock(state.AssetMutex);
    state.StackedScreenPaths[screenEntity] = resolvedPath;
}

static TEString LookupStackedScreenPath(uint64_t screenEntity)
{
    if (screenEntity == 0)
        return "";
    auto &state = GetUISystemState();
    TELockGuard<TEMutex> lock(state.AssetMutex);
    if (const TEString *found = state.StackedScreenPaths.Find(screenEntity))
        return *found;
    return "";
}

static void EraseStackedScreenPath(uint64_t screenEntity)
{
    if (screenEntity == 0)
        return;
    auto &state = GetUISystemState();
    TELockGuard<TEMutex> lock(state.AssetMutex);
    state.StackedScreenPaths.Remove(screenEntity);
}

void UINavSystem::PushScreen(EntityManager &em, uint64_t hostCanvasEntity, uint64_t screenEntity)
{
    if (hostCanvasEntity == 0 || screenEntity == 0 || !em.IsValid(hostCanvasEntity) || !em.IsValid(screenEntity))
        return;
    auto *host = em.GetComponent<HUDCanvasComponent>(hostCanvasEntity);
    if (!host)
        return;

    size_t existingIdx = host->ScreenStack.Num();
    for (size_t i = 0; i < host->ScreenStack.Num(); ++i)
    {
        if (host->ScreenStack[i] == screenEntity)
        {
            existingIdx = i;
            break;
        }
    }

    if (existingIdx < host->ScreenStack.Num())
    {
        // Already on top: keep it active with no stack mutation.
        if (existingIdx + 1 == host->ScreenStack.Num())
        {
            SetScreenEntityActive(em, screenEntity, true);
            if (auto *screenCanvas = em.GetComponent<HUDCanvasComponent>(screenEntity))
                ApplyCanvasInputConfig(screenCanvas->InputConfig);
            return;
        }
        // Promote existing screen to top instead of duplicating its entry.
        SetScreenEntityActive(em, host->ScreenStack[host->ScreenStack.Num() - 1], false);
        host->ScreenStack.RemoveAt(existingIdx);
    }
    else if (!host->ScreenStack.IsEmpty())
    {
        SetScreenEntityActive(em, host->ScreenStack[host->ScreenStack.Num() - 1], false);
    }

    host->ScreenStack.Add(screenEntity);
    SetScreenEntityActive(em, screenEntity, true);
    if (auto *screenCanvas = em.GetComponent<HUDCanvasComponent>(screenEntity))
        ApplyCanvasInputConfig(screenCanvas->InputConfig);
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
    EraseStackedScreenPath(popped);

    if (!host->ScreenStack.IsEmpty())
    {
        const uint64_t nextTop = host->ScreenStack[host->ScreenStack.Num() - 1];
        SetScreenEntityActive(em, nextTop, true);
        if (auto *topCanvas = em.GetComponent<HUDCanvasComponent>(nextTop))
            ApplyCanvasInputConfig(topCanvas->InputConfig);
    }
    else
    {
        ApplyCanvasInputConfig(host->InputConfig);
    }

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
    {
        SetScreenEntityActive(em, host->ScreenStack[i], false);
        EraseStackedScreenPath(host->ScreenStack[i]);
    }
    host->ScreenStack.Clear();
    ApplyCanvasInputConfig(host->InputConfig);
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
            if (!em.IsValid(id))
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
// HUDScriptSystem (Live TScript Runtime Coexisting with HUDDataStoreComponent)
// =============================================================================
static thread_local EntityManager *s_ActiveHUDScriptEM = nullptr;
static thread_local EntityID s_ActiveHUDScriptEntity = 0;

struct ScopedHUDScriptEM
{
    EntityManager *Prev = nullptr;
    EntityID PrevEntity = 0;
    explicit ScopedHUDScriptEM(EntityManager *em, EntityID ent = 0)
        : Prev(s_ActiveHUDScriptEM), PrevEntity(s_ActiveHUDScriptEntity)
    {
        s_ActiveHUDScriptEM = em;
        s_ActiveHUDScriptEntity = ent;
    }
    ~ScopedHUDScriptEM()
    {
        s_ActiveHUDScriptEM = Prev;
        s_ActiveHUDScriptEntity = PrevEntity;
    }
};

static bool SetUIWidgetVisibleByTag(EntityManager &em, const TEString &tag, bool visible)
{
    if (tag.IsEmpty())
        return false;
    TEArray<EntityID> matches;
    ComponentQuery<TagComponent> query(em);
    query.ForEach(
        [&](EntityID id, TagComponent &tc)
        {
            if (tc.Tag == tag)
                matches.Add(id);
        });
    for (size_t i = 0; i < matches.Num(); ++i)
    {
        const EntityID id = matches[i];
        if (!em.IsValid(id))
            continue;
        if (auto *wc = em.GetComponent<UIWidgetComponent>(id))
        {
            wc->Visible = visible;
            if (visible)
                wc->EnsureSpawned(em, id);
            else
                wc->SyncRuntimeState(em);
        }
        if (auto *cv = em.GetComponent<HUDCanvasComponent>(id))
        {
            cv->Visible = visible;
            cv->Active = visible;
        }
        if (auto *rc = em.GetComponent<HUDRectComponent>(id))
            rc->Visible = visible;
    }
    return !matches.IsEmpty();
}

static EntityID ResolveActiveHostCanvasEntity(EntityManager &em)
{
    if (s_ActiveHUDScriptEntity != 0 && em.IsValid(s_ActiveHUDScriptEntity) &&
        em.HasComponent<HUDCanvasComponent>(s_ActiveHUDScriptEntity))
    {
        return s_ActiveHUDScriptEntity;
    }
    EntityID bestId = 0;
    int32_t bestLayer = -2147483647;
    ComponentQuery<HUDCanvasComponent> query(em);
    query.ForEach(
        [&](EntityID id, HUDCanvasComponent &cv)
        {
            if (cv.Visible && cv.Active && cv.LayerOrder >= bestLayer)
            {
                bestLayer = cv.LayerOrder;
                bestId = id;
            }
        });
    return bestId;
}

static bool PushUIStackScreen(EntityManager &em, const TEString &assetPath)
{
    if (assetPath.IsEmpty())
        return false;
    const EntityID hostEntity = ResolveActiveHostCanvasEntity(em);
    if (hostEntity == 0 || !em.IsValid(hostEntity))
        return false;
    auto *host = em.GetComponent<HUDCanvasComponent>(hostEntity);
    if (!host)
        return false;

    const TEString resolvedPath = ResolveUIResourcePath(assetPath);
    for (size_t i = 0; i < host->ScreenStack.Num(); ++i)
    {
        const uint64_t candidate = host->ScreenStack[i];
        if (!em.IsValid(static_cast<EntityID>(candidate)))
        {
            EraseStackedScreenPath(candidate);
            continue;
        }
        if (LookupStackedScreenPath(candidate) == resolvedPath)
        {
            // Reuse and promote the existing screen instead of spawning duplicates.
            UINavSystem::PushScreen(em, static_cast<uint64_t>(hostEntity), candidate);
            return true;
        }
    }

    // Parent stacked screens under the host canvas to keep Scene Hierarchy clean.
    const EntityID spawned = UIAsset::SpawnAssetIntoECS(em, resolvedPath, static_cast<uint64_t>(hostEntity));
    if (spawned == 0 || !em.IsValid(spawned))
        return false;

    RecordStackedScreenPath(static_cast<uint64_t>(spawned), resolvedPath);
    // Preserve the asset's authored LayerOrder/ZOrder rather than forcing 0.
    UINavSystem::PushScreen(em, static_cast<uint64_t>(hostEntity), static_cast<uint64_t>(spawned));
    return true;
}

static bool PopUIStackScreen(EntityManager &em)
{
    const EntityID hostEntity = ResolveActiveHostCanvasEntity(em);
    if (hostEntity == 0 || !em.IsValid(hostEntity))
        return false;

    const uint64_t popped = UINavSystem::PopScreen(em, static_cast<uint64_t>(hostEntity));
    if (popped == 0)
        return false;

    if (em.IsValid(static_cast<EntityID>(popped)))
        UIAsset::DespawnFromECS(em, static_cast<EntityID>(popped));
    return true;
}

static bool SwitchUIStackScreen(EntityManager &em, const TEString &assetPath)
{
    const EntityID hostEntity = ResolveActiveHostCanvasEntity(em);
    if (hostEntity == 0 || !em.IsValid(hostEntity))
        return false;

    if (assetPath.IsEmpty())
    {
        PopUIStackScreen(em);
        return true;
    }

    const uint64_t popped = UINavSystem::PopScreen(em, static_cast<uint64_t>(hostEntity));
    if (popped != 0 && em.IsValid(static_cast<EntityID>(popped)))
        UIAsset::DespawnFromECS(em, static_cast<EntityID>(popped));

    return PushUIStackScreen(em, assetPath);
}

static EntityManager *ResolveScriptUIEntityManager()
{
    if (s_ActiveHUDScriptEM)
        return s_ActiveHUDScriptEM;
    if (auto scene = SceneManager::Get().GetActiveScene())
        return &scene->GetEntityManager();
    return nullptr;
}

static void EnsureHUDScriptAPIRegistered()
{
    static bool s_Registered = false;
    if (s_Registered)
        return;
    s_Registered = true;

    TEReflectionRegistry::Get().RegisterFunction(
        "UI.SetWidgetVisible",
        [](void *, TESpan<const TScriptValue> args) -> TScriptValue
        {
            if (args.size() < 2)
                return TScriptValue::Bool(false);
            EntityManager *em = ResolveScriptUIEntityManager();
            if (!em)
                return TScriptValue::Bool(false);
            const TEString tag = args[0].ToString();
            const bool visible =
                (args[1].type == EScriptValueType::Bool) ? args[1].boolVal : (args[1].AsNumber() != 0.0);
            return TScriptValue::Bool(SetUIWidgetVisibleByTag(*em, tag, visible));
        });

    TEReflectionRegistry::Get().RegisterFunction(
        "UI.PushScreen",
        [](void *, TESpan<const TScriptValue> args) -> TScriptValue
        {
            if (args.size() < 1)
                return TScriptValue::Bool(false);
            EntityManager *em = ResolveScriptUIEntityManager();
            return em ? TScriptValue::Bool(PushUIStackScreen(*em, args[0].ToString())) : TScriptValue::Bool(false);
        });

    TEReflectionRegistry::Get().RegisterFunction("UI.PopScreen",
                                                 [](void *, TESpan<const TScriptValue> args) -> TScriptValue
                                                 {
                                                     (void)args;
                                                     EntityManager *em = ResolveScriptUIEntityManager();
                                                     return em ? TScriptValue::Bool(PopUIStackScreen(*em))
                                                               : TScriptValue::Bool(false);
                                                 });

    TEReflectionRegistry::Get().RegisterFunction(
        "UI.SwitchScreen",
        [](void *, TESpan<const TScriptValue> args) -> TScriptValue
        {
            if (args.size() < 1)
                return TScriptValue::Bool(false);
            EntityManager *em = ResolveScriptUIEntityManager();
            return em ? TScriptValue::Bool(SwitchUIStackScreen(*em, args[0].ToString())) : TScriptValue::Bool(false);
        });
}

static EntityID FindOwningDataStoreEntity(EntityManager &em, EntityID startId)
{
    EntityID cur = startId;
    for (int depth = 0; depth < 32 && cur != 0; ++depth)
    {
        if (em.IsValid(cur) && em.HasComponent<HUDDataStoreComponent>(cur))
            return cur;
        auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
    }
    return 0;
}

static void SyncDataStoreToScript(const HUDDataStoreComponent &store, TScriptInstance &inst)
{
    for (size_t i = 0; i < store.Keys.Num(); ++i)
    {
        const TEString &k = store.Keys[i];
        const HUDDataValue &v = store.Values[i];
        switch (v.Kind)
        {
        case EHUDValueKind::Bool:
            inst.SetPropertyValue(k, TScriptValue::Bool(v.AsBool()));
            break;
        case EHUDValueKind::Int32:
        case EHUDValueKind::Int64:
            inst.SetPropertyValue(k, TScriptValue::Number(static_cast<double>(v.AsInt64())));
            break;
        case EHUDValueKind::Float:
        case EHUDValueKind::Double:
            inst.SetPropertyValue(k, TScriptValue::Number(v.AsDouble()));
            break;
        case EHUDValueKind::String:
            inst.SetPropertyValue(k, TScriptValue::String(v.StringVal));
            break;
        default:
            break;
        }
    }
}

static void SyncScriptToDataStore(const TScriptInstance &inst, HUDDataStoreComponent &store)
{
    for (size_t i = 0; i < store.Keys.Num(); ++i)
    {
        const TEString &k = store.Keys[i];
        TScriptValue sv;
        if (!inst.Interpreter.TryGetPropertyValue(k, sv))
            continue;
        switch (store.Values[i].Kind)
        {
        case EHUDValueKind::Bool:
            if (sv.type == EScriptValueType::Bool)
                store.SetBool(k, sv.boolVal);
            break;
        case EHUDValueKind::Int32:
            if (sv.type == EScriptValueType::Number)
                store.SetValue(k, HUDDataValue::FromInt32(static_cast<int32_t>(sv.numberVal)));
            break;
        case EHUDValueKind::Int64:
            if (sv.type == EScriptValueType::Number)
                store.SetInt(k, static_cast<int64_t>(sv.numberVal));
            break;
        case EHUDValueKind::Float:
            if (sv.type == EScriptValueType::Number)
                store.SetFloat(k, static_cast<float>(sv.numberVal));
            break;
        case EHUDValueKind::Double:
            if (sv.type == EScriptValueType::Number)
                store.SetDouble(k, sv.numberVal);
            break;
        case EHUDValueKind::String:
            if (sv.type == EScriptValueType::String)
                store.SetString(k, sv.ToString());
            break;
        default:
            break;
        }
    }
}

static HUDScriptRuntimeEntry *EnsureHUDScriptEntry(EntityManager &em, EntityID id, HUDScriptComponent &comp,
                                                   TERef<Scene> scene)
{
    EnsureHUDScriptAPIRegistered();
    if (!comp.Enabled)
        return nullptr;

    TEString rawSrc = comp.ScriptSource;
    if (rawSrc.IsEmpty() && !comp.ScriptAssetPath.IsEmpty())
    {
        const TEString resolved = ResolveUIResourcePath(comp.ScriptAssetPath);
        if (TEFileSystem::Exists(resolved))
            rawSrc = TEFileSystem::ReadAllText(resolved);
    }
    if (rawSrc.IsEmpty())
        return nullptr;

    auto &map = GetUISystemState().ScriptInstances;
    HUDScriptRuntimeEntry &entry = map[static_cast<uint64_t>(id)];
    const bool needsReload =
        (!entry.Instance || entry.LoadedSource != comp.ScriptSource || entry.LoadedAssetPath != comp.ScriptAssetPath);
    if (needsReload)
    {
        const TEString cleaned = TScriptAsset::StripEditorSections(rawSrc);
        TScriptAsset compiled(cleaned);
        if (!compiled.ASTValid)
            return nullptr;
        entry.Instance = CreateRef<TScriptInstance>();
        entry.Instance->LoadFromAsset(compiled);
        entry.Instance->Interpreter.BindEntity(static_cast<uint64_t>(id), scene);
        entry.LoadedSource = comp.ScriptSource;
        entry.LoadedAssetPath = comp.ScriptAssetPath;
        entry.ReadyDispatched = false;
        entry.LastStoreVersion = 0;
        comp.RuntimeInitialized = true;
    }

    if (!entry.ReadyDispatched && entry.Instance)
    {
        ScopedHUDScriptEM readyScope(&em, id);
        const EntityID storeEnt = FindOwningDataStoreEntity(em, id);
        if (storeEnt != 0)
        {
            if (auto *store = em.GetComponent<HUDDataStoreComponent>(storeEnt))
            {
                SyncDataStoreToScript(*store, *entry.Instance);
                entry.LastStoreVersion = store->Version;
            }
        }
        entry.Instance->DispatchReady();
        if (storeEnt != 0)
        {
            if (auto *store = em.GetComponent<HUDDataStoreComponent>(storeEnt))
            {
                SyncScriptToDataStore(*entry.Instance, *store);
                entry.LastStoreVersion = store->Version;
            }
        }
        entry.ReadyDispatched = true;
    }
    return &entry;
}

void HUDScriptSystem::Tick(EntityManager &em, float dt, TERef<Scene> scene)
{
    TEArray<EntityID> scriptEntities;
    ComponentQuery<HUDScriptComponent> query(em);
    query.ForEach([&](EntityID id, HUDScriptComponent &) { scriptEntities.Add(id); });
    for (size_t i = 0; i < scriptEntities.Num(); ++i)
    {
        const EntityID id = scriptEntities[i];
        if (!em.IsValid(id))
            continue;
        auto *comp = em.GetComponent<HUDScriptComponent>(id);
        if (!comp)
            continue;
        ScopedHUDScriptEM emScope(&em, id);
        HUDScriptRuntimeEntry *entry = EnsureHUDScriptEntry(em, id, *comp, scene);
        if (!entry || !entry->Instance)
            continue;
        const EntityID storeEnt = FindOwningDataStoreEntity(em, id);
        if (storeEnt != 0)
        {
            if (auto *store = em.GetComponent<HUDDataStoreComponent>(storeEnt))
            {
                if (store->Version != entry->LastStoreVersion)
                    SyncDataStoreToScript(*store, *entry->Instance);
            }
        }
        entry->Instance->DispatchUpdate(dt);
        if (storeEnt != 0)
        {
            if (auto *store = em.GetComponent<HUDDataStoreComponent>(storeEnt))
            {
                SyncScriptToDataStore(*entry->Instance, *store);
                entry->LastStoreVersion = store->Version;
            }
        }
    }
}

void HUDScriptSystem::DispatchButtonClick(EntityManager &em, uint64_t buttonEntity, const TEString &action)
{
    if (action.IsEmpty())
        return;
    EntityID cur = static_cast<EntityID>(buttonEntity);
    for (int depth = 0; depth < 32 && cur != 0 && em.IsValid(cur); ++depth)
    {
        if (auto *sc = em.GetComponent<HUDScriptComponent>(cur); sc && sc->Enabled)
        {
            ScopedHUDScriptEM emScope(&em, cur);
            if (HUDScriptRuntimeEntry *entry = EnsureHUDScriptEntry(em, cur, *sc, nullptr); entry && entry->Instance)
            {
                const EntityID storeEnt = FindOwningDataStoreEntity(em, cur);
                if (storeEnt != 0)
                {
                    if (auto *store = em.GetComponent<HUDDataStoreComponent>(storeEnt))
                        SyncDataStoreToScript(*store, *entry->Instance);
                }
                TScriptValue arg = TScriptValue::String(action);
                TESpan<const TScriptValue> args(&arg, 1);
                if (entry->Instance->Interpreter.HasFunction("on_button_click"))
                    entry->Instance->CallFunction("on_button_click", args);
                else
                    entry->Instance->DispatchAction(action, 1.0f);
                if (storeEnt != 0)
                {
                    if (auto *store = em.GetComponent<HUDDataStoreComponent>(storeEnt))
                    {
                        SyncScriptToDataStore(*entry->Instance, *store);
                        entry->LastStoreVersion = store->Version;
                    }
                }
            }
        }
        auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
    }
}

void HUDScriptSystem::ResetEntity(uint64_t entityId) { GetUISystemState().ScriptInstances.Remove(entityId); }

void HUDScriptSystem::ClearRuntimeState() { GetUISystemState().ScriptInstances.Clear(); }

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

static void DrawBorderOnlyNineSlice(const UIDrawList &dl, UITextureID tex, const UIRect &r, const TEVector4 &borderPx,
                                    const TEVector2 &texSize, const TEColor &tint)
{
    const float tw = Max(1.0f, texSize.x);
    const float th = Max(1.0f, texSize.y);
    const float bl = Min(borderPx.x, r.W * 0.5f);
    const float bt = Min(borderPx.y, r.H * 0.5f);
    const float br = Min(borderPx.z, r.W * 0.5f);
    const float bb = Min(borderPx.w, r.H * 0.5f);
    const float ul = borderPx.x / tw;
    const float vt = borderPx.y / th;
    const float ur = 1.0f - (borderPx.z / tw);
    const float vb = 1.0f - (borderPx.w / th);
    const float x0 = r.X, x1 = r.X + bl, x2 = r.X + r.W - br, x3 = r.X + r.W;
    const float y0 = r.Y, y1 = r.Y + bt, y2 = r.Y + r.H - bb, y3 = r.Y + r.H;

    // 4 corners + 4 edges (center cell intentionally omitted for Border9Slice)
    dl.AddImage(tex, {x0, y0}, {x1, y1}, {0.0f, 0.0f}, {ul, vt}, tint);
    dl.AddImage(tex, {x1, y0}, {x2, y1}, {ul, 0.0f}, {ur, vt}, tint);
    dl.AddImage(tex, {x2, y0}, {x3, y1}, {ur, 0.0f}, {1.0f, vt}, tint);
    dl.AddImage(tex, {x0, y1}, {x1, y2}, {0.0f, vt}, {ul, vb}, tint);
    dl.AddImage(tex, {x2, y1}, {x3, y2}, {ur, vt}, {1.0f, vb}, tint);
    dl.AddImage(tex, {x0, y2}, {x1, y3}, {0.0f, vb}, {ul, 1.0f}, tint);
    dl.AddImage(tex, {x1, y2}, {x2, y3}, {ul, vb}, {ur, 1.0f}, tint);
    dl.AddImage(tex, {x2, y2}, {x3, y3}, {ur, vb}, {1.0f, 1.0f}, tint);
}

static void RenderSingleUIEntity(EntityManager &em, EntityID id, const UIDrawList &dl, TimeHUDScene &sharedScene,
                                 TimeHUDNav &nav, const TEVector2 &mousePos, bool mouseDown, bool mouseClicked,
                                 float elapsedTimeSeconds, bool interactive, bool &usedGpuScene)
{
    if (!em.IsValid(id))
        return;
    auto *rc = em.GetComponent<HUDRectComponent>(id);
    if (!rc)
        return;
    const UIRect &r = rc->ScreenRect;
    const TEVector2 pMin(r.X, r.Y);
    const TEVector2 pMax(r.X + r.W, r.Y + r.H);

    // HUDImageComponent (MD_UI Material / EUIBrushDrawAs: Image, Box9Slice, Border9Slice, RoundedBox)
    if (auto *img = em.GetComponent<HUDImageComponent>(id))
    {
        bool drewFill = false;
        bool drewBorder = false;
        if (!img->MaterialPath.IsEmpty())
        {
            const UIMaterialRenderResult matRes = UIMaterialRenderer::Render(
                img->MaterialPath, static_cast<uint32_t>(Max(1.0f, r.W)), static_cast<uint32_t>(Max(1.0f, r.H)),
                elapsedTimeSeconds, img->Tint, img->Rounding);
            if (matRes.HasGPUTexture())
            {
                dl.AddImage(matRes.Texture, pMin, pMax, matRes.UVMin, matRes.UVMax, img->Tint);
                drewFill = true;
            }
            else
            {
                dl.AddRectFilled(pMin, pMax, matRes.FallbackColor, img->Rounding);
                drewFill = true;
            }
        }
        else if (img->TextureHandle == 0 && !img->AssetPath.IsEmpty())
        {
            if (TERef<Texture> tex = LoadCachedUITexture(img->AssetPath))
            {
                img->TextureHandle = static_cast<UITextureID>(tex->GetRendererID());
                if (img->TextureSize.x <= 0.0f || img->TextureSize.y <= 0.0f)
                    img->TextureSize =
                        TEVector2(static_cast<float>(tex->GetWidth()), static_cast<float>(tex->GetHeight()));
            }
        }

        if (!drewFill)
        {
            const bool hasSlice = (img->NineSliceBordersPx.x > 0.0f || img->NineSliceBordersPx.y > 0.0f ||
                                   img->NineSliceBordersPx.z > 0.0f || img->NineSliceBordersPx.w > 0.0f);
            if (img->TextureHandle != 0)
            {
                if (img->DrawAs == EUIBrushDrawAs::Border9Slice && hasSlice)
                {
                    DrawBorderOnlyNineSlice(dl, img->TextureHandle, r, img->NineSliceBordersPx, img->TextureSize,
                                            img->Tint);
                }
                else if (img->DrawAs == EUIBrushDrawAs::Box9Slice ||
                         (img->DrawAs == EUIBrushDrawAs::RoundedBox && hasSlice))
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
            else if (img->BorderWidth > 0.0f && img->BorderColor.a > 0.001f)
            {
                dl.AddRoundedRectWithBorder(pMin, pMax, img->Rounding, img->Tint, img->BorderWidth, img->BorderColor);
                drewBorder = true;
            }
            else
            {
                dl.AddRectFilled(pMin, pMax, img->Tint, img->Rounding);
            }
        }

        if (!drewBorder && img->BorderWidth > 0.0f && img->BorderColor.a > 0.001f)
            dl.AddRect(pMin, pMax, img->BorderColor, img->Rounding, img->BorderWidth);
    }

    // HUDGaugeComponent (LinearBar / RadialArc / Ring + optional Track/Fill textures & MD_UI material)
    if (auto *gauge = em.GetComponent<HUDGaugeComponent>(id))
    {
        const float frac = gauge->NormalizedFraction();
        TEColor fillCol = gauge->FillColor;
        if (!gauge->MaterialPath.IsEmpty())
        {
            const UIMaterialRenderResult matRes = UIMaterialRenderer::Render(
                gauge->MaterialPath, static_cast<uint32_t>(Max(1.0f, r.W)), static_cast<uint32_t>(Max(1.0f, r.H)),
                elapsedTimeSeconds, gauge->FillColor, gauge->CornerRadius);
            fillCol = matRes.FallbackColor;
        }
        if (gauge->Kind == EUIGaugeKind::LinearBar)
        {
            if (TERef<Texture> trkTex = LoadCachedUITexture(gauge->TrackTexturePath))
                dl.AddImage(static_cast<UITextureID>(trkTex->GetRendererID()), pMin, pMax, {0.0f, 0.0f}, {1.0f, 1.0f},
                            gauge->TrackColor);
            else
                dl.AddRectFilled(pMin, pMax, gauge->TrackColor, gauge->CornerRadius);

            if (frac > 0.001f)
            {
                const float fillW = Min(r.W, Max(gauge->CornerRadius * 2.0f, r.W * frac));
                const TEVector2 fillMax(r.X + fillW, pMax.y);
                if (TERef<Texture> fillTex = LoadCachedUITexture(gauge->FillTexturePath))
                    dl.AddImage(static_cast<UITextureID>(fillTex->GetRendererID()), pMin, fillMax, {0.0f, 0.0f},
                                {frac, 1.0f}, fillCol);
                else
                    dl.AddRectFilled(pMin, fillMax, fillCol, gauge->CornerRadius);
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
                dl.AddRadialGauge(center, radius, frac, innerFrac, gauge->StartAngleRad, fillCol, gauge->Clockwise);
        }
    }

    // HUDButtonComponent (auto-load 9-slice skins + font + ToggleMode + GameplayMessageBus & HUDScript dispatch)
    if (auto *btn = em.GetComponent<HUDButtonComponent>(id))
    {
        if (!btn->NormalSkin.IsValid() && !btn->NormalSkinPath.IsEmpty())
            EnsureButtonSkinLoaded(btn->NormalSkinPath, btn->SkinSliceBordersPx, btn->NormalSkin);
        if (!btn->HoverSkin.IsValid() && !btn->HoverSkinPath.IsEmpty())
            EnsureButtonSkinLoaded(btn->HoverSkinPath, btn->SkinSliceBordersPx, btn->HoverSkin);
        if (!btn->PressedSkin.IsValid() && !btn->PressedSkinPath.IsEmpty())
            EnsureButtonSkinLoaded(btn->PressedSkinPath, btn->SkinSliceBordersPx, btn->PressedSkin);
        if (!btn->DisabledSkin.IsValid() && !btn->DisabledSkinPath.IsEmpty())
            EnsureButtonSkinLoaded(btn->DisabledSkinPath, btn->SkinSliceBordersPx, btn->DisabledSkin);

        btn->WasClicked = false;
        const bool hovered = interactive && btn->Enabled && r.Contains(mousePos);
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
            if (btn->ToggleMode)
                btn->Checked = !btn->Checked;
            if (!btn->OnClickAction.IsEmpty())
            {
                GameplayMessagePayload payload;
                payload.SetInt("EntityID", static_cast<int64>(id));
                payload.SetString("Action", btn->OnClickAction);
                payload.SetString("Label", btn->Label);
                if (btn->ToggleMode)
                    payload.SetBool("Checked", btn->Checked);
                GameplayMessageBus::Get().Broadcast(btn->OnClickAction, payload);
                HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(id), btn->OnClickAction);
            }
        }

        const UINineSlice *activeSkin = &btn->NormalSkin;
        if (btn->State == EUIButtonVisualState::Disabled && btn->DisabledSkin.IsValid())
            activeSkin = &btn->DisabledSkin;
        else if ((btn->State == EUIButtonVisualState::Pressed || (btn->ToggleMode && btn->Checked)) &&
                 btn->PressedSkin.IsValid())
            activeSkin = &btn->PressedSkin;
        else if (btn->State == EUIButtonVisualState::Hovered && btn->HoverSkin.IsValid())
            activeSkin = &btn->HoverSkin;

        if (activeSkin->IsValid())
        {
            TimeHUDNineSlice::Draw(*activeSkin, r);
        }
        else if (!btn->MaterialPath.IsEmpty())
        {
            TEColor stateTint =
                (btn->State == EUIButtonVisualState::Pressed || (btn->ToggleMode && btn->Checked))
                    ? btn->PressedColor
                    : (btn->State == EUIButtonVisualState::Hovered ? btn->HoverColor : btn->NormalColor);
            const UIMaterialRenderResult matRes = UIMaterialRenderer::Render(
                btn->MaterialPath, static_cast<uint32_t>(Max(1.0f, r.W)), static_cast<uint32_t>(Max(1.0f, r.H)),
                elapsedTimeSeconds, stateTint, btn->Rounding);
            if (matRes.HasGPUTexture())
                dl.AddImage(matRes.Texture, pMin, pMax, matRes.UVMin, matRes.UVMax, stateTint);
            else
                dl.AddRoundedRectWithBorder(pMin, pMax, btn->Rounding, matRes.FallbackColor, 1.0f, btn->BorderColor);
        }
        else
        {
            TEColor fill = btn->NormalColor;
            if (btn->State == EUIButtonVisualState::Pressed || (btn->ToggleMode && btn->Checked))
                fill = btn->PressedColor;
            else if (btn->State == EUIButtonVisualState::Hovered)
                fill = btn->HoverColor;
            else if (btn->State == EUIButtonVisualState::Disabled)
                fill.a *= 0.45f;
            dl.AddRoundedRectWithBorder(pMin, pMax, btn->Rounding, fill, 1.0f, btn->BorderColor);
        }

        if (!btn->Label.IsEmpty())
        {
            const UIFontHandle btnFont = EnsureUIFontLoaded(btn->FontPath, btn->FontSize, btn->CachedFont,
                                                            btn->CachedFontPath, btn->CachedFontSize);
            const TEVector2 tSz = TimeHUDFont::MeasureText(btn->Label, btn->FontSize, btnFont);
            const TEVector2 tPos(r.X + (r.W - tSz.x) * 0.5f, r.Y + (r.H - tSz.y) * 0.5f);
            TimeHUDFont::DrawText(tPos, btn->Label, btn->FontSize, btn->TextColor, btnFont);
        }
    }

    // HUDTextComponent (honors FontPath / FontAsset + FontSize + optional ShadowColor/ShadowOffset)
    if (auto *txt = em.GetComponent<HUDTextComponent>(id))
    {
        const UIFontHandle font =
            EnsureUIFontLoaded(txt->FontPath, txt->FontSize, txt->CachedFont, txt->CachedFontPath, txt->CachedFontSize);
        if (!txt->Text.IsEmpty())
        {
            const TEVector2 tSz = TimeHUDFont::MeasureText(txt->Text, txt->FontSize, font);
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
            if (txt->ShadowColor.a > 0.001f)
            {
                TimeHUDFont::DrawText(TEVector2(tx + txt->ShadowOffset.x, ty + txt->ShadowOffset.y), txt->Text,
                                      txt->FontSize, txt->ShadowColor, font);
            }
            TimeHUDFont::DrawText(TEVector2(tx, ty), txt->Text, txt->FontSize, txt->Color, font);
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
            TimeHUDSemantics::EmitNode(static_cast<uint64_t>(id), 0u, static_cast<TimeHUDSemanticRole>(sem->Role), r,
                                       sem->Label);
        }
    }
}

static void RenderUISubtree(EntityManager &em, EntityID id, const TEMap<EntityID, TEArray<EntityID>> &childrenByParent,
                            const UIDrawList &dl, TimeHUDScene &sharedScene, TimeHUDNav &nav, const TEVector2 &mousePos,
                            bool mouseDown, bool mouseClicked, float elapsedTimeSeconds, bool interactive,
                            bool &usedGpuScene)
{
    if (!em.IsValid(id))
        return;
    auto *rc = em.GetComponent<HUDRectComponent>(id);
    if (!rc || !rc->Visible)
        return;
    if (auto *cv = em.GetComponent<HUDCanvasComponent>(id); cv && (!cv->Visible || !cv->Active))
        return;

    RenderSingleUIEntity(em, id, dl, sharedScene, nav, mousePos, mouseDown, mouseClicked, elapsedTimeSeconds,
                         interactive, usedGpuScene);

    const TEArray<EntityID> *kids = childrenByParent.Find(id);
    if (!kids || kids->IsEmpty())
        return;

    const bool doClip = rc->ClipChildren;
    if (doClip)
        dl.PushClipRect({rc->ScreenRect.X, rc->ScreenRect.Y},
                        {rc->ScreenRect.X + rc->ScreenRect.W, rc->ScreenRect.Y + rc->ScreenRect.H});

    TEArray<SortedUIEntity> sortedKids;
    for (size_t i = 0; i < kids->Num(); ++i)
    {
        const EntityID cid = (*kids)[i];
        int32_t z = 0;
        if (auto *crc = em.GetComponent<HUDRectComponent>(cid))
            z = crc->ZOrder;
        sortedKids.Add({cid, z});
    }
    sortedKids.StableSortBy([](const SortedUIEntity &a, const SortedUIEntity &b) { return a.ZOrder < b.ZOrder; });

    for (size_t i = 0; i < sortedKids.Num(); ++i)
        RenderUISubtree(em, sortedKids[i].ID, childrenByParent, dl, sharedScene, nav, mousePos, mouseDown, mouseClicked,
                        elapsedTimeSeconds, interactive, usedGpuScene);

    if (doClip)
        dl.PopClipRect();
}

void UIRenderSystem::Render(EntityManager &em, const UIRect &viewportRect, TimeHUDScene &sharedScene, TimeHUDNav &nav,
                            float elapsedTimeSeconds, bool interactive)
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

    // 2. Build parent -> children map for pure-ECS UI entities (respecting ClipChildren & ZOrder)
    TEMap<EntityID, TEArray<EntityID>> childrenByParent;
    TEArray<SortedUIEntity> roots;
    TESet<EntityID> rectSet;

    ComponentQuery<HUDRectComponent> rectQuery(em);
    rectQuery.ForEach([&](EntityID id, HUDRectComponent &) { rectSet.Add(id); });

    rectQuery.ForEach(
        [&](EntityID id, HUDRectComponent &rc)
        {
            if (!rc.Visible || !IsEntityHierarchyVisible(em, id))
                return;
            EntityID uiParent = 0;
            EntityID cur = id;
            if (auto *tc = em.GetComponent<TransformComponent>(cur))
                cur = tc->Parent;
            else
                cur = 0;
            for (int depth = 0; depth < 32 && cur != 0; ++depth)
            {
                if (rectSet.Contains(cur))
                {
                    uiParent = cur;
                    break;
                }
                auto *tc = em.GetComponent<TransformComponent>(cur);
                cur = tc ? tc->Parent : 0;
            }
            if (uiParent != 0)
                childrenByParent[uiParent].Add(id);
            else
                roots.Add({id, rc.ZOrder});
        });
    roots.StableSortBy([](const SortedUIEntity &a, const SortedUIEntity &b) { return a.ZOrder < b.ZOrder; });

    const UIDrawList dl = TimeHUD::GetDrawList();
    const TEVector2 mousePos = TimeHUD::GetMousePos();
    const bool mouseDown = interactive ? TimeHUD::IsMouseDown(0) : false;
    const bool mouseClicked = interactive ? TimeHUD::IsMouseClicked(0) : false;

    bool usedGpuScene = false;
    for (size_t i = 0; i < roots.Num(); ++i)
        RenderUISubtree(em, roots[i].ID, childrenByParent, dl, sharedScene, nav, mousePos, mouseDown, mouseClicked,
                        elapsedTimeSeconds, interactive, usedGpuScene);

    if (usedGpuScene || sharedScene.ActiveSpan() > 0)
    {
        // Never invoke backend GPU buffer sync/draw on WidgetThread; defer shared scene sync to RenderThread.
        auto &state = GetUISystemState();
        if (&sharedScene == &state.SharedScene)
        {
            TELockGuard<TEMutex> lock(state.AssetMutex);
            state.PendingSceneSync = true;
            state.PendingSceneTime = elapsedTimeSeconds;
        }
    }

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

    // Tick HUDScriptComponents first so script mutations propagate into UIBindingSystem same frame
    HUDScriptSystem::Tick(em, dt, scene.weak_from_this().lock());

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
    UIRenderSystem::Render(em, viewportRect, state.SharedScene, state.NavSystem, state.ElapsedTime, true);
}

void UISystemPipeline::TickAndRender(Scene &scene, float dt, const UIRect &viewportRect)
{
    Tick(scene, dt);
    Render(scene, viewportRect);
}

bool UISystemPipeline::FlushRenderThreadWork(uint32_t viewportW, uint32_t viewportH)
{
    auto &state = GetUISystemState();
    TEArray<TERef<Texture>> retiredTextures;
    TEArray<UIFontHandle> retiredFonts;
    TEArray<TEString> pendingTextures;
    TEArray<PendingUIFontRequest> pendingFonts;
    uint64_t snapGeneration = 0;
    bool doSceneSync = false;
    float sceneTime = 0.0f;

    {
        TELockGuard<TEMutex> lock(state.AssetMutex);
        retiredTextures = TEMove(state.RetiredTextures);
        retiredFonts = TEMove(state.RetiredFonts);
        snapGeneration = state.AssetCacheGeneration;

        for (auto it = state.PendingTextureLoads.begin(); it != state.PendingTextureLoads.end(); ++it)
            pendingTextures.Add(*it);
        state.PendingTextureLoads.Clear();

        state.PendingFontLoads.ForEach([&pendingFonts](const TEString &, const PendingUIFontRequest &req)
                                       { pendingFonts.Add(req); });
        state.PendingFontLoads.Clear();

        doSceneSync = state.PendingSceneSync;
        sceneTime = state.PendingSceneTime;
        state.PendingSceneSync = false;
    }

    // Destroy retired GPU textures and fonts strictly on RenderThread outside lock.
    retiredTextures.Clear();
    for (size_t i = 0; i < retiredFonts.Num(); ++i)
        TimeHUDFont::Unload(retiredFonts[i]);

    bool anyUpdated = false;
    const bool hasGPU = (RendererAPI::GetAPI() != GraphicsAPI::None);

    if (hasGPU)
    {
        for (size_t i = 0; i < pendingTextures.Num(); ++i)
        {
            const TEString &rawPath = pendingTextures[i];
            const TEString resolved = ResolveUIResourcePath(rawPath);
            TERef<Texture> tex;
            if (!resolved.IsEmpty() && TEFileSystem::Exists(resolved))
            {
                if (AssetHandle h = AssetManager::LoadAsset(resolved); h != 0)
                    tex = AssetManager::GetAsset<Texture>(h);
                if (!tex)
                    tex = CreateRef<Texture>(resolved);
                if (tex && tex->GetRendererID() == 0)
                    tex.reset();
            }

            TELockGuard<TEMutex> lock(state.AssetMutex);
            if (state.AssetCacheGeneration == snapGeneration)
            {
                state.TextureCache[rawPath] = tex;
                if (tex)
                    anyUpdated = true;
            }
        }

        for (size_t i = 0; i < pendingFonts.Num(); ++i)
        {
            const PendingUIFontRequest &req = pendingFonts[i];
            UIFontHandle handle = UI_DEFAULT_FONT;
            if (!req.TTFPath.IsEmpty() && TEFileSystem::Exists(req.TTFPath))
                handle = TimeHUDFont::LoadFromFile(req.TTFPath, req.PixelSize);

            bool unloadStale = false;
            {
                TELockGuard<TEMutex> lock(state.AssetMutex);
                if (state.AssetCacheGeneration == snapGeneration)
                {
                    state.FontHandleCache[req.Key] = handle;
                    if (handle != UI_DEFAULT_FONT)
                        anyUpdated = true;
                }
                else
                {
                    unloadStale = (handle != UI_DEFAULT_FONT);
                }
            }
            if (unloadStale)
                TimeHUDFont::Unload(handle);
        }
    }

    const bool matUpdated = UIMaterialRenderer::FlushPendingRenders();
    if (matUpdated)
    {
        anyUpdated = true;
        if (viewportW > 0 && viewportH > 0)
            RenderCommand::SetViewport(0, 0, viewportW, viewportH);
    }

    if (doSceneSync && hasGPU)
    {
        TELockGuard<TEMutex> lock(state.AssetMutex);
        state.SharedScene.SyncAndRender(sceneTime);
    }

    return anyUpdated;
}

TimeHUDNav &UISystemPipeline::GetNav() { return GetUISystemState().NavSystem; }
TimeHUDScene &UISystemPipeline::GetSharedHUDScene() { return GetUISystemState().SharedScene; }

void UISystemPipeline::ClearAssetCaches()
{
    auto &state = GetUISystemState();
    {
        TELockGuard<TEMutex> lock(state.AssetMutex);
        ++state.AssetCacheGeneration;

        state.TextureCache.ForEach(
            [&state](const TEString &, TERef<Texture> &tex)
            {
                if (tex)
                    state.RetiredTextures.Add(TEMove(tex));
            });
        state.TextureCache.Clear();
        state.PendingTextureLoads.Clear();

        state.FontHandleCache.ForEach(
            [&state](const TEString &, UIFontHandle handle)
            {
                if (handle != UI_DEFAULT_FONT)
                    state.RetiredFonts.Add(handle);
            });
        state.FontHandleCache.Clear();
        state.PendingFontLoads.Clear();
        state.FontAssetToTTF.Clear();
        state.ScriptInstances.Clear();
    }
    UIMaterialRenderer::ClearCaches();
}

void UISystemPipeline::ResetRuntimeState()
{
    auto &state = GetUISystemState();
    {
        TELockGuard<TEMutex> lock(state.AssetMutex);
        state.PendingSceneSync = false;
        state.PendingSceneTime = 0.0f;
        state.SharedScene.Clear();
        state.ScriptInstances.Clear();
        state.StackedScreenPaths.Clear();
    }
    state.AnimTable.Reset();
    state.NavSystem.Reset();
    state.FrameCounter = 0;
    state.ElapsedTime = 0.0f;
}

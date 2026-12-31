#pragma once
#include "TEColor.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TENumeric.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEString.hpp"
#include "Reflection/TETypeIds.hpp"
#include "Reflection/TEReflection.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"
#include "AssetWorld.hpp"

// Extensible, flat TETypeId-indexed property drawer registry (zero source edits for plugins/games).
enum TEPropertyDrawFlags : uint32_t
{
    TEPropertyDraw_None = 0,
    TEPropertyDraw_DataValue = 1u << 0,
    TEPropertyDraw_ReadOnly = 1u << 1
};

struct TEPropertyDrawContext
{
    TETypeId TypeId = TE_INVALID_TYPE_ID;
    TETypeId KeyTypeId = TE_INVALID_TYPE_ID;
    TEContainerKind Container = TEContainerKind::Single;
    uint32_t Flags = TEPropertyDraw_None;
    size_t FieldSize = 0; // Native C++ field byte size (0 = default/int64 for DataPropertyValue)
    TEString Tooltip;
    bool HasClampMin = false;
    bool HasClampMax = false;
    double ClampMin = 0.0;
    double ClampMax = 0.0;
    TEPropertySliderType SliderType = TEPropertySliderType::None;
    TEPropertySliderThumb SliderThumb = TEPropertySliderThumb::Pill;
    TEPropertyBoolStyle BoolStyle = TEPropertyBoolStyle::Toggle;

    static TEPropertyDrawContext FromProperty(const TEProperty &prop, uint32_t flags = TEPropertyDraw_None)
    {
        TEPropertyDrawContext ctx;
        ctx.TypeId = prop.GetTypeId();
        ctx.KeyTypeId = prop.GetKeyTypeId();
        ctx.Container = prop.GetContainerKind();
        ctx.Flags = flags | (prop.IsReadOnly() ? TEPropertyDraw_ReadOnly : TEPropertyDraw_None);
        ctx.FieldSize = prop.GetSize();
        ctx.Tooltip = prop.GetTooltip();
        ctx.HasClampMin = prop.HasClampMin();
        ctx.HasClampMax = prop.HasClampMax();
        ctx.ClampMin = prop.GetClampMin();
        ctx.ClampMax = prop.GetClampMax();
        ctx.SliderType = prop.GetSliderType();
        ctx.SliderThumb = prop.GetSliderThumb();
        ctx.BoolStyle = prop.GetBoolStyle();
        return ctx;
    }
};

using TEPropertyDrawFn = TEFunction<bool(void *, const TEString &)>;
using TEPropertyKindDrawFn = TEFunction<bool(TETypeId, void *, const TEString &, const TEPropertyDrawContext &)>;
using TEPropertyContainerDrawFn =
    TEFunction<bool(TETypeId, TETypeId, void *, const TEString &, const TEPropertyDrawContext &)>;

class TE_API TEPropertyDrawerRegistry
{
public:
    static TEPropertyDrawerRegistry &Get();

    void RegisterTypeDrawer(TETypeId typeId, TEPropertyDrawFn drawFn, TEPropertyDrawFn dataValueDrawFn = nullptr);
    void RegisterTypeDrawerByName(const TEString &typeName, TEPropertyDrawFn drawFn,
                                  TEPropertyDrawFn dataValueDrawFn = nullptr);
    void UnregisterTypeDrawer(TETypeId typeId);
    void UnregisterTypeDrawerByName(const TEString &typeName);

    void RegisterKindDrawer(uint8_t typeKind, TEPropertyKindDrawFn drawFn, int32 priority = 0);
    void RegisterKindDrawer(TETypeKind typeKind, TEPropertyKindDrawFn drawFn, int32 priority = 0);
    void RegisterContainerDrawer(TEContainerKind containerKind, TEPropertyContainerDrawFn drawFn, int32 priority = 0);

    bool DrawByTypeId(const TEPropertyDrawContext &ctx, void *addr, const TEString &displayName) const;
    bool DrawByTypeId(TETypeId typeId, void *addr, const TEString &displayName,
                      TEContainerKind container = TEContainerKind::Single,
                      TETypeId keyTypeId = TE_INVALID_TYPE_ID,
                      uint32_t drawFlags = TEPropertyDraw_None, size_t fieldSize = 0) const;
    bool DrawByTypeName(const TEString &typeName, void *addr, const TEString &displayName,
                        TEContainerKind container = TEContainerKind::Single,
                        TETypeId keyTypeId = TE_INVALID_TYPE_ID,
                        uint32_t drawFlags = TEPropertyDraw_None, size_t fieldSize = 0) const;

    static const TEPropertyDrawContext *GetActiveDrawContext();
    static void PushActiveDrawContext(const TEPropertyDrawContext *ctx);
    static void PopActiveDrawContext();

    /// Renders all reflected TEProperty fields of a native C++ TE_STRUCT / TE_CLASS instance,
    /// honoring Category, DisplayName, Tooltip, ReadOnly, EditCondition, and EditConditionHides.
    /// When drawEditorActions is true, also dispatches pre-indexed zero-arg CallInEditor buttons.
    bool DrawReflectedStruct(const TEString &typeName, void *instance, const TEString &filterQuery = "",
                             bool drawEditorActions = true) const;

    /// Renders pre-indexed zero-arg TE_FUNCTION(CallInEditor) buttons for typeName in O(1) skip when empty.
    /// Returns true strictly when a button was clicked this frame. Optional callbacks run only on click.
    bool DrawEditorActions(const TEString &typeName, void *instance, const TEString &filterQuery = "",
                           const TEFunction<void(const TEString &)> &onBeforeInvoke = nullptr,
                           const TEFunction<void(const TEString &)> &onAfterInvoke = nullptr) const;

    bool HasTypeDrawer(TETypeId typeId) const;
    bool HasKindDrawer(TETypeKind typeKind) const;
    bool HasContainerDrawer(TEContainerKind containerKind) const;
    void Clear();

private:
    struct TypeDrawerEntry
    {
        TEPropertyDrawFn NativeFn;
        TEPropertyDrawFn DataValueFn;
    };

    TEArray<TypeDrawerEntry> m_DrawersByTypeId;
    TEPropertyKindDrawFn m_KindDrawers[5];
    int32 m_KindDrawerPriorities[5] = {-1, -1, -1, -1, -1};
    TEPropertyContainerDrawFn m_ContainerDrawers[4];
    int32 m_ContainerDrawerPriorities[4] = {-1, -1, -1, -1};
};

template <typename T> struct TEPropertyDrawer
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        TEString typeName;
        if constexpr (requires { T::StaticClassName; })
            typeName = T::StaticClassName;
        if (!typeName.IsEmpty() && TEPropertyDrawerRegistry::Get().DrawByTypeName(typeName, addr, displayName))
            return true;
        return false;
    }
    static TEString Serialize(void *addr)
    {
        (void)addr;
        return "";
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        (void)addr;
        (void)data;
    }
};

// ====================================================================================
// Decentralized Self-Registration Macros (Zero Central Lists, Zero Engine Edits)
// ====================================================================================
struct TEPropertyDrawerAutoRegister
{
    TEPropertyDrawerAutoRegister(const char *typeName, TEPropertyDrawFn drawFn,
                                 TEPropertyDrawFn dataValueDrawFn = nullptr)
    {
        TEPropertyDrawerRegistry::Get().RegisterTypeDrawerByName(typeName, TEMove(drawFn), TEMove(dataValueDrawFn));
    }
};

template <typename T> struct TEPropertyDrawerTypedAutoRegister
{
    TEPropertyDrawerTypedAutoRegister(const char *typeName, TEPropertyDrawFn drawFn)
    {
        TEPropertyDrawFn dataAdapter;
        if constexpr (requires { T{}; } &&
                      requires(void *p, const TEString &s) {
                          TEPropertyDrawer<T>::Serialize(p);
                          TEPropertyDrawer<T>::Deserialize(p, s);
                      })
        {
            dataAdapter = [nativeFn = drawFn](void *strAddr, const TEString &label) -> bool
            {
                if (!strAddr)
                    return false;
                TEString *serialized = TECast<TEString *>(strAddr);
                T temp{};
                TEPropertyDrawer<T>::Deserialize(&temp, *serialized);
                if (nativeFn(&temp, label))
                {
                    *serialized = TEPropertyDrawer<T>::Serialize(&temp);
                    return true;
                }
                return false;
            };
        }
        TEPropertyDrawerRegistry::Get().RegisterTypeDrawerByName(typeName, TEMove(drawFn), TEMove(dataAdapter));
    }
};

/// Registers a native C++ type drawer (+ automatic DataPropertyValue string adapter if Serialize/Deserialize exist).
#define TE_REGISTER_PROPERTY_DRAWER(TypeName, DrawFn)                                                                  \
    inline TEPropertyDrawerTypedAutoRegister<TypeName> TE_CONCAT(s_TEPropDrawerReg_, TypeName)(#TypeName, DrawFn);

/// Registers a property drawer directly by string type name (for primitives/aliases whose DataPropertyValue
/// union pointer already matches the native C++ type pointer).
#define TE_REGISTER_PROPERTY_DRAWER_ALIAS(UniqueId, TypeNameStr, DrawFn)                                               \
    inline TEPropertyDrawerAutoRegister TE_CONCAT(s_TEPropDrawerAliasReg_, UniqueId)(TypeNameStr, DrawFn);

// ====================================================================================
// Shared Property Row Layout (Backed by TimeGUIToolkit::BeginPropertyRow)
// ====================================================================================
struct TEPropertyDrawerLayout
{
    static TEString CleanDisplayLabel(const TEString &displayName)
    {
        int hashPos = displayName.Find("###");
        if (hashPos != -1)
            return displayName.Mid(0, TECast<size_t>(hashPos));
        hashPos = displayName.Find("##");
        if (hashPos != -1)
            return displayName.Mid(0, TECast<size_t>(hashPos));
        return displayName;
    }

    static void BeginRow(const TEString &displayName, float32 labelWidth = 145.0f, const TEString &tooltip = "")
    {
        (void)labelWidth;
        TimeGUIToolkit::BeginPropertyRow(displayName, tooltip);
    }

    static void EndRow() { TimeGUIToolkit::EndPropertyRow(); }
};

struct ScopedPropertyDrawContext
{
    explicit ScopedPropertyDrawContext(const TEPropertyDrawContext *ctx)
    {
        TEPropertyDrawerRegistry::PushActiveDrawContext(ctx);
    }
    ~ScopedPropertyDrawContext() { TEPropertyDrawerRegistry::PopActiveDrawContext(); }
    ScopedPropertyDrawContext(const ScopedPropertyDrawContext &) = delete;
    ScopedPropertyDrawContext &operator=(const ScopedPropertyDrawContext &) = delete;
};

struct TE_API TEPropertyDrawerScalarHelpers
{
    static bool DrawBool(bool *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawInt8(int8 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawUInt8(uint8 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawInt16(int16 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawUInt16(uint16 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawInt32(int32 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawInt64(int64 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawUInt32(uint32 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawUInt64(uint64 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawFloat32(float32 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
    static bool DrawFloat64(float64 *val, const TEString &displayName, const TEPropertyDrawContext *ctx);
};

// ====================================================================================
// Built-In Leaf Scalar & Compact Math/Value Drawers
// ====================================================================================
template <> struct TEPropertyDrawer<int8>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawInt8(TECast<int8 *>(addr), displayName,
                                                       TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromInt(static_cast<int32>(*TECast<int8 *>(addr))); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<int8 *>(addr) = static_cast<int8>(data.ToInt());
    }
};

template <> struct TEPropertyDrawer<uint8>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawUInt8(TECast<uint8 *>(addr), displayName,
                                                        TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromInt(static_cast<int32>(*TECast<uint8 *>(addr))); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<uint8 *>(addr) = static_cast<uint8>(data.ToUInt64());
    }
};

template <> struct TEPropertyDrawer<int16>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawInt16(TECast<int16 *>(addr), displayName,
                                                        TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromInt(static_cast<int32>(*TECast<int16 *>(addr))); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<int16 *>(addr) = static_cast<int16>(data.ToInt());
    }
};

template <> struct TEPropertyDrawer<uint16>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawUInt16(TECast<uint16 *>(addr), displayName,
                                                         TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromInt(static_cast<int32>(*TECast<uint16 *>(addr))); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<uint16 *>(addr) = static_cast<uint16>(data.ToUInt64());
    }
};

template <> struct TEPropertyDrawer<uint64>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawUInt64(TECast<uint64 *>(addr), displayName,
                                                         TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromUInt64(*TECast<uint64 *>(addr)); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty() && data != "0")
            *TECast<uint64 *>(addr) = data.ToUInt64();
        else
            *TECast<uint64 *>(addr) = 0;
    }
};

template <> struct TEPropertyDrawer<uint32>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawUInt32(TECast<uint32 *>(addr), displayName,
                                                         TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromInt64(static_cast<int64>(*TECast<uint32 *>(addr))); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<uint32 *>(addr) = static_cast<uint32>(data.ToUInt64());
    }
};

template <> struct TEPropertyDrawer<int64>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawInt64(TECast<int64 *>(addr), displayName,
                                                        TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromInt64(*TECast<int64 *>(addr)); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<int64 *>(addr) = data.ToInt64();
    }
};

template <> struct TEPropertyDrawer<float32>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawFloat32(TECast<float32 *>(addr), displayName,
                                                          TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromFloat(*TECast<float32 *>(addr)); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<float32 *>(addr) = data.ToFloat();
    }
};

template <> struct TEPropertyDrawer<float64>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawFloat64(TECast<float64 *>(addr), displayName,
                                                          TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromDouble(*TECast<float64 *>(addr)); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<float64 *>(addr) = data.ToDouble();
    }
};

template <> struct TEPropertyDrawer<int32>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawInt32(TECast<int32 *>(addr), displayName,
                                                        TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return TEString::FromInt(*TECast<int32 *>(addr)); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<int32 *>(addr) = data.ToInt();
    }
};

template <> struct TEPropertyDrawer<TEString>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        TEString *str = TECast<TEString *>(addr);
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::InputText("##val", *str);
        if (TimeGUI::BeginDragDropTarget())
        {
            TimeGUIDragDropPayload payload = TimeGUI::AcceptDragDropPayload("TE_DND_ASSET_PATH");
            if (payload.Active && payload.Data && payload.DataSize > 0)
            {
                *str = TEString(TECast<const char *>(payload.Data), payload.DataSize);
                edited = true;
            }
            TimeGUI::EndDragDropTarget();
        }
        TEPropertyDrawerLayout::EndRow();
        return edited;
    }
    static TEString Serialize(void *addr) { return *TECast<TEString *>(addr); }
    static void Deserialize(void *addr, const TEString &data) { *TECast<TEString *>(addr) = data; }
};

template <> struct TEPropertyDrawer<bool>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        return TEPropertyDrawerScalarHelpers::DrawBool(TECast<bool *>(addr), displayName,
                                                       TEPropertyDrawerRegistry::GetActiveDrawContext());
    }
    static TEString Serialize(void *addr) { return *TECast<bool *>(addr) ? "true" : "false"; }
    static void Deserialize(void *addr, const TEString &data)
    {
        *TECast<bool *>(addr) = (data == "true" || data == "1");
    }
};

template <> struct TEPropertyDrawer<TEVector2>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        auto *v = TECast<TEVector2 *>(addr);
        float arr[2] = {v->x, v->y};
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::DragFloat2("##val", arr, 0.1f);
        if (edited)
        {
            v->x = arr[0];
            v->y = arr[1];
        }
        TEPropertyDrawerLayout::EndRow();
        return edited;
    }
    static TEString Serialize(void *addr)
    {
        auto v = *TECast<TEVector2 *>(addr);
        return TEString::FromFloat(v.x) + " " + TEString::FromFloat(v.y);
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto parts = data.Split(" ");
        if (parts.size() >= 2)
        {
            auto *v = TECast<TEVector2 *>(addr);
            v->x = parts[0].ToFloat();
            v->y = parts[1].ToFloat();
        }
    }
};

template <> struct TEPropertyDrawer<TEVector>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        auto *v = TECast<TEVector *>(addr);
        float arr[3] = {v->x, v->y, v->z};
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::DragFloat3("##val", arr, 0.1f);
        if (edited)
        {
            v->x = arr[0];
            v->y = arr[1];
            v->z = arr[2];
        }
        TEPropertyDrawerLayout::EndRow();
        return edited;
    }
    static TEString Serialize(void *addr)
    {
        auto v = *TECast<TEVector *>(addr);
        return TEString::FromFloat(v.x) + " " + TEString::FromFloat(v.y) + " " + TEString::FromFloat(v.z);
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto parts = data.Split(" ");
        if (parts.size() >= 3)
        {
            auto *v = TECast<TEVector *>(addr);
            v->x = parts[0].ToFloat();
            v->y = parts[1].ToFloat();
            v->z = parts[2].ToFloat();
        }
    }
};

template <> struct TEPropertyDrawer<TEVector4>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        auto *v = TECast<TEVector4 *>(addr);
        float arr[4] = {v->x, v->y, v->z, v->w};
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::DragFloat4("##val", arr, 0.01f);
        if (edited)
        {
            v->x = arr[0];
            v->y = arr[1];
            v->z = arr[2];
            v->w = arr[3];
        }
        TEPropertyDrawerLayout::EndRow();
        return edited;
    }
    static TEString Serialize(void *addr)
    {
        auto *v = TECast<TEVector4 *>(addr);
        return TEString::FromFloat(v->x) + " " + TEString::FromFloat(v->y) + " " + TEString::FromFloat(v->z) + " " +
               TEString::FromFloat(v->w);
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto parts = data.Split(" ");
        if (parts.size() >= 4)
        {
            auto *v = TECast<TEVector4 *>(addr);
            v->x = parts[0].ToFloat();
            v->y = parts[1].ToFloat();
            v->z = parts[2].ToFloat();
            v->w = parts[3].ToFloat();
        }
    }
};

template <> struct TEPropertyDrawer<TEColor>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        auto *col = TECast<TEColor *>(addr);
        auto &v = col->GetValue();
        static TESet<uint64_t> s_Expanded;
        const uint64_t toggleId = TimeGUI::GetID(displayName + "##TEColorSwatch");

        auto toByte = [](float c) -> int { return static_cast<int>(Clamp(c, 0.0f, 1.0f) * 255.0f + 0.5f); };
        const TEString hexStr =
            TEString::Format("#%02X%02X%02X%02X", toByte(v.r), toByte(v.g), toByte(v.b), toByte(v.a));

        TEPropertyDrawerLayout::BeginRow(displayName);
        TimeGUI::BeginRow(6.0f, 20.0f, UIAlign::Center);
        if (TimeGUI::ColorButton("##val", *col, TEVector2(28.0f, 16.0f)))
        {
            if (s_Expanded.Contains(toggleId))
                s_Expanded.Remove(toggleId);
            else
                s_Expanded.Add(toggleId);
        }
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Click to expand/collapse RGBA sliders");
        TimeGUI::TextMuted(hexStr);
        TimeGUI::EndRow();
        TEPropertyDrawerLayout::EndRow();

        bool edited = false;
        if (s_Expanded.Contains(toggleId))
        {
            TimeGUI::PushID(static_cast<int32_t>(toggleId & 0x7FFFFFFFu));
            edited |= TimeGUI::SliderFloat("R##cR", &v.r, 0.0f, 1.0f, "%.2f");
            edited |= TimeGUI::SliderFloat("G##cG", &v.g, 0.0f, 1.0f, "%.2f");
            edited |= TimeGUI::SliderFloat("B##cB", &v.b, 0.0f, 1.0f, "%.2f");
            edited |= TimeGUI::SliderFloat("A##cA", &v.a, 0.0f, 1.0f, "%.2f");
            TimeGUI::PopID();
        }
        return edited;
    }
    static TEString Serialize(void *addr)
    {
        auto v = TECast<TEColor *>(addr)->GetValue();
        return TEString::FromFloat(v.r) + " " + TEString::FromFloat(v.g) + " " + TEString::FromFloat(v.b) + " " +
               TEString::FromFloat(v.a);
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto parts = data.Split(" ");
        if (parts.size() >= 4)
        {
            auto *v = &TECast<TEColor *>(addr)->GetValue();
            v->r = parts[0].ToFloat();
            v->g = parts[1].ToFloat();
            v->b = parts[2].ToFloat();
            v->a = parts[3].ToFloat();
        }
    }
};

template <> struct TEPropertyDrawer<TERotator>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        TERotator *rot = TECast<TERotator *>(addr);
        float arr[3] = {rot->Pitch, rot->Yaw, rot->Roll};
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::DragFloat3("##val", arr, 0.5f);
        if (edited)
        {
            rot->Pitch = arr[0];
            rot->Yaw = arr[1];
            rot->Roll = arr[2];
        }
        TEPropertyDrawerLayout::EndRow();
        return edited;
    }
    static TEString Serialize(void *addr)
    {
        TERotator *rot = TECast<TERotator *>(addr);
        return TEString::FromFloat(rot->Pitch) + " " + TEString::FromFloat(rot->Yaw) + " " +
               TEString::FromFloat(rot->Roll);
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto parts = data.Split(" ");
        if (parts.size() >= 3)
        {
            TERotator *rot = TECast<TERotator *>(addr);
            rot->Pitch = parts[0].ToFloat();
            rot->Yaw = parts[1].ToFloat();
            rot->Roll = parts[2].ToFloat();
        }
    }
};

template <> struct TEPropertyDrawer<TEScale>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        TEScale *scale = TECast<TEScale *>(addr);
        float arr[3] = {scale->Scale.x, scale->Scale.y, scale->Scale.z};
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::DragFloat3("##val", arr, 0.05f);
        if (edited)
        {
            scale->Scale.x = arr[0];
            scale->Scale.y = arr[1];
            scale->Scale.z = arr[2];
        }
        TEPropertyDrawerLayout::EndRow();
        return edited;
    }
    static TEString Serialize(void *addr)
    {
        TEScale *scale = TECast<TEScale *>(addr);
        return TEString::FromFloat(scale->Scale.x) + " " + TEString::FromFloat(scale->Scale.y) + " " +
               TEString::FromFloat(scale->Scale.z);
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto parts = data.Split(" ");
        if (parts.size() >= 3)
        {
            TEScale *scale = TECast<TEScale *>(addr);
            scale->Scale.x = parts[0].ToFloat();
            scale->Scale.y = parts[1].ToFloat();
            scale->Scale.z = parts[2].ToFloat();
        }
    }
};

template <> struct TEPropertyDrawer<TETransform>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        (void)displayName;
        TETransform *transform = TECast<TETransform *>(addr);
        bool p = TEPropertyDrawer<TEVector>::Draw(&transform->Position, "Position");
        bool r = TEPropertyDrawer<TERotator>::Draw(&transform->Rotation, "Rotation");
        bool s = TEPropertyDrawer<TEScale>::Draw(&transform->Scale, "Scale");
        return p || r || s;
    }
    static TEString Serialize(void *addr)
    {
        TETransform *transform = TECast<TETransform *>(addr);
        return TEPropertyDrawer<TEVector>::Serialize(&transform->Position) + "|" +
               TEPropertyDrawer<TERotator>::Serialize(&transform->Rotation) + "|" +
               TEPropertyDrawer<TEScale>::Serialize(&transform->Scale);
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        TETransform *transform = TECast<TETransform *>(addr);
        auto parts = data.Split("|");
        if (parts.Num() >= 1)
            TEPropertyDrawer<TEVector>::Deserialize(&transform->Position, parts[0].Trim());
        if (parts.Num() >= 2)
            TEPropertyDrawer<TERotator>::Deserialize(&transform->Rotation, parts[1].Trim());
        if (parts.Num() >= 3)
            TEPropertyDrawer<TEScale>::Deserialize(&transform->Scale, parts[2].Trim());
    }
};

// ====================================================================================
// Type-Safe Property Drawers for TEObjectPtr, TEClassPtr, TESoftObjectPtr, TESoftClassPtr
// ====================================================================================

struct TE_API TEPropertyDrawerAssetHelpers
{
    static bool DrawClassPicker(const TEString &displayName, const TEString &ext, TEString &outPath, uint64 &outHandle,
                                const TEString &assetTypeFilter = "");
    static bool DrawAssetPicker(const TEString &displayName, const TEString &ext, TEString &outPath, uint64 &outHandle,
                                const TEString &assetTypeFilter = "");
    static uint64 ResolveAssetHandle(const TEString &path);
    static TEString GetAssetPath(uint64 handle);
};

template <typename T> struct TEAssetExtensionHelper
{
    static TEString GetExtension()
    {
        if constexpr (requires { T::GetStaticExtension(); })
        {
            return T::GetStaticExtension();
        }
        else if constexpr (requires { T().GetDefaultExtension(); })
        {
            T instance;
            return instance.GetDefaultExtension();
        }
        else
        {
            return ".teasset";
        }
    }

    static TEString GetAssetType()
    {
        if constexpr (requires { T::GetStaticAssetType(); })
        {
            return T::GetStaticAssetType();
        }
        else if constexpr (requires { T::StaticClassName; })
        {
            return T::StaticClassName;
        }
        else
        {
            return "";
        }
    }
};

template <typename T> struct TEPropertyDrawer<TEObjectPtr<T>>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        auto *objPtr = TECast<TEObjectPtr<T> *>(addr);
        TEString path =
            objPtr->Handle != NullAssetHandle ? TEPropertyDrawerAssetHelpers::GetAssetPath(objPtr->Handle) : TEString();
        return TEPropertyDrawerAssetHelpers::DrawAssetPicker(displayName, TEAssetExtensionHelper<T>::GetExtension(),
                                                             path, objPtr->Handle,
                                                             TEAssetExtensionHelper<T>::GetAssetType());
    }

    static TEString Serialize(void *addr)
    {
        const auto *objPtr = TECast<const TEObjectPtr<T> *>(addr);
        return objPtr->Handle != NullAssetHandle ? TEPropertyDrawerAssetHelpers::GetAssetPath(objPtr->Handle)
                                                 : TEString();
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto *objPtr = TECast<TEObjectPtr<T> *>(addr);
        objPtr->Handle = !data.IsEmpty() ? TEPropertyDrawerAssetHelpers::ResolveAssetHandle(data) : NullAssetHandle;
    }
};

template <typename T> struct TEPropertyDrawer<TEClassPtr<T>>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        auto *classPtr = TECast<TEClassPtr<T> *>(addr);
        TEString path = classPtr->Handle != NullAssetHandle
                            ? TEPropertyDrawerAssetHelpers::GetAssetPath(classPtr->Handle)
                            : TEString();
        return TEPropertyDrawerAssetHelpers::DrawClassPicker(displayName, TEAssetExtensionHelper<T>::GetExtension(),
                                                             path, classPtr->Handle);
    }

    static TEString Serialize(void *addr)
    {
        const auto *classPtr = TECast<const TEClassPtr<T> *>(addr);
        return classPtr->Handle != NullAssetHandle ? TEPropertyDrawerAssetHelpers::GetAssetPath(classPtr->Handle)
                                                   : TEString();
    }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto *classPtr = TECast<TEClassPtr<T> *>(addr);
        classPtr->Handle = !data.IsEmpty() ? TEPropertyDrawerAssetHelpers::ResolveAssetHandle(data) : NullAssetHandle;
    }
};

template <typename T> struct TEPropertyDrawer<TESoftObjectPtr<T>>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        auto *softPtr = TECast<TESoftObjectPtr<T> *>(addr);
        return TEPropertyDrawerAssetHelpers::DrawAssetPicker(displayName, TEAssetExtensionHelper<T>::GetExtension(),
                                                             softPtr->Path, softPtr->Handle,
                                                             TEAssetExtensionHelper<T>::GetAssetType());
    }

    static TEString Serialize(void *addr) { return TECast<TESoftObjectPtr<T> *>(addr)->Path; }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto *softPtr = TECast<TESoftObjectPtr<T> *>(addr);
        softPtr->Path = data;
        softPtr->Handle = !data.IsEmpty() ? TEPropertyDrawerAssetHelpers::ResolveAssetHandle(data) : NullAssetHandle;
    }
};

template <typename T> struct TEPropertyDrawer<TESoftClassPtr<T>>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        auto *softPtr = TECast<TESoftClassPtr<T> *>(addr);
        return TEPropertyDrawerAssetHelpers::DrawClassPicker(displayName, TEAssetExtensionHelper<T>::GetExtension(),
                                                             softPtr->Path, softPtr->Handle);
    }

    static TEString Serialize(void *addr) { return TECast<TESoftClassPtr<T> *>(addr)->Path; }
    static void Deserialize(void *addr, const TEString &data)
    {
        auto *softPtr = TECast<TESoftClassPtr<T> *>(addr);
        softPtr->Path = data;
        softPtr->Handle = !data.IsEmpty() ? TEPropertyDrawerAssetHelpers::ResolveAssetHandle(data) : NullAssetHandle;
    }
};

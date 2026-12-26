#pragma once
#include "TEColor.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TENumeric.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEArray.hpp"
#include "Reflection/TETypeIds.hpp"
#include "TimeGUI.hpp"
#include "AssetWorld.hpp"

// Extensible, flat TETypeId-indexed property drawer registry (zero source edits for plugins/games).
using TEPropertyDrawFn = TEFunction<bool(void *, const TEString &)>;
using TEPropertyKindDrawFn = TEFunction<bool(TETypeId, void *, const TEString &)>;
using TEPropertyContainerDrawFn = TEFunction<bool(TETypeId, TETypeId, void *, const TEString &)>;

class TE_API TEPropertyDrawerRegistry
{
public:
    static TEPropertyDrawerRegistry &Get();

    void RegisterTypeDrawer(TETypeId typeId, TEPropertyDrawFn drawFn);
    void RegisterTypeDrawerByName(const TEString &typeName, TEPropertyDrawFn drawFn);
    void RegisterKindDrawer(uint8_t typeKind, TEPropertyKindDrawFn drawFn);
    void RegisterContainerDrawer(TEContainerKind containerKind, TEPropertyContainerDrawFn drawFn);

    bool DrawByTypeId(TETypeId typeId, void *addr, const TEString &displayName,
                      TEContainerKind container = TEContainerKind::Single,
                      TETypeId keyTypeId = TE_INVALID_TYPE_ID) const;
    bool DrawByTypeName(const TEString &typeName, void *addr, const TEString &displayName,
                        TEContainerKind container = TEContainerKind::Single) const;

    bool HasTypeDrawer(TETypeId typeId) const;
    void Clear();

private:
    TEArray<TEPropertyDrawFn> m_DrawersByTypeId;
    TEPropertyKindDrawFn m_KindDrawers[5];
    TEPropertyContainerDrawFn m_ContainerDrawers[4];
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

template <> struct TEPropertyDrawer<uint64>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        TEString cleanName = displayName;
        int hashPos = cleanName.Find("###");
        if (hashPos != -1)
            cleanName = cleanName.Mid(0, TECast<size_t>(hashPos));
        TimeGUI::Text(cleanName + ": " + TEString::FromInt64(TECast<int64>(*TECast<uint64 *>(addr))));
        return false;
    }
    static TEString Serialize(void *addr) { return TEString::FromInt64(TECast<int64>(*TECast<uint64 *>(addr))); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty() && data != "0")
            *TECast<uint64 *>(addr) = TECast<uint64>(data.ToInt64());
        else
            *TECast<uint64 *>(addr) = 0;
    }
};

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

    static void BeginRow(const TEString &displayName, float32 labelWidth = 100.0f)
    {
        TimeGUI::PushID(displayName.c_str());
        TimeGUI::Columns(2);
        TimeGUI::SetColumnWidth(0, labelWidth);
        TimeGUI::Text(CleanDisplayLabel(displayName));
        TimeGUI::NextColumn();
        TimeGUI::SetNextItemWidth(-1.0f);
    }

    static void EndRow()
    {
        TimeGUI::Columns(1);
        TimeGUI::PopID();
    }
};

template <> struct TEPropertyDrawer<float32>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::DragFloat("##val", TECast<float32 *>(addr), 0.1f);
        TEPropertyDrawerLayout::EndRow();
        return edited;
    }
    static TEString Serialize(void *addr) { return TEString::FromFloat(*TECast<float32 *>(addr)); }
    static void Deserialize(void *addr, const TEString &data)
    {
        if (!data.empty())
            *TECast<float32 *>(addr) = data.ToFloat();
    }
};

template <> struct TEPropertyDrawer<int32>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::DragInt("##val", TECast<int32 *>(addr), 1.0f);
        TEPropertyDrawerLayout::EndRow();
        return edited;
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
            if (const auto *payload = TimeGUI::AcceptDragDropPayload("TE_DND_ASSET_PATH"))
            {
                *str = TEString(TECast<const char *>(payload->Data), payload->DataSize);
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
        TEPropertyDrawerLayout::BeginRow(displayName);
        bool edited = TimeGUI::Checkbox("##val", TECast<bool *>(addr));
        TEPropertyDrawerLayout::EndRow();
        return edited;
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
        return UIUtils::DrawVec2Control(displayName, *TECast<TEVector2 *>(addr));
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
        return UIUtils::DrawVec3Control(displayName, *TECast<TEVector *>(addr));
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
        if (TimeGUI::DragFloat4(displayName.c_str(), arr, 0.01f))
        {
            v->x = arr[0];
            v->y = arr[1];
            v->z = arr[2];
            v->w = arr[3];
            return true;
        }
        return false;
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
        return UIUtils::DrawColorControl(displayName, *TECast<TEColor *>(addr));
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
        TEVector euler = rot->ToVec3();
        if (UIUtils::DrawVec3Control(displayName, euler, 0.0f))
        {
            rot->Pitch = euler.x;
            rot->Yaw = euler.y;
            rot->Roll = euler.z;
            return true;
        }
        return false;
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
        return UIUtils::DrawVec3Control(displayName, scale->Scale, 1.0f);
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

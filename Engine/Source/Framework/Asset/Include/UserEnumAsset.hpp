#pragma once

#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

// Pure-data UserEnum asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API UserEnumAsset
{
    GENERATED_BODY(UserEnumAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewEnum";
    TE_PROPERTY(DisplayName = "Bitmask")
    bool IsBitmask = false;

    TEString SourcePath;
    TEArray<TEEnumEntry> Entries;

    void AddEntry(const TEString &name, int64 value, const TEString &displayName = "");
    void RemoveEntry(size_t index);
    void RegisterInReflection() const;

    static bool LoadFromFile(UserEnumAsset &outAsset, const TEString &path);
    static bool SaveToFile(UserEnumAsset &asset, const TEString &path);
};

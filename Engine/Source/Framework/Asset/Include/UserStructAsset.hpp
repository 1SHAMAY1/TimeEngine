#pragma once

#include "PreRequisites.h"
#include "DataAsset.hpp"
#include "Reflection/TEReflection.hpp"

struct TE_API UserStructField
{
    TEString Name;
    TEString TypeName = "Float";
    TEContainerKind Container = TEContainerKind::Single;
    DataPropertyValue DefaultValue;
    TEScope<TEPropertySpec> RareSpec; // Lazy 8-byte cold metadata (nullptr until customized)

    UserStructField() = default;
    UserStructField(const UserStructField &other)
        : Name(other.Name), TypeName(other.TypeName), Container(other.Container), DefaultValue(other.DefaultValue)
    {
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
    }
    UserStructField &operator=(const UserStructField &other)
    {
        if (this == &other)
            return *this;
        Name = other.Name;
        TypeName = other.TypeName;
        Container = other.Container;
        DefaultValue = other.DefaultValue;
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
        else
            RareSpec.Reset();
        return *this;
    }
    UserStructField(UserStructField &&) noexcept = default;
    UserStructField &operator=(UserStructField &&) noexcept = default;

    TEPropertySpec &EnsureSpec()
    {
        if (!RareSpec)
            RareSpec = CreateScope<TEPropertySpec>();
        return *RareSpec;
    }
    void TrimSpecIfDefault()
    {
        if (RareSpec && RareSpec->IsDefault())
            RareSpec.Reset();
    }
};

// Pure-data UserStruct asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API UserStructAsset
{
    GENERATED_BODY(UserStructAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewStruct";

    TEString SourcePath;
    TEArray<UserStructField> Fields;

    void AddField(const UserStructField &field) { Fields.Add(field); }
    void RemoveField(size_t index);
    void RegisterInReflection() const;

    static bool LoadFromFile(UserStructAsset &outAsset, const TEString &path);
    static bool SaveToFile(UserStructAsset &asset, const TEString &path);
};

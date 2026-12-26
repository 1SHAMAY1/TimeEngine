#pragma once

#include "PreRequisites.h"
#include "DataAsset.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "Reflection/TEReflection.hpp"

class TEViewModel;

struct ViewModelFieldDef
{
    TEString Name = "NewField";
    DataPropertyValue Value;
    TEString ComputedExpr = "";       // Optional TScript/expression description
    TEScope<TEPropertySpec> RareSpec; // Lazy 8-byte cold metadata (nullptr until customized)

    ViewModelFieldDef() = default;
    ViewModelFieldDef(const ViewModelFieldDef &other)
        : Name(other.Name), Value(other.Value), ComputedExpr(other.ComputedExpr)
    {
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
    }
    ViewModelFieldDef &operator=(const ViewModelFieldDef &other)
    {
        if (this == &other)
            return *this;
        Name = other.Name;
        Value = other.Value;
        ComputedExpr = other.ComputedExpr;
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
        else
            RareSpec.Reset();
        return *this;
    }
    ViewModelFieldDef(ViewModelFieldDef &&) noexcept = default;
    ViewModelFieldDef &operator=(ViewModelFieldDef &&) noexcept = default;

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

/**
 * Pure-data designer-authored reusable ViewModel Asset (.teasset) stored in AssetWorld ECS chunks.
 * Holds typed fields (DataPropertyValue — all engine types, structs, enums, asset refs)
 * that can be attached to 1 or many UIAsset (.teasset) files without writing C++.
 */
TE_STRUCT()
struct TE_API ViewModelAsset
{
    GENERATED_BODY(ViewModelAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewViewModel";

    TEArray<ViewModelFieldDef> Fields;

    ViewModelAsset() = default;
    explicit ViewModelAsset(const TEString &name) : Name(name) {}

    const TEString &GetName() const { return Name; }
    void SetName(const TEString &name) { Name = name; }

    TEArray<ViewModelFieldDef> &GetFieldsMutable() { return Fields; }
    const TEArray<ViewModelFieldDef> &GetFields() const { return Fields; }
    void AddField(const ViewModelFieldDef &field) { Fields.Add(field); }
    void ClearFields() { Fields.Clear(); }

    bool LoadFromFile(const TEString &path) { return LoadFromFile(*this, path); }
    bool SaveToFile(const TEString &path) const { return SaveToFile(*this, path); }

    TERef<TEViewModel> CreateRuntimeViewModel() const;

    static TERef<TEViewModel> CreateFromPath(const TEString &assetPath);
    static bool LoadFromFile(ViewModelAsset &outAsset, const TEString &path);
    static bool SaveToFile(const ViewModelAsset &asset, const TEString &path);
};

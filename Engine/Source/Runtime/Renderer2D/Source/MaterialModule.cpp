#include "PreRequisites.h"
#include "MaterialModule.hpp"
#include "AssetManager.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Material.hpp"
#include "MaterialSerializer.hpp"
#include "Utils/TEFileSystem.hpp"

TEMap<TEString, TERef<IMaterialModule>> MaterialModuleRegistry::s_Modules;
bool MaterialModuleRegistry::s_BuiltinsRegistered = false;

namespace
{
MaterialParamEntry MakeFloatParam(const TEString &name, float32 val)
{
    MaterialParamEntry e;
    e.Name = name;
    e.NameHash = MaterialParamEntry::ComputeHash(name);
    e.Type = EMaterialParamType::Float;
    e.FloatVal = val;
    return e;
}

MaterialParamEntry MakeVec2Param(const TEString &name, const TEVector2 &val)
{
    MaterialParamEntry e;
    e.Name = name;
    e.NameHash = MaterialParamEntry::ComputeHash(name);
    e.Type = EMaterialParamType::Vec2;
    e.Vec2Val = val;
    return e;
}

MaterialParamEntry MakeColorParam(const TEString &name, const TEColor &val)
{
    MaterialParamEntry e;
    e.Name = name;
    e.NameHash = MaterialParamEntry::ComputeHash(name);
    e.Type = EMaterialParamType::Color;
    e.ColorVal = val;
    return e;
}

class ModUVScroll : public IMaterialModule
{
public:
    TEString GetModuleName() const override { return "Mod_UVScroll"; }
    TEString GetCategory() const override { return "UV"; }
    void DeclareDefaultParams(TEArray<MaterialParamEntry> &out) const override
    {
        out.Add(MakeVec2Param("u_UVScrollSpeed", TEVector2(0.1f, 0.0f)));
    }
    void Apply(const Material &mat, const TERef<Shader> &shader, float32 timeSeconds) const override
    {
        if (!shader)
            return;
        TEVector2 speed = mat.GetVec2("u_UVScrollSpeed", TEVector2(0.1f, 0.0f));
        shader->SetUniform2f("u_UVOffset", TEVector2(speed.x * timeSeconds, speed.y * timeSeconds));
    }
};

class ModDissolveNoise : public IMaterialModule
{
public:
    TEString GetModuleName() const override { return "Mod_DissolveNoise"; }
    TEString GetCategory() const override { return "Effects"; }
    void DeclareDefaultParams(TEArray<MaterialParamEntry> &out) const override
    {
        out.Add(MakeFloatParam("u_DissolveThreshold", 0.0f));
        out.Add(MakeFloatParam("u_DissolveEdgeWidth", 0.05f));
        out.Add(MakeColorParam("u_DissolveEdgeColor", TEColor(1.0f, 0.45f, 0.1f, 1.0f)));
    }
};

class ModFresnelRim : public IMaterialModule
{
public:
    TEString GetModuleName() const override { return "Mod_FresnelRim"; }
    TEString GetCategory() const override { return "Lighting"; }
    EMaterialQualityLevel GetMinQuality() const override { return EMaterialQualityLevel::Medium; }
    void DeclareDefaultParams(TEArray<MaterialParamEntry> &out) const override
    {
        out.Add(MakeFloatParam("u_FresnelPower", 3.0f));
        out.Add(MakeColorParam("u_FresnelColor", TEColor(0.5f, 0.85f, 1.0f, 1.0f)));
    }
};

class ModFlipBookUV : public IMaterialModule
{
public:
    TEString GetModuleName() const override { return "Mod_FlipBookUV"; }
    TEString GetCategory() const override { return "UV"; }
    void DeclareDefaultParams(TEArray<MaterialParamEntry> &out) const override
    {
        out.Add(MakeVec2Param("u_FlipBookGrid", TEVector2(4.0f, 4.0f)));
        out.Add(MakeFloatParam("u_FlipBookFPS", 12.0f));
    }
    void Apply(const Material &mat, const TERef<Shader> &shader, float32 timeSeconds) const override
    {
        if (!shader)
            return;
        TEVector2 grid = mat.GetVec2("u_FlipBookGrid", TEVector2(4.0f, 4.0f));
        float32 fps = mat.GetFloat("u_FlipBookFPS", 12.0f);
        int32 cols = grid.x > 0.5f ? static_cast<int32>(grid.x) : 1;
        int32 rows = grid.y > 0.5f ? static_cast<int32>(grid.y) : 1;
        int32 total = cols * rows;
        int32 frame = total > 0 ? (static_cast<int32>(timeSeconds * fps) % total) : 0;
        shader->SetUniform1i("u_FlipBookFrame", frame);
    }
};

class ModOutline2D : public IMaterialModule
{
public:
    TEString GetModuleName() const override { return "Mod_Outline2D"; }
    TEString GetCategory() const override { return "2D"; }
    void DeclareDefaultParams(TEArray<MaterialParamEntry> &out) const override
    {
        out.Add(MakeFloatParam("u_OutlineThickness", 1.0f));
        out.Add(MakeColorParam("u_OutlineColor", TEColor(0.0f, 0.0f, 0.0f, 1.0f)));
    }
};
} // namespace

MaterialModuleAsset::MaterialModuleAsset() = default;

void MaterialModuleAsset::DeclareDefaultParams(TEArray<MaterialParamEntry> &outParams) const
{
    for (size_t i = 0; i < m_Variables.Num(); ++i)
        outParams.Add(m_Variables[i]);
}

void MaterialModuleAsset::Apply(const Material &material, const TERef<Shader> &shader, float32 timeSeconds) const
{
    (void)material;
    (void)timeSeconds;
    if (!shader)
        return;
    for (size_t i = 0; i < m_Variables.Num(); ++i)
    {
        const auto &v = m_Variables[i];
        if (v.Type == EMaterialParamType::Float)
            shader->SetUniform1f(v.Name, v.FloatVal);
        else if (v.Type == EMaterialParamType::Color)
        {
            auto c = v.ColorVal.GetValue();
            shader->SetUniform4f(v.Name, TEVector4(c.r, c.g, c.b, c.a));
        }
    }
}

bool MaterialModuleAsset::LoadFromFile(const TEString &path)
{
    return MaterialSerializer::DeserializeModule(path, *this);
}

void MaterialModuleAsset::CreateDefaultOnDisk(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "Mod_Custom";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    MaterialModuleAsset mod;
    mod.SetName(finalPath.GetStem());
    mod.GetVariables().Add(MakeFloatParam("Intensity", 1.0f));
    mod.SetTScriptSource("// MaterialModule TScript\nfunc OnConfigure() {\n}\n");
    MaterialSerializer::SerializeModule(finalPath, mod);
}

void MaterialModuleRegistry::RegisterBuiltinModules()
{
    if (s_BuiltinsRegistered)
        return;
    s_BuiltinsRegistered = true;

    RegisterModule("Mod_UVScroll", CreateRef<ModUVScroll>());
    RegisterModule("Mod_DissolveNoise", CreateRef<ModDissolveNoise>());
    RegisterModule("Mod_FresnelRim", CreateRef<ModFresnelRim>());
    RegisterModule("Mod_FlipBookUV", CreateRef<ModFlipBookUV>());
    RegisterModule("Mod_Outline2D", CreateRef<ModOutline2D>());
}

void MaterialModuleRegistry::RegisterModule(const TEString &name, const TERef<IMaterialModule> &module)
{
    if (!name.IsEmpty() && module)
        s_Modules[name] = module;
}

TERef<IMaterialModule> MaterialModuleRegistry::GetModule(const TEString &nameOrPath)
{
    RegisterBuiltinModules();
    if (s_Modules.Contains(nameOrPath))
        return s_Modules[nameOrPath];

    // Lazy-load standalone MaterialModule .teasset if path exists
    if (TEFileSystem::Exists(nameOrPath))
    {
        auto assetMod = CreateRef<MaterialModuleAsset>();
        if (assetMod->LoadFromFile(nameOrPath))
        {
            s_Modules[nameOrPath] = assetMod;
            return assetMod;
        }
    }
    return nullptr;
}

TEArray<TEString> MaterialModuleRegistry::GetRegisteredModuleNames()
{
    RegisterBuiltinModules();
    TEArray<TEString> names;
    for (const auto &[k, v] : s_Modules)
        names.Add(k);
    return names;
}

uint32 MaterialModuleRegistry::GetModuleCount()
{
    RegisterBuiltinModules();
    return static_cast<uint32>(s_Modules.Size());
}

static AssetTypeDescriptor MakeMaterialModuleAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "MaterialModule";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<MaterialModuleAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Core/MaterialIcon.png";
    desc.DefaultHoverDescription = "Reusable Material Module (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto mod = CreateRef<MaterialModuleAsset>();
        if (!mod->LoadFromFile(path))
            return false;
        w.SetPayloadRef<MaterialModuleAsset>(h, mod);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto mod = w.GetPayloadRef<MaterialModuleAsset>(h);
        return mod && MaterialSerializer::SerializeModule(path, *mod);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcMod = w.GetPayloadRef<MaterialModuleAsset>(src);
        if (!srcMod)
            return false;
        auto copy = CreateRef<MaterialModuleAsset>();
        *copy = *srcMod;
        w.SetPayloadRef<MaterialModuleAsset>(dst, copy);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto mod = CreateRef<MaterialModuleAsset>();
        mod->SetName(name.IsEmpty() ? "NewMaterialModule" : name);
        w.SetPayloadRef<MaterialModuleAsset>(h, mod);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        MaterialModuleAsset::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(MaterialModule, MakeMaterialModuleAssetDescriptor())

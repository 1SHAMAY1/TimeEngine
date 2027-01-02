#pragma once
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"
#include "TEColor.hpp"
#include "Texture.hpp"

TE_ENUM()
enum class EMaterialDomain : uint8
{
    Surface2D = 0,
    Surface3D,
    UI,
    PostProcess,
    Particle
};

TE_ENUM()
enum class EMaterialBlendMode : uint8
{
    Opaque = 0,
    AlphaBlend,
    Additive,
    Multiply,
    PremultipliedAlpha
};

TE_ENUM()
enum class EMaterialCullMode : uint8
{
    None = 0,
    Back,
    Front
};

TE_ENUM()
enum class EMaterialEvalMode : uint8
{
    Auto = 0,
    GPU,
    CPU,
    Hybrid
};

TE_ENUM()
enum class EMaterialQualityLevel : uint8
{
    Low = 0, // Potato-PC safe: minimal passes, reduced samples, throttled TScript tick
    Medium,
    High,
    Ultra,
    Auto
};

TE_ENUM()
enum class EMaterialParamType : uint8
{
    Float = 0,
    Int,
    Bool,
    Vec2,
    Vec3,
    Vec4,
    Color,
    Mat4,
    Texture
};

struct TE_API MaterialRenderState
{
    EMaterialBlendMode BlendMode = EMaterialBlendMode::AlphaBlend;
    EMaterialCullMode CullMode = EMaterialCullMode::None;
    bool DepthTest = false;
    bool DepthWrite = false;
    bool Wireframe = false;
};

struct TE_API MaterialParamEntry
{
    TEString Name;
    uint32 NameHash = 0;
    EMaterialParamType Type = EMaterialParamType::Float;
    float32 FloatVal = 0.0f;
    int32 IntVal = 0;
    bool BoolVal = false;
    TEVector2 Vec2Val = TEVector2(0.0f, 0.0f);
    TEVector Vec3Val = TEVector(0.0f, 0.0f, 0.0f);
    TEVector4 Vec4Val = TEVector4(0.0f, 0.0f, 0.0f, 1.0f);
    TEColor ColorVal = TEColor::White();
    TEMatrix4 Mat4Val = TEMatrix4(1.0f);
    TEString TexturePath;
    int32 TextureSlot = -1;
    bool Exposed = true;

    // Transient non-serialized texture lookup cache (epoch-invalidated via AssetManager::GetCacheEpoch())
    mutable TERef<Texture> CachedTexture;
    mutable uint64 CachedTextureEpoch = 0;

    static uint32 ComputeHash(const TEString &name)
    {
        uint32 hash = 2166136261u;
        const char *str = name.c_str();
        if (str)
        {
            while (*str)
            {
                hash ^= static_cast<uint32>(static_cast<uint8>(*str++));
                hash *= 16777619u;
            }
        }
        return hash;
    }

    static TEString TypeToString(EMaterialParamType type)
    {
        switch (type)
        {
        case EMaterialParamType::Float:
            return "float";
        case EMaterialParamType::Int:
            return "int";
        case EMaterialParamType::Bool:
            return "bool";
        case EMaterialParamType::Vec2:
            return "TEVector2";
        case EMaterialParamType::Vec3:
            return "TEVector";
        case EMaterialParamType::Vec4:
            return "TEVector4";
        case EMaterialParamType::Color:
            return "TEColor";
        case EMaterialParamType::Mat4:
            return "TEMatrix4";
        case EMaterialParamType::Texture:
            return "Texture";
        default:
            return "float";
        }
    }

    static EMaterialParamType StringToType(const TEString &str)
    {
        if (str.Equals("Int", ESearchCase::IgnoreCase) || str.Equals("int32", ESearchCase::IgnoreCase))
            return EMaterialParamType::Int;
        if (str.Equals("Bool", ESearchCase::IgnoreCase))
            return EMaterialParamType::Bool;
        if (str.Equals("TEVector2", ESearchCase::IgnoreCase) || str.Equals("Vector2", ESearchCase::IgnoreCase) ||
            str.Equals("vec2", ESearchCase::IgnoreCase))
            return EMaterialParamType::Vec2;
        if (str.Equals("TEVector", ESearchCase::IgnoreCase) || str.Equals("Vector3", ESearchCase::IgnoreCase) ||
            str.Equals("vec3", ESearchCase::IgnoreCase))
            return EMaterialParamType::Vec3;
        if (str.Equals("TEVector4", ESearchCase::IgnoreCase) || str.Equals("Vector4", ESearchCase::IgnoreCase) ||
            str.Equals("vec4", ESearchCase::IgnoreCase))
            return EMaterialParamType::Vec4;
        if (str.Equals("TEColor", ESearchCase::IgnoreCase) || str.Equals("Color", ESearchCase::IgnoreCase))
            return EMaterialParamType::Color;
        if (str.Equals("TEMatrix4", ESearchCase::IgnoreCase) || str.Equals("mat4", ESearchCase::IgnoreCase))
            return EMaterialParamType::Mat4;
        if (str.Equals("Texture", ESearchCase::IgnoreCase) || str.Equals("Texture2D", ESearchCase::IgnoreCase))
            return EMaterialParamType::Texture;
        return EMaterialParamType::Float;
    }
};

struct TE_API MaterialScalabilityProfile
{
    EMaterialQualityLevel QualityLevel = EMaterialQualityLevel::Auto;
    uint32 MaxActiveInstances = 2048;
    uint32 MaxShaderVariants = 256;
    bool EnablePostProcessExtras = true;
    float32 TScriptTickIntervalMs = 16.0f;
    uint64 MemoryBudgetBytes = 64ull * 1024ull * 1024ull; // 64 MB default budget

    static MaterialScalabilityProfile ForQuality(EMaterialQualityLevel level)
    {
        MaterialScalabilityProfile p;
        p.QualityLevel = level;
        switch (level)
        {
        case EMaterialQualityLevel::Low:
            p.MaxActiveInstances = 512;
            p.MaxShaderVariants = 64;
            p.EnablePostProcessExtras = false;
            p.TScriptTickIntervalMs = 33.3f; // 30Hz cap on potato PCs
            p.MemoryBudgetBytes = 16ull * 1024ull * 1024ull;
            break;
        case EMaterialQualityLevel::Medium:
            p.MaxActiveInstances = 1024;
            p.MaxShaderVariants = 128;
            p.EnablePostProcessExtras = true;
            p.TScriptTickIntervalMs = 16.6f;
            p.MemoryBudgetBytes = 32ull * 1024ull * 1024ull;
            break;
        case EMaterialQualityLevel::High:
            p.MaxActiveInstances = 2048;
            p.MaxShaderVariants = 256;
            p.EnablePostProcessExtras = true;
            p.TScriptTickIntervalMs = 8.3f;
            p.MemoryBudgetBytes = 64ull * 1024ull * 1024ull;
            break;
        case EMaterialQualityLevel::Ultra:
            p.MaxActiveInstances = 4096;
            p.MaxShaderVariants = 512;
            p.EnablePostProcessExtras = true;
            p.TScriptTickIntervalMs = 0.0f;
            p.MemoryBudgetBytes = 128ull * 1024ull * 1024ull;
            break;
        default:
            break;
        }
        return p;
    }
};

struct TE_API MaterialMemoryStats
{
    uint32 LoadedMaterials = 0;
    uint32 ActiveInstances = 0;
    uint32 LoadedCollections = 0;
    uint32 RegisteredModules = 0;
    uint64 EstimatedParamBytes = 0;
};

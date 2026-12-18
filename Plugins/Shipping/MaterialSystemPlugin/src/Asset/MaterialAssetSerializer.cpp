#include "Asset/MaterialAssetSerializer.hpp"
#include "Graph/GraphSerializer.hpp"
#include "Log.h"
#include "Graph/MaterialNodeRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

bool MaterialAssetSerializer::SerializeMaterial(const MaterialAsset &asset, const TEString &filepath)
{
    TEString text;
    text += "MaterialAsset: " + asset.GetName() + "\n";
    text += "Handle: " + TEString::FromUInt64(asset.GetHandle()) + "\n";
    text += "BlendMode: " + asset.GetCompileResult().BlendMode + "\n";
    text += "ShadingModel: " + asset.GetCompileResult().ShadingModel + "\n";
    text += "TwoSided: " + TEString::FromInt(asset.GetCompileResult().TwoSided ? 1 : 0) + "\n\n";

    GraphSerializer graphSer(const_cast<Graph &>(asset.GetGraph()));
    TEString graphText;
    if (graphSer.SerializeToString(graphText))
    {
        text += graphText;
    }

    if (!TEFileSystem::WriteAllText(filepath, text))
    {
        TE_CORE_ERROR("MaterialAssetSerializer: Failed to open {0} for writing", filepath);
        return false;
    }

    return true;
}

bool MaterialAssetSerializer::DeserializeMaterial(MaterialAsset &asset, const TEString &filepath)
{
    if (!TEFileSystem::Exists(filepath))
    {
        TE_CORE_ERROR("MaterialAssetSerializer: Failed to open {0} for reading", filepath);
        return false;
    }

    TEString text = TEFileSystem::ReadAllText(filepath);
    TEArray<TEString> lines = text.Split('\n');
    TEString graphSection;
    bool inGraph = false;

    for (const auto &rawLine : lines)
    {
        TEString line = rawLine.Trim();
        if (line.StartsWith("MaterialAsset: "))
        {
            asset.SetName(line.Mid(15));
        }
        else if (line.StartsWith("Handle: "))
        {
            asset.SetHandle(TECast<uint64_t>(line.Mid(8).ToInt64()));
        }
        else if (line.StartsWith("Graph: "))
        {
            inGraph = true;
            graphSection += line + "\n";
        }
        else if (inGraph)
        {
            graphSection += line + "\n";
        }
    }

    if (inGraph)
    {
        GraphSerializer graphSer(asset.GetGraph());
        graphSer.DeserializeFromString(graphSection, [](const TEString &type)
                                       { return MaterialNodeRegistry::CreateNodeByType(type); });
    }

    asset.Recompile();
    return true;
}

bool MaterialAssetSerializer::SerializeInstance(const MaterialInstanceAsset &asset, const TEString &filepath)
{
    TEString text;
    text += "MaterialInstanceAsset: " + asset.GetName() + "\n";
    text += "Handle: " + TEString::FromUInt64(asset.GetHandle()) + "\n";
    text += "ParentMaterial: " + asset.GetParentMaterialPath() + "\n";

    text += "ScalarOverridesCount: " + TEString::FromInt(TECast<int>(asset.GetScalarOverrides().Num())) + "\n";
    for (const auto &pair : asset.GetScalarOverrides())
    {
        text += "  Scalar: " + pair.first + "=" + TEString::FromFloat(pair.second) + "\n";
    }

    text += "VectorOverridesCount: " + TEString::FromInt(TECast<int>(asset.GetVectorOverrides().Num())) + "\n";
    for (const auto &pair : asset.GetVectorOverrides())
    {
        const auto &v = pair.second;
        text += "  Vector: " + pair.first + "=" + TEString::FromFloat(v.x) + " " + TEString::FromFloat(v.y) + " "
             + TEString::FromFloat(v.z) + " " + TEString::FromFloat(v.w) + "\n";
    }

    text += "TextureOverridesCount: " + TEString::FromInt(TECast<int>(asset.GetTextureOverrides().Num())) + "\n";
    for (const auto &pair : asset.GetTextureOverrides())
    {
        text += "  Texture: " + pair.first + "=" + pair.second + "\n";
    }

    if (!TEFileSystem::WriteAllText(filepath, text))
    {
        TE_CORE_ERROR("MaterialAssetSerializer: Failed to open instance {0} for writing", filepath);
        return false;
    }

    return true;
}

bool MaterialAssetSerializer::DeserializeInstance(MaterialInstanceAsset &asset, const TEString &filepath)
{
    if (!TEFileSystem::Exists(filepath))
    {
        TE_CORE_ERROR("MaterialAssetSerializer: Failed to open instance {0} for reading", filepath);
        return false;
    }

    TEString text = TEFileSystem::ReadAllText(filepath);
    TEArray<TEString> lines = text.Split('\n');

    for (const auto &rawLine : lines)
    {
        TEString line = rawLine.Trim();
        if (line.StartsWith("MaterialInstanceAsset: "))
        {
            asset.SetName(line.Mid(23));
        }
        else if (line.StartsWith("Handle: "))
        {
            asset.SetHandle(TECast<uint64_t>(line.Mid(8).ToInt64()));
        }
        else if (line.StartsWith("ParentMaterial: "))
        {
            asset.SetParentMaterialPath(line.Mid(16));
        }
        else if (line.StartsWith("Scalar: "))
        {
            TEString content = line.Mid(8);
            int eqPos = content.Find("=");
            if (eqPos >= 0)
            {
                TEString k = content.Left(eqPos);
                float val = content.Mid(eqPos + 1).ToFloat();
                asset.SetScalarOverride(k, val);
            }
        }
        else if (line.StartsWith("Vector: "))
        {
            TEString content = line.Mid(8);
            int eqPos = content.Find("=");
            if (eqPos >= 0)
            {
                TEString k = content.Left(eqPos);
                auto vParts = content.Mid(eqPos + 1).Split(' ');
                if (vParts.Num() >= 4)
                {
                    float x = vParts[0].ToFloat();
                    float y = vParts[1].ToFloat();
                    float z = vParts[2].ToFloat();
                    float w = vParts[3].ToFloat();
                    asset.SetVectorOverride(k, TEVector4(x, y, z, w));
                }
            }
        }
        else if (line.StartsWith("Texture: "))
        {
            TEString content = line.Mid(9);
            int eqPos = content.Find("=");
            if (eqPos >= 0)
            {
                TEString k = content.Left(eqPos);
                TEString path = content.Mid(eqPos + 1);
                asset.SetTextureOverride(k, path);
            }
        }
    }

    return true;
}

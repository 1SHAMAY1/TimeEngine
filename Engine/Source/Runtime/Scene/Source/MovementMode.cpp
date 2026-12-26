#include "PreRequisites.h"
#include "MovementMode.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"

bool MovementMode::SaveToFile(const TEString &path)
{
    TEString out;
    out += "MovementMode: " + m_Name + "\n";
    for (const auto &kv : m_Variables)
    {
        const auto &v = kv.second;
        TEString typeStr = "string";
        TEString valStr = v.AsString();
        if (v.IsNumber())
        {
            typeStr = "number";
            valStr = TEString::FromFloat(static_cast<float>(v.AsNumber()));
        }
        else if (v.IsBool())
        {
            typeStr = "bool";
            valStr = v.AsBool() ? "true" : "false";
        }
        else if (v.IsVec2())
        {
            typeStr = "vec2";
            TEVector2 vec = v.AsVec2();
            valStr = TEString::FromFloat(vec.x) + "," + TEString::FromFloat(vec.y);
        }
        out += "Var=" + kv.first + "|" + typeStr + "|" + valStr + "\n";
    }
    out += "---SOURCE---\n";
    out += m_SourceText;
    return TEFileSystem::WriteAllText(path, out);
}

bool MovementMode::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;
    TEString content = TEFileSystem::ReadAllText(path);
    m_Name = path.GetStem();
    m_Variables.Clear();

    int srcMarker = content.Find("---SOURCE---\n");
    TEString header = (srcMarker >= 0) ? content.Mid(0, static_cast<size_t>(srcMarker)) : content;
    if (srcMarker >= 0)
        m_SourceText = content.Mid(static_cast<size_t>(srcMarker) + 13);

    TEArray<TEString> lines = header.Split('\n');
    for (size_t i = 0; i < lines.Size(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.StartsWith("MovementMode:"))
            m_Name = line.Mid(13).Trim();
        else if (line.StartsWith("Name="))
            m_Name = line.Mid(5);
        else if (line.StartsWith("Var="))
        {
            TEArray<TEString> parts = line.Mid(4).Split('|');
            if (parts.Size() >= 3)
            {
                if (parts[1] == "number" || parts[1] == "float" || parts[1] == "int")
                    m_Variables[parts[0]] = TScriptValue::Number(parts[2].ToFloat());
                else if (parts[1] == "bool")
                    m_Variables[parts[0]] = TScriptValue::Bool(parts[2] == "true" || parts[2] == "1");
                else if (parts[1] == "vec2")
                {
                    TEArray<TEString> xy = parts[2].Split(',');
                    TEVector2 vec = {xy.Size() > 0 ? xy[0].ToFloat() : 0.0f, xy.Size() > 1 ? xy[1].ToFloat() : 0.0f};
                    m_Variables[parts[0]] = TScriptValue::Vec2(vec);
                }
                else
                    m_Variables[parts[0]] = TScriptValue::String(parts[2]);
            }
        }
    }
    return true;
}

void MovementMode::CreateDefaultOnDisk(const TEString &path)
{
    MovementMode mode(path.GetStem());
    mode.SetFloat("MaxSpeed", 8.0f);
    mode.SetFloat("Acceleration", 30.0f);
    mode.SetFloat("Friction", 12.0f);
    mode.SaveToFile(path);
}

static AssetTypeDescriptor MakeMovementModeAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "MovementMode";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<MovementMode>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/MovementModeIcon.png";
    desc.DefaultHoverDescription = "Unified UE5 Mover-style Movement Mode asset (.teasset).";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto mode = CreateRef<MovementMode>();
        if (!mode->LoadFromFile(path))
            return false;
        w.SetPayloadRef<MovementMode>(h, mode);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto mode = w.GetPayloadRef<MovementMode>(h);
        return mode && mode->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcMode = w.GetPayloadRef<MovementMode>(src);
        if (!srcMode)
            return false;
        auto clone = CreateRef<MovementMode>(srcMode->GetName());
        clone->GetVariablesMutable() = srcMode->GetVariables();
        clone->SetSourceText(srcMode->GetSourceText());
        w.SetPayloadRef<MovementMode>(dst, clone);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto mode = CreateRef<MovementMode>(name.IsEmpty() ? "NewMovementMode" : name);
        w.SetPayloadRef<MovementMode>(h, mode);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        MovementMode::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(MovementMode, MakeMovementModeAssetDescriptor())

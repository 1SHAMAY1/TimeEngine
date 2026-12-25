#include "PreRequisites.h"
#include "MovementMode.hpp"
#include "AssetManager.hpp"

TEString MovementMode::GetDefaultIconPath() const
{
    return "Resources/Editor/Icons/Assets/Gameplay/MovementModeIcon.png";
}

TERef<Asset> MovementMode::Clone() const
{
    auto clone = CreateRef<MovementMode>(m_Name);
    clone->m_Variables = m_Variables;
    clone->m_SourceText = m_SourceText;
    return clone;
}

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

void MovementMode::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    SetFloat("MaxSpeed", 8.0f);
    SetFloat("Acceleration", 30.0f);
    SetFloat("Friction", 12.0f);
    SaveToFile(path);
}

TE_REGISTER_ASSET(MovementMode);

#pragma once
#include "PreRequisites.h"
#include "Asset.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"
#include "Utils/TEFileSystem.hpp"

class MovementComponentBase;

TE_CLASS()
class TE_API MovementMode : public Asset
{
public:
    GENERATED_BODY(MovementMode)

    MovementMode() = default;
    MovementMode(const TEString &name) : m_Name(name) {}
    virtual ~MovementMode() override = default;

    // Asset Interface
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    virtual const TEString &GetType() const override { return s_AssetType; }
    virtual const TEString &GetName() const override { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    virtual const TEString &GetHoverDescription() const override { return s_HoverDesc; }
    virtual TEString GetDefaultExtension() const override { return ".temovemode"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Gameplay/MovementModeIcon.png";
    }

    const TEString &GetSourceText() const { return m_SourceText; }
    void SetSourceText(const TEString &text) { m_SourceText = text; }

    // Per-mode dynamic variable registry (TScriptValue / Reflection-compatible)
    void SetVar(const TEString &name, const TScriptValue &val) { m_Variables[name] = val; }
    void RemoveVar(const TEString &name) { m_Variables.Remove(name); }
    const TScriptValue *GetVar(const TEString &name) const { return m_Variables.Find(name); }
    TScriptValue *GetVarMutable(const TEString &name) { return m_Variables.Find(name); }
    const TEMap<TEString, TScriptValue> &GetVariables() const { return m_Variables; }
    TEMap<TEString, TScriptValue> &GetVariablesMutable() { return m_Variables; }

    float GetFloat(const TEString &name, float defaultVal = 0.0f) const
    {
        if (const auto *v = m_Variables.Find(name); v && v->IsNumber())
            return static_cast<float>(v->AsNumber());
        return defaultVal;
    }

    void SetFloat(const TEString &name, float val) { m_Variables[name] = TScriptValue::Number(val); }

    int GetInt(const TEString &name, int defaultVal = 0) const
    {
        if (const auto *v = m_Variables.Find(name); v && v->IsNumber())
            return static_cast<int>(v->AsNumber());
        return defaultVal;
    }

    void SetInt(const TEString &name, int val) { m_Variables[name] = TScriptValue::Number(static_cast<double>(val)); }

    bool GetBool(const TEString &name, bool defaultVal = false) const
    {
        if (const auto *v = m_Variables.Find(name); v && v->IsBool())
            return v->AsBool();
        return defaultVal;
    }

    void SetBool(const TEString &name, bool val) { m_Variables[name] = TScriptValue::Bool(val); }

    TEString GetString(const TEString &name, const TEString &defaultVal = "") const
    {
        if (const auto *v = m_Variables.Find(name); v && v->IsString())
            return v->AsString();
        return defaultVal;
    }

    void SetString(const TEString &name, const TEString &val) { m_Variables[name] = TScriptValue::String(val); }

    TEVector2 GetVec2(const TEString &name, const TEVector2 &defaultVal = {0.0f, 0.0f}) const
    {
        if (const auto *v = m_Variables.Find(name); v && v->IsVec2())
            return v->AsVec2();
        return defaultVal;
    }

    void SetVec2(const TEString &name, const TEVector2 &val) { m_Variables[name] = TScriptValue::Vec2(val); }

    // Lifecycle, Simulation & Overridable Transition Hooks (C++ / TScript)
    virtual void OnEnterMode(MovementComponentBase &pmc) { (void)pmc; }
    virtual void OnExitMode(MovementComponentBase &pmc) { (void)pmc; }
    virtual void SimulationTick(float dt, MovementComponentBase &pmc)
    {
        (void)dt;
        (void)pmc;
    }

    virtual bool CanTransitionTo(const TEString &targetMode, const MovementComponentBase &pmc) const
    {
        (void)targetMode;
        (void)pmc;
        return true;
    }

    virtual TEString EvaluateTransitions(const MovementComponentBase &pmc) const
    {
        (void)pmc;
        return "";
    }

    virtual TERef<Asset> Clone() const override
    {
        auto clone = CreateRef<MovementMode>(m_Name);
        clone->m_Variables = m_Variables;
        clone->m_SourceText = m_SourceText;
        return clone;
    }

    virtual bool SaveToFile(const TEString &path) override
    {
        TEString out;
        out += "Name=" + m_Name + "\n";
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

    virtual bool LoadFromFile(const TEString &path) override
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
            if (line.StartsWith("Name="))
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
                        TEVector2 vec = {xy.Size() > 0 ? xy[0].ToFloat() : 0.0f,
                                         xy.Size() > 1 ? xy[1].ToFloat() : 0.0f};
                        m_Variables[parts[0]] = TScriptValue::Vec2(vec);
                    }
                    else
                        m_Variables[parts[0]] = TScriptValue::String(parts[2]);
                }
            }
        }
        return true;
    }

    virtual void OnContentBrowserCreate(const TEString &path) override
    {
        m_Name = path.GetStem();
        SetFloat("MaxSpeed", 8.0f);
        SetFloat("Acceleration", 30.0f);
        SetFloat("Friction", 12.0f);
        SaveToFile(path);
    }

protected:
    inline static const TEString s_AssetType = "MovementMode";
    inline static const TEString s_HoverDesc = "Unified UE5 Mover-style Movement Mode asset (.temovemode).";

    AssetHandle m_Handle = 0;
    TEString m_Name = "NewMovementMode";
    TEMap<TEString, TScriptValue> m_Variables;
    TEString m_SourceText = "class CustomMovementMode : TComponent\n\n"
                            "    on_ready() {\n"
                            "        TE_CORE_INFO(\"MovementMode ready.\");\n"
                            "    }\n\n"
                            "    bool can_transition_to(string targetMode) {\n"
                            "        return true;\n"
                            "    }\n\n"
                            "    on_update(float dt) {\n"
                            "    }\n";
};

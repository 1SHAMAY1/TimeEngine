#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"
#include "Utils/TEFileSystem.hpp"

class PlayerMovementComponent2D;

TE_CLASS()
class TE_API MovementMode
{
public:
    GENERATED_BODY(MovementMode)

    MovementMode() = default;
    explicit MovementMode(const TEString &name) : m_Name(name) {}
    virtual ~MovementMode() = default;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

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
    virtual void OnEnterMode(PlayerMovementComponent2D &pmc) { (void)pmc; }
    virtual void OnExitMode(PlayerMovementComponent2D &pmc) { (void)pmc; }
    virtual void SimulationTick(float dt, PlayerMovementComponent2D &pmc)
    {
        (void)dt;
        (void)pmc;
    }

    virtual bool CanTransitionTo(const TEString &targetMode, const PlayerMovementComponent2D &pmc) const
    {
        (void)targetMode;
        (void)pmc;
        return true;
    }

    virtual TEString EvaluateTransitions(const PlayerMovementComponent2D &pmc) const
    {
        (void)pmc;
        return "";
    }

    bool SaveToFile(const TEString &path);
    bool LoadFromFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

protected:
    TEString m_Name = "NewMovementMode";
    TEMap<TEString, TScriptValue> m_Variables;
    TEString m_SourceText = "on_ready() {\n"
                            "    TE_CORE_INFO(\"MovementMode ready.\");\n"
                            "}\n\n"
                            "bool can_transition_to(string targetMode) {\n"
                            "    return true;\n"
                            "}\n\n"
                            "on_update(float dt) {\n"
                            "}\n";
};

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
    virtual TEString GetDefaultIconPath() const override;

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

    virtual TERef<Asset> Clone() const override;

    virtual bool SaveToFile(const TEString &path) override;

    virtual bool LoadFromFile(const TEString &path) override;

    virtual void OnContentBrowserCreate(const TEString &path) override;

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

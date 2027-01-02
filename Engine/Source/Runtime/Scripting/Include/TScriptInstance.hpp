#pragma once

#include "PreRequisites.h"
#include "TScriptInterpreter.hpp"

using AssetHandle = uint64_t;

// Forward declaration
class Scene;
class TScriptAsset;

struct TE_API TScriptInstance
{
    AssetHandle ScriptHandle = 0;
    TScriptInterpreter Interpreter;
    bool Enabled = true;

    void Init(uint64_t entityID, TERef<Scene> scene);
    void LoadFromAsset(const TScriptAsset &asset);
    void BindObject(void *instance, const TEString &className) { Interpreter.BindObject(instance, className); }
    void DispatchReady();
    void DispatchUpdate(float dt);
    void DispatchCollision(uint64_t otherEntityID);
    void DispatchInput(const TEArray<InputActionBinding> &bindings);
    void DispatchAction(const TEString &actionName, float axisValue = 1.0f);
    void DispatchTimer(const TEString &name);
    void DispatchDestroy();

    // Bidirectional C++ <-> TScript Interop
    const TEString &GetClassName() const { return Interpreter.GetClassName(); }
    TETypeId GetClassTypeId() const { return Interpreter.GetClassTypeId(); }
    bool IsA(TETypeId typeId) const { return Interpreter.IsA(typeId); }
    bool IsA(const TEString &typeName) const { return Interpreter.IsA(typeName); }

    TScriptValue CallFunction(const TEString &name, TESpan<const TScriptValue> args = {})
    {
        return Interpreter.CallFunction(name, args);
    }

    TScriptValue GetPropertyValue(const TEString &name) const { return Interpreter.GetPropertyValue(name); }

    void SetPropertyValue(const TEString &name, const TScriptValue &val) { Interpreter.SetPropertyValue(name, val); }
};

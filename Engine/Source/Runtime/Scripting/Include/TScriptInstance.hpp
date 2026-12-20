#pragma once

#include "PreRequisites.h"
#include "TScriptInterpreter.hpp"

using AssetHandle = uint64_t;

// Forward declaration
class Scene;

struct TE_API TScriptInstance
{
    AssetHandle ScriptHandle = 0;
    TScriptInterpreter Interpreter;
    bool Enabled = true;

    void Init(uint64_t entityID, TERef<Scene> scene);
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

    template <typename T>
    T GetProperty(const TEString &name, const T &defaultVal = T{}) const
    {
        return Interpreter.GetProperty<T>(name, defaultVal);
    }

    template <typename T>
    void SetProperty(const TEString &name, const T &val)
    {
        Interpreter.SetProperty<T>(name, val);
    }
};

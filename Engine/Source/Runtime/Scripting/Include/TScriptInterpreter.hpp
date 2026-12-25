#pragma once

#include "TScriptAST.hpp"
#include "TScriptValue.hpp"
#include "Reflection/TETypeIds.hpp"

// Forward declarations for engine types
class Scene;
struct TE_API InputActionBinding
{
    TEString actionName;
    bool isTriggered = false;
    float axisValue = 0.0f;
};

class TE_API TScriptInterpreter
{
public:
    TScriptInterpreter() = default;

    void LoadProgram(const TScriptProgram &program);
    bool HasError() const { return !m_RuntimeError.empty(); }
    const TEString &GetRuntimeError() const { return m_RuntimeError; }
    const TEArray<TEString> &GetRuntimeWarnings() const { return m_RuntimeWarnings; }
    void ClearRuntimeWarnings() { m_RuntimeWarnings.Clear(); }
    void SetForceSequentialParallel(bool sequential) { m_ForceSequentialParallel = sequential; }

    // Bind entity context & reflection bridge
    void BindEntity(uint64_t entityID, TERef<Scene> scene);
    void BindObject(void *instance, const TEString &className);
    void *GetBoundObject() const { return m_BoundObject; }
    const TEString &GetBoundObjectClassName() const { return m_BoundObjectClassName; }

    // Event dispatchers
    void DispatchReady();
    void DispatchUpdate(float dt);
    void DispatchCollision(uint64_t otherEntityID);
    void DispatchInput(const TEArray<InputActionBinding> &bindings);
    void DispatchAction(const TEString &actionName, float axisValue = 1.0f);
    void DispatchTimer(const TEString &name);
    void DispatchDestroy();

    // Variable snapshotting for time reversal / rewind state
    TEMap<TEString, TScriptValue> SnapshotVariables() const;
    void RestoreVariables(const TEMap<TEString, TScriptValue> &snapshot);

    // Getters for editor inspection & bidirectional C++ <-> TScript interop
    const TEMap<TEString, TScriptValue> &GetGlobals() const { return m_Globals; }
    void SetGlobal(const TEString &name, const TScriptValue &val) { m_Globals[name] = val; }

    const TEString &GetClassName() const { return m_ClassName; }
    TETypeId GetClassTypeId() const { return m_ClassTypeId; }
    bool IsA(TETypeId typeId) const;
    bool IsA(const TEString &typeName) const;

    TScriptValue CallFunction(const TEString &name, TESpan<const TScriptValue> args = {});
    bool HasFunction(const TEString &name) const { return m_EventMap.Find(name) != nullptr; }

    // Unified reflected delegate bindings (zero per-component glue)
    uint64_t BindDelegate(void *target, const TEString &delegateName, const TEString &handlerName);
    void UnbindDelegate(uint64_t handle);

    TScriptValue GetPropertyValue(const TEString &name) const
    {
        const TScriptValue *found = m_Globals.Find(name);
        return found ? *found : TScriptValue::Nil();
    }

    void SetPropertyValue(const TEString &name, const TScriptValue &val) { m_Globals[name] = val; }

private:
    TScriptValue EvalExpr(const ExprNode &node);
    void ExecStmt(const StmtNode &node);
    void ExecBlock(const BlockNode &block);

    TScriptValue GetProperty(const ExprNode &target, const TEString &field);
    void SetProperty(const ExprNode &target, const TEString &field, const TEString &op, const TScriptValue &val);
    bool ReadReflectedProperty(const TEString &field, TScriptValue &outVal) const;
    bool WriteReflectedProperty(const TEString &field, const TEString &op, const TScriptValue &val);
    bool CallReflectedMethod(const TEString &methodName, const TEArray<TScriptValue> &args, TScriptValue &outVal);

    TScriptProgram m_Program;
    TEMap<TEString, TScriptValue> m_Globals;
    TEMap<TEString, EventFuncNode *> m_EventMap;

    uint64_t m_BoundEntityID = 0;
    Scene *m_Scene = nullptr;
    void *m_BoundObject = nullptr;
    TEString m_BoundObjectClassName;
    TEString m_ClassName;
    TEArray<TEString> m_BaseClassNames;
    TETypeId m_ClassTypeId = TE_INVALID_TYPE_ID;
    bool m_HasReturned = false;
    bool m_HasBroken = false;
    bool m_InParallelBranch = false;
    bool m_ForceSequentialParallel = false;
    TScriptValue m_ReturnValue;
    TEString m_RuntimeError;
    TEArray<TEString> m_RuntimeWarnings;
};

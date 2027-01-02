#pragma once

#include "TScriptAST.hpp"
#include "TScriptValue.hpp"
#include "Reflection/TETypeIds.hpp"

// Forward declarations for engine types
class Scene;
class TEProperty;
struct TEFunctionDesc;
struct TE_API InputActionBinding
{
    TEString actionName;
    bool isTriggered = false;
    float axisValue = 0.0f;
};

class TE_API TScriptInterpreter
{
public:
    using ExecutionHookFn = TEFunction<void(const TEString &funcName, int32_t stmtIndex)>;
    using BreakpointHitFn = TEFunction<void(const TEString &scriptId, const TEString &funcName, int32_t line)>;

    static constexpr uint32_t kDefaultMaxInstructions = 1000000u;
    static constexpr uint32_t kDefaultMaxCallDepth = 64u;
    static constexpr uint32_t kDefaultMaxAstDepth = 48u;

    TScriptInterpreter() = default;

    void LoadProgram(TERef<const TScriptProgram> program);
    bool HasError() const { return !m_RuntimeError.empty(); }
    const TEString &GetRuntimeError() const { return m_RuntimeError; }
    const TEArray<TEString> &GetRuntimeWarnings() const { return m_RuntimeWarnings; }
    void ClearRuntimeWarnings() { m_RuntimeWarnings.Clear(); }
    void SetForceSequentialParallel(bool sequential) { m_ForceSequentialParallel = sequential; }
    static void ShutdownParallelPool();

    // Execution safety guards & lightweight debugger hook
    void SetMaxInstructions(uint32_t maxInstr) { m_MaxInstructions = maxInstr; }
    uint32_t GetMaxInstructions() const { return m_MaxInstructions; }
    void SetMaxCallDepth(uint32_t maxDepth) { m_MaxCallDepth = maxDepth; }
    uint32_t GetMaxCallDepth() const { return m_MaxCallDepth; }
    void SetExecutionHook(ExecutionHookFn hook) { m_ExecutionHook = TEMove(hook); }
    void SetDebugScriptId(const TEString &scriptId);
    const TEString &GetDebugScriptId() const { return m_DebugScriptId; }
    void SetBreakpoint(int32_t line, bool enabled);
    bool HasBreakpoint(int32_t line) const;
    void ClearBreakpoints();
    void SetBreakpointHitCallback(BreakpointHitFn fn) { m_BreakpointHitFn = TEMove(fn); }
    uint32_t GetLastInstructionCount() const { return m_InstructionCount; }

    // Global source-line breakpoint registry shared between UICodeEdit and runtime interpreters
    static void SetGlobalBreakpoint(const TEString &scriptId, int32_t line, bool enabled);
    static bool HasGlobalBreakpoint(const TEString &scriptId, int32_t line);
    static void ClearGlobalBreakpoints(const TEString &scriptId);
    static void ClearAllGlobalBreakpoints();
    static void SetGlobalBreakpointHitCallback(BreakpointHitFn fn);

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

    // Flat-slot variable snapshotting for time reversal / rewind state
    TEArray<TScriptValue> SnapshotSlots() const { return m_GlobalSlots; }
    void RestoreSlots(const TEArray<TScriptValue> &slots);

    // Getters/setters for editor inspection & bidirectional C++ <-> TScript interop
    void SetGlobal(const TEString &name, const TScriptValue &val);
    bool TryGetPropertyValue(const TEString &name, TScriptValue &outVal) const;

    const TEString &GetClassName() const { return m_ClassName; }
    TETypeId GetClassTypeId() const { return m_ClassTypeId; }
    bool IsA(TETypeId typeId) const;
    bool IsA(const TEString &typeName) const;

    TScriptValue CallFunction(const TEString &name, TESpan<const TScriptValue> args = {});
    bool HasFunction(const TEString &name) const { return m_EventMap.Find(name) != nullptr; }

    // Unified reflected delegate bindings (zero per-component glue)
    uint64_t BindDelegate(void *target, const TEString &delegateName, const TEString &handlerName);
    void UnbindDelegate(uint64_t handle);

    TScriptValue GetPropertyValue(const TEString &name) const;
    void SetPropertyValue(const TEString &name, const TScriptValue &val) { SetGlobal(name, val); }

private:
    void InitializeLoadedProgram();
    void RebuildBoundObjectCaches() const;
    const TEProperty *LookupCachedProperty(const TEString &name) const;
    const TEFunctionDesc *LookupCachedMethod(const TEString &name) const;

    int32_t FindGlobalSlot(const TEString &name) const;
    uint32_t GetOrAddGlobalSlot(const TEString &name);
    TScriptValue *FindGlobalValuePtr(const TEString &name);
    const TScriptValue *FindGlobalValuePtr(const TEString &name) const;

    TScriptValue EvalExpr(const ExprNode &node);
    void ExecStmt(const StmtNode &node);
    void ExecBlock(const BlockNode &block);
    void RunEventBlock(const EventFuncNode *evt);
    bool ConsumeInstruction();

    TScriptValue GetProperty(const ExprNode &target, const TEString &field);
    void SetProperty(const ExprNode &target, const TEString &field, const TEString &op, const TScriptValue &val);
    bool ReadReflectedProperty(const TEString &field, TScriptValue &outVal) const;
    bool WriteReflectedProperty(const TEString &field, const TEString &op, const TScriptValue &val);
    bool CallReflectedMethod(const TEString &methodName, TESpan<const TScriptValue> args, TScriptValue &outVal);

    TERef<const TScriptProgram> m_Program;
    TEArray<TScriptValue> m_GlobalSlots;
    TEArray<TEString> m_GlobalSlotNames;
    TEMap<uint64_t, uint32_t> m_GlobalNameHashToSlot;

    TEMap<TEString, const EventFuncNode *> m_EventMap;
    const EventFuncNode *m_EvtReady = nullptr;
    const EventFuncNode *m_EvtUpdate = nullptr;
    const EventFuncNode *m_EvtCollision = nullptr;
    const EventFuncNode *m_EvtInput = nullptr;
    const EventFuncNode *m_EvtAction = nullptr;
    const EventFuncNode *m_EvtTimer = nullptr;
    const EventFuncNode *m_EvtDestroy = nullptr;
    int32_t m_SlotUpdateDt = -1;
    int32_t m_SlotCollisionOther = -1;
    int32_t m_SlotActionName = -1;
    int32_t m_SlotActionAxis = -1;
    int32_t m_SlotTimerName = -1;

    uint64_t m_BoundEntityID = 0;
    Scene *m_Scene = nullptr;
    void *m_BoundObject = nullptr;
    TEString m_BoundObjectClassName;
    mutable uint64_t m_CachedRegistryGen = 0;
    mutable TEMap<uint64_t, const TEProperty *> m_BoundPropCache;
    mutable TEMap<uint64_t, const TEFunctionDesc *> m_BoundMethodCache;
    mutable bool m_BoundCachesValid = false;

    TEString m_ClassName;
    TEArray<TEString> m_BaseClassNames;
    TETypeId m_ClassTypeId = TE_INVALID_TYPE_ID;
    bool m_HasReturned = false;
    bool m_HasBroken = false;
    bool m_InParallelBranch = false;
    bool m_ForceSequentialParallel = false;

    uint32_t m_MaxInstructions = kDefaultMaxInstructions;
    uint32_t m_MaxCallDepth = kDefaultMaxCallDepth;
    uint32_t m_InstructionCount = 0;
    uint32_t m_CallDepth = 0;
    uint32_t m_AstDepth = 0;
    TEString m_ActiveFuncName;
    TEString m_DebugScriptId;
    TESet<int32_t> m_LocalBreakpoints;
    ExecutionHookFn m_ExecutionHook;
    BreakpointHitFn m_BreakpointHitFn;

    TScriptValue m_ReturnValue;
    TEString m_RuntimeError;
    TEArray<TEString> m_RuntimeWarnings;
};

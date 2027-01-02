#include "PreRequisites.h"
#include "TScriptInterpreter.hpp"
#include "Log.h"
#include "GameplayUtils.hpp"
#include "SaveGame.hpp"
#include "SaveGameManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "MathUtils.hpp"
#include "Scene.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "TagComponent.hpp"
#include "ComponentRegistry.hpp"
#include "SceneSerializer.hpp"
#include "Plugin/GameplayMessageBus.hpp"
#include "EngineTypes/TEThreading.hpp"
#include "Threading/Threading.hpp"

namespace
{
struct TScriptGlobalBreakpointStore
{
    TEMutex Mutex;
    TEMap<TEString, TESet<int32_t>> ScriptLines;
    TScriptInterpreter::BreakpointHitFn GlobalHitFn;
    TEAtomic<uint32_t> TotalCount{0u};
};

static TScriptGlobalBreakpointStore &GetGlobalBreakpointStore()
{
    static TScriptGlobalBreakpointStore s_Store;
    return s_Store;
}

static TEString NormalizeDebugScriptId(const TEString &scriptId)
{
    if (scriptId.IsEmpty())
        return "";
    return scriptId.Replace("\\", "/").Trim();
}
static TScriptValue ApplyCompoundNumberOp(const TScriptValue &cur, const TEString &op, const TScriptValue &val)
{
    if (op == "+=")
        return TScriptValue::Number(cur.AsNumber() + val.AsNumber());
    if (op == "-=")
        return TScriptValue::Number(cur.AsNumber() - val.AsNumber());
    if (op == "*=")
        return TScriptValue::Number(cur.AsNumber() * val.AsNumber());
    if (op == "/=")
        return TScriptValue::Number(val.AsNumber() != 0.0 ? cur.AsNumber() / val.AsNumber() : cur.AsNumber());
    return val;
}

static bool ScriptValuesEqual(const TScriptValue &a, const TScriptValue &b)
{
    if (a.type != b.type)
        return false;
    switch (a.type)
    {
    case EScriptValueType::Nil:
        return true;
    case EScriptValueType::Bool:
        return a.boolVal == b.boolVal;
    case EScriptValueType::Number:
        return Abs(a.numberVal - b.numberVal) < 1e-6;
    case EScriptValueType::String:
        return a.AsStringRef() == b.AsStringRef();
    case EScriptValueType::Entity:
        return a.entityVal == b.entityVal;
    default:
        return a.ToString() == b.ToString();
    }
}

static void CollectAssignedVars(const StmtNode &node, TESet<TEString> &outVars)
{
    if (!node)
        return;
    switch (node->type)
    {
    case ASTNodeType::Assign:
        outVars.Add(StaticCastRef<AssignNode>(node)->name);
        break;
    case ASTNodeType::VarDecl:
        outVars.Add(StaticCastRef<VarDeclNode>(node)->name);
        break;
    case ASTNodeType::Block:
    {
        auto b = StaticCastRef<BlockNode>(node);
        for (const auto &s : b->statements)
            CollectAssignedVars(s, outVars);
        break;
    }
    case ASTNodeType::If:
    {
        auto n = StaticCastRef<IfNode>(node);
        if (n->thenBlock)
            CollectAssignedVars(n->thenBlock, outVars);
        if (n->elseBlock)
            CollectAssignedVars(n->elseBlock, outVars);
        break;
    }
    case ASTNodeType::Switch:
    {
        auto n = StaticCastRef<SwitchNode>(node);
        for (const auto &c : n->cases)
            if (c.body)
                CollectAssignedVars(c.body, outVars);
        break;
    }
    case ASTNodeType::While:
    {
        auto n = StaticCastRef<WhileNode>(node);
        if (n->body)
            CollectAssignedVars(n->body, outVars);
        break;
    }
    case ASTNodeType::ForCStyle:
    {
        auto n = StaticCastRef<ForCStyleNode>(node);
        if (n->init)
            CollectAssignedVars(n->init, outVars);
        if (n->step)
            CollectAssignedVars(n->step, outVars);
        if (n->body)
            CollectAssignedVars(n->body, outVars);
        break;
    }
    case ASTNodeType::ForRange:
    {
        auto n = StaticCastRef<ForRangeNode>(node);
        outVars.Add(n->varName);
        if (n->body)
            CollectAssignedVars(n->body, outVars);
        break;
    }
    case ASTNodeType::Parallel:
    {
        auto n = StaticCastRef<ParallelNode>(node);
        for (const auto &br : n->branches)
            CollectAssignedVars(br, outVars);
        break;
    }
    default:
        break;
    }
}

static TEMutex s_TScriptParallelPoolMutex;
static TEScope<ThreadPool> s_TScriptParallelPool;

static ThreadPool &GetTScriptParallelPool()
{
    TELockGuard<TEMutex> lock(s_TScriptParallelPoolMutex);
    if (!s_TScriptParallelPool)
        s_TScriptParallelPool = CreateScope<ThreadPool>(4);
    return *s_TScriptParallelPool;
}
} // namespace

void TScriptInterpreter::ShutdownParallelPool()
{
    TELockGuard<TEMutex> lock(s_TScriptParallelPoolMutex);
    s_TScriptParallelPool.reset();
}

int32_t TScriptInterpreter::FindGlobalSlot(const TEString &name) const
{
    const uint64_t hash = name.GetHash();
    if (const uint32_t *idx = m_GlobalNameHashToSlot.Find(hash))
    {
        if (*idx < m_GlobalSlotNames.Num() && m_GlobalSlotNames[*idx] == name)
            return static_cast<int32_t>(*idx);
    }
    for (size_t i = 0; i < m_GlobalSlotNames.Num(); ++i)
    {
        if (m_GlobalSlotNames[i] == name)
            return static_cast<int32_t>(i);
    }
    return -1;
}

uint32_t TScriptInterpreter::GetOrAddGlobalSlot(const TEString &name)
{
    const int32_t existing = FindGlobalSlot(name);
    if (existing >= 0)
        return static_cast<uint32_t>(existing);

    const uint32_t newSlot = static_cast<uint32_t>(m_GlobalSlots.Num());
    m_GlobalSlots.Add(TScriptValue::Nil());
    m_GlobalSlotNames.Add(name);
    const uint64_t hash = name.GetHash();
    if (m_GlobalNameHashToSlot.Find(hash) == nullptr)
        m_GlobalNameHashToSlot[hash] = newSlot;
    return newSlot;
}

TScriptValue *TScriptInterpreter::FindGlobalValuePtr(const TEString &name)
{
    const int32_t slot = FindGlobalSlot(name);
    return (slot >= 0) ? &m_GlobalSlots[static_cast<size_t>(slot)] : nullptr;
}

const TScriptValue *TScriptInterpreter::FindGlobalValuePtr(const TEString &name) const
{
    const int32_t slot = FindGlobalSlot(name);
    return (slot >= 0) ? &m_GlobalSlots[static_cast<size_t>(slot)] : nullptr;
}

void TScriptInterpreter::SetGlobal(const TEString &name, const TScriptValue &val)
{
    const uint32_t slot = GetOrAddGlobalSlot(name);
    m_GlobalSlots[slot] = val;
}

bool TScriptInterpreter::TryGetPropertyValue(const TEString &name, TScriptValue &outVal) const
{
    const TScriptValue *found = FindGlobalValuePtr(name);
    if (!found)
        return false;
    outVal = *found;
    return true;
}

TScriptValue TScriptInterpreter::GetPropertyValue(const TEString &name) const
{
    const TScriptValue *found = FindGlobalValuePtr(name);
    return found ? *found : TScriptValue::Nil();
}

void TScriptInterpreter::RestoreSlots(const TEArray<TScriptValue> &slots)
{
    if (slots.Num() == m_GlobalSlots.Num())
    {
        for (size_t i = 0; i < slots.Num(); ++i)
            m_GlobalSlots[i] = slots[i];
    }
    else
    {
        m_GlobalSlots = slots;
        if (m_GlobalSlotNames.Num() < m_GlobalSlots.Num())
            m_GlobalSlots.Resize(m_GlobalSlotNames.Num());
    }
}

void TScriptInterpreter::RebuildBoundObjectCaches() const
{
    m_BoundPropCache.Clear();
    m_BoundMethodCache.Clear();
    auto &reg = TEReflectionRegistry::Get();
    m_CachedRegistryGen = reg.GetGeneration();
    m_BoundCachesValid = true;

    if (m_BoundObjectClassName.IsEmpty())
        return;

    TEString cur = m_BoundObjectClassName;
    int depth = 0;
    while (!cur.IsEmpty() && depth < 16)
    {
        const TEClass *cls = reg.FindClass(cur);
        if (!cls)
            break;
        const auto &props = cls->GetProperties();
        for (size_t i = 0; i < props.Num(); ++i)
        {
            const uint64_t h = props[i].GetNameHash();
            if (m_BoundPropCache.Find(h) == nullptr)
                m_BoundPropCache[h] = &props[i];
        }
        const auto &methods = cls->GetMethods();
        for (size_t i = 0; i < methods.Num(); ++i)
        {
            const uint64_t h = methods[i].Name.GetHash();
            if (m_BoundMethodCache.Find(h) == nullptr)
                m_BoundMethodCache[h] = &methods[i];
        }
        cur = cls->GetParentName();
        ++depth;
    }
}

const TEProperty *TScriptInterpreter::LookupCachedProperty(const TEString &name) const
{
    if (!m_BoundObject || m_BoundObjectClassName.IsEmpty())
        return nullptr;
    if (!m_BoundCachesValid || m_CachedRegistryGen != TEReflectionRegistry::Get().GetGeneration())
        RebuildBoundObjectCaches();
    if (const TEProperty *const *found = m_BoundPropCache.Find(name.GetHash()))
        return *found;
    return nullptr;
}

const TEFunctionDesc *TScriptInterpreter::LookupCachedMethod(const TEString &name) const
{
    if (!m_BoundObject || m_BoundObjectClassName.IsEmpty())
        return nullptr;
    if (!m_BoundCachesValid || m_CachedRegistryGen != TEReflectionRegistry::Get().GetGeneration())
        RebuildBoundObjectCaches();
    if (const TEFunctionDesc *const *found = m_BoundMethodCache.Find(name.GetHash()))
        return *found;
    return nullptr;
}

void TScriptInterpreter::LoadProgram(TERef<const TScriptProgram> program)
{
    m_Program = TEMove(program);
    InitializeLoadedProgram();
}

void TScriptInterpreter::InitializeLoadedProgram()
{
    m_GlobalSlots.Clear();
    m_GlobalSlotNames.Clear();
    m_GlobalNameHashToSlot.Clear();
    m_EventMap.Clear();

    m_EvtReady = nullptr;
    m_EvtUpdate = nullptr;
    m_EvtCollision = nullptr;
    m_EvtInput = nullptr;
    m_EvtAction = nullptr;
    m_EvtTimer = nullptr;
    m_EvtDestroy = nullptr;
    m_SlotUpdateDt = -1;
    m_SlotCollisionOther = -1;
    m_SlotActionName = -1;
    m_SlotActionAxis = -1;
    m_SlotTimerName = -1;

    m_RuntimeError = "";
    m_RuntimeWarnings.Clear();
    m_ClassName = "";
    m_BaseClassNames.Clear();
    m_ClassTypeId = TE_INVALID_TYPE_ID;
    m_HasReturned = false;
    m_HasBroken = false;
    m_InstructionCount = 0;
    m_CallDepth = 0;
    m_AstDepth = 0;
    m_ActiveFuncName = "";
    m_ReturnValue = TScriptValue::Nil();

    if (!m_Program)
        return;

    if (m_Program->classes.Num() > 0 && m_Program->classes[0])
    {
        m_ClassName = m_Program->classes[0]->className;
        m_BaseClassNames = m_Program->classes[0]->baseClasses;
        m_ClassTypeId = TEReflectionRegistry::Get().InternTypeId(m_ClassName);
    }

    auto registerEvent = [&](const EventFuncNode *evt)
    {
        if (!evt)
            return;
        m_EventMap[evt->eventName] = evt;
        if (evt->eventName == "on_ready")
            m_EvtReady = evt;
        else if (evt->eventName == "on_update")
        {
            m_EvtUpdate = evt;
            if (!evt->params.IsEmpty())
                m_SlotUpdateDt = static_cast<int32_t>(GetOrAddGlobalSlot(evt->params[0].name));
        }
        else if (evt->eventName == "on_collision")
        {
            m_EvtCollision = evt;
            if (!evt->params.IsEmpty())
                m_SlotCollisionOther = static_cast<int32_t>(GetOrAddGlobalSlot(evt->params[0].name));
        }
        else if (evt->eventName == "on_input")
            m_EvtInput = evt;
        else if (evt->eventName == "on_action")
        {
            m_EvtAction = evt;
            if (!evt->params.IsEmpty())
                m_SlotActionName = static_cast<int32_t>(GetOrAddGlobalSlot(evt->params[0].name));
            if (evt->params.Num() >= 2)
                m_SlotActionAxis = static_cast<int32_t>(GetOrAddGlobalSlot(evt->params[1].name));
        }
        else if (evt->eventName == "on_timer")
        {
            m_EvtTimer = evt;
            if (!evt->params.IsEmpty())
                m_SlotTimerName = static_cast<int32_t>(GetOrAddGlobalSlot(evt->params[0].name));
        }
        else if (evt->eventName == "on_destroy")
            m_EvtDestroy = evt;
    };

    for (const auto &cls : m_Program->classes)
    {
        if (!cls)
            continue;
        for (const auto &member : cls->members)
        {
            if (!member)
                continue;
            if (member->type == ASTNodeType::PropertyDecl)
            {
                auto prop = StaticCastRef<PropertyDeclNode>(member);
                SetGlobal(prop->name, prop->defaultValue);
            }
            else if (member->type == ASTNodeType::VarDecl)
            {
                auto varDecl = StaticCastRef<VarDeclNode>(member);
                SetGlobal(varDecl->name, varDecl->init ? EvalExpr(varDecl->init) : TScriptValue::Nil());
            }
            else if (member->type == ASTNodeType::EventFunc)
            {
                registerEvent(StaticCastRef<EventFuncNode>(member).get());
            }
        }
    }

    for (const auto &stmt : m_Program->topLevel)
    {
        if (!stmt)
            continue;
        if (stmt->type == ASTNodeType::EventFunc)
            registerEvent(StaticCastRef<EventFuncNode>(stmt).get());
        else
            ExecStmt(stmt);
    }
}

bool TScriptInterpreter::IsA(TETypeId typeId) const
{
    return TEReflectionRegistry::Get().IsTypeAssignableTo(m_ClassTypeId, typeId);
}

bool TScriptInterpreter::IsA(const TEString &typeName) const
{
    return TEReflectionRegistry::Get().IsTypeAssignableTo(m_ClassName, typeName);
}

bool TScriptInterpreter::ConsumeInstruction()
{
    if (!m_RuntimeError.IsEmpty())
        return false;
    ++m_InstructionCount;
    if (m_InstructionCount > m_MaxInstructions)
    {
        m_RuntimeError = "[TScript] Instruction budget exceeded (possible infinite loop).";
        return false;
    }
    return true;
}

void TScriptInterpreter::RunEventBlock(const EventFuncNode *evt)
{
    if (!evt || !evt->body)
        return;
    const bool isTopLevel = (m_CallDepth == 0);
    if (isTopLevel)
        m_InstructionCount = 0;

    const bool trackFunc = static_cast<bool>(m_ExecutionHook) || !m_LocalBreakpoints.IsEmpty() ||
                           GetGlobalBreakpointStore().TotalCount.load() > 0u;
    TEString prevFunc;
    if (trackFunc)
    {
        prevFunc = m_ActiveFuncName;
        m_ActiveFuncName = evt->eventName;
    }
    ++m_CallDepth;
    m_HasReturned = false;
    m_HasBroken = false;
    ExecBlock(*evt->body);
    m_HasReturned = false;
    m_HasBroken = false;
    m_ReturnValue = TScriptValue::Nil();
    --m_CallDepth;
    if (trackFunc)
        m_ActiveFuncName = prevFunc;
}

TScriptValue TScriptInterpreter::CallFunction(const TEString &name, TESpan<const TScriptValue> args)
{
    auto it = m_EventMap.Find(name);
    if (!it || !*it || !(*it)->body)
        return TScriptValue::Nil();

    const EventFuncNode *evt = *it;
    if (evt->spec.Net.HasAuthorityGuard() &&
        !TEReflectionRegistry::Get().CheckNetAuthority(evt->spec.Net.GetAuthorityGuard(), m_BoundObject, name))
    {
        return TScriptValue::Nil();
    }

    if (m_CallDepth >= m_MaxCallDepth)
    {
        m_RuntimeError = "[TScript] Max call stack depth exceeded while calling '" + name + "'.";
        return TScriptValue::Nil();
    }

    const bool isTopLevel = (m_CallDepth == 0);
    if (isTopLevel)
        m_InstructionCount = 0;

    const size_t paramCount = evt->params.Num();
    const size_t bindCount = (paramCount < args.size()) ? paramCount : args.size();

    TEFixedArray<TEPair<uint32_t, TScriptValue>, 8> savedStack;
    TEArray<TEPair<uint32_t, TScriptValue>> savedHeap;
    const bool useStackSave = (bindCount <= 8);
    if (!useStackSave)
        savedHeap.Reserve(bindCount);

    for (size_t i = 0; i < bindCount; ++i)
    {
        const uint32_t slot = GetOrAddGlobalSlot(evt->params[i].name);
        if (useStackSave)
            savedStack[i] = {slot, m_GlobalSlots[slot]};
        else
            savedHeap.Add({slot, m_GlobalSlots[slot]});
        m_GlobalSlots[slot] = args[i];
    }

    const bool prevReturned = m_HasReturned;
    const bool prevBroken = m_HasBroken;
    const TScriptValue prevReturnVal = m_ReturnValue;
    const bool trackFunc = static_cast<bool>(m_ExecutionHook) || !m_LocalBreakpoints.IsEmpty() ||
                           GetGlobalBreakpointStore().TotalCount.load() > 0u;
    TEString prevFunc;
    if (trackFunc)
    {
        prevFunc = m_ActiveFuncName;
        m_ActiveFuncName = name;
    }

    ++m_CallDepth;
    m_HasReturned = false;
    m_HasBroken = false;
    m_ReturnValue = TScriptValue::Nil();
    ExecBlock(*evt->body);
    TScriptValue result = m_HasReturned ? m_ReturnValue : TScriptValue::Nil();
    --m_CallDepth;

    for (size_t i = 0; i < bindCount; ++i)
    {
        const auto &saved = useStackSave ? savedStack[i] : savedHeap[i];
        if (saved.Key < m_GlobalSlots.Num())
            m_GlobalSlots[saved.Key] = saved.Value;
    }

    m_HasReturned = prevReturned;
    m_HasBroken = prevBroken;
    m_ReturnValue = prevReturnVal;
    if (trackFunc)
        m_ActiveFuncName = prevFunc;
    return result;
}

uint64_t TScriptInterpreter::BindDelegate(void *target, const TEString &delegateName, const TEString &handlerName)
{
    if (!target || delegateName.IsEmpty() || handlerName.IsEmpty())
        return 0;
    return TEReflectedDelegateHub::Get().Bind(target, delegateName, [this, handlerName](TESpan<const TScriptValue> args)
                                              { this->CallFunction(handlerName, args); });
}

void TScriptInterpreter::UnbindDelegate(uint64_t handle) { TEReflectedDelegateHub::Get().Unbind(handle); }

void TScriptInterpreter::BindEntity(uint64_t entityID, TERef<Scene> scene)
{
    m_BoundEntityID = entityID;
    m_Scene = scene.get();
    SetGlobal("self_entity", TScriptValue::Number(static_cast<double>(entityID)));
    if (m_Scene)
        SetGlobal("scene", TScriptValue::ObjectRef(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(m_Scene))));
}

void TScriptInterpreter::BindObject(void *instance, const TEString &className)
{
    m_BoundObject = instance;
    m_BoundObjectClassName = className;
    m_BoundCachesValid = false;
    m_BoundPropCache.Clear();
    m_BoundMethodCache.Clear();
    if (m_BoundObject && !m_BoundObjectClassName.IsEmpty())
        RebuildBoundObjectCaches();
}

static const TEClass *ResolveObjectRefClass(const TScriptValue &obj, void *&outPtr, const TEString *&outTypeName)
{
    if (obj.type != EScriptValueType::ObjectRef || obj.handleVal.id == 0 || obj.handleVal.typeId == TE_INVALID_TYPE_ID)
        return nullptr;
    const TEString &typeName = TEReflectionRegistry::Get().GetTypeName(obj.handleVal.typeId);
    const TEClass *cls = TEReflectionRegistry::Get().FindClass(typeName);
    if (!cls)
        return nullptr;
    outPtr = reinterpret_cast<void *>(obj.handleVal.id);
    outTypeName = &typeName;
    return cls;
}

static bool TryReadObjectRefProperty(const TScriptValue &obj, const TEString &field, TScriptValue &outVal)
{
    void *objPtr = nullptr;
    const TEString *typeName = nullptr;
    const TEClass *cls = ResolveObjectRefClass(obj, objPtr, typeName);
    if (!cls)
        return false;
    const TEProperty *prop = cls->FindProperty(field);
    if (!prop)
        return false;
    return prop->ReadAt(prop->IsStatic() ? nullptr : objPtr, outVal);
}

static bool TryCallObjectRefMethod(const TScriptValue &obj, const TEString &methodName, TESpan<const TScriptValue> args,
                                   TScriptValue &outVal)
{
    void *objPtr = nullptr;
    const TEString *typeName = nullptr;
    const TEClass *cls = ResolveObjectRefClass(obj, objPtr, typeName);
    if (!cls)
        return false;
    const TEFunctionDesc *method = cls->FindMethod(methodName);
    if (!method || !method->IsValid())
        return false;
    outVal = method->IsStatic() ? method->Call(args) : method->CallOn(objPtr, args);
    return true;
}

bool TScriptInterpreter::ReadReflectedProperty(const TEString &field, TScriptValue &outVal) const
{
    const TEProperty *prop = LookupCachedProperty(field);
    if (!prop)
        return false;

    const void *target = prop->IsStatic() ? nullptr : m_BoundObject;
    return prop->ReadAt(target, outVal);
}

bool TScriptInterpreter::WriteReflectedProperty(const TEString &field, const TEString &op, const TScriptValue &val)
{
    const TEProperty *prop = LookupCachedProperty(field);
    if (!prop)
        return false;

    if (prop->IsReadOnly())
    {
        TE_CORE_WARN("[TScript] Access denied: property '{}.{}' is ReadOnly", m_BoundObjectClassName.c_str(),
                     field.c_str());
        return false;
    }

    void *target = prop->IsStatic() ? nullptr : m_BoundObject;
    TScriptValue finalVal = val;
    if (op != "=")
    {
        TScriptValue cur;
        if (!prop->ReadAt(target, cur))
            return false;
        finalVal = ApplyCompoundNumberOp(cur, op, val);
    }

    return prop->WriteAt(target, finalVal);
}

bool TScriptInterpreter::CallReflectedMethod(const TEString &methodName, TESpan<const TScriptValue> args,
                                             TScriptValue &outVal)
{
    const TEFunctionDesc *fn = LookupCachedMethod(methodName);
    if (!fn || !fn->IsValid())
        return false;

    outVal = fn->IsStatic() ? fn->Call(args) : fn->CallOn(m_BoundObject, args);
    return true;
}

void TScriptInterpreter::DispatchReady() { RunEventBlock(m_EvtReady); }

void TScriptInterpreter::DispatchUpdate(float dt)
{
    if (!m_EvtUpdate || !m_EvtUpdate->body)
        return;
    if (m_SlotUpdateDt >= 0)
        m_GlobalSlots[static_cast<size_t>(m_SlotUpdateDt)] = TScriptValue::Number(dt);
    RunEventBlock(m_EvtUpdate);
}

void TScriptInterpreter::DispatchCollision(uint64_t otherEntityID)
{
    if (!m_EvtCollision || !m_EvtCollision->body)
        return;
    if (m_SlotCollisionOther >= 0)
        m_GlobalSlots[static_cast<size_t>(m_SlotCollisionOther)] = TScriptValue::Entity(otherEntityID);
    RunEventBlock(m_EvtCollision);
}

void TScriptInterpreter::DispatchInput(const TEArray<InputActionBinding> & /*bindings*/) { RunEventBlock(m_EvtInput); }

void TScriptInterpreter::DispatchAction(const TEString &actionName, float axisValue)
{
    if (!m_EvtAction || !m_EvtAction->body)
        return;
    if (m_SlotActionName >= 0)
        m_GlobalSlots[static_cast<size_t>(m_SlotActionName)] = TScriptValue::String(actionName);
    if (m_SlotActionAxis >= 0)
        m_GlobalSlots[static_cast<size_t>(m_SlotActionAxis)] = TScriptValue::Number(axisValue);
    RunEventBlock(m_EvtAction);
}

void TScriptInterpreter::DispatchTimer(const TEString &name)
{
    if (!m_EvtTimer || !m_EvtTimer->body)
        return;
    if (m_SlotTimerName >= 0)
        m_GlobalSlots[static_cast<size_t>(m_SlotTimerName)] = TScriptValue::String(name);
    RunEventBlock(m_EvtTimer);
}

void TScriptInterpreter::DispatchDestroy() { RunEventBlock(m_EvtDestroy); }

TScriptValue TScriptInterpreter::GetProperty(const ExprNode &target, const TEString &field)
{
    if (target && target->type == ASTNodeType::Variable)
    {
        const TEString &varName = StaticCastRef<VariableNode>(target)->name;
        if (varName == "self")
        {
            if (const TScriptValue *localProp = FindGlobalValuePtr(field))
                return *localProp;
            TScriptValue reflectedVal;
            if (ReadReflectedProperty(field, reflectedVal))
                return reflectedVal;
            return TScriptValue::Nil();
        }
        if (varName == "transform" && m_BoundEntityID != 0 && m_Scene != nullptr)
        {
            auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(m_BoundEntityID);
            if (tc)
            {
                if (field == "position")
                    return TScriptValue::Vec2(TEVector2{tc->Transform.Position.x, tc->Transform.Position.y});
                if (field == "rotation")
                    return TScriptValue::Number(tc->Transform.Rotation.Pitch);
                if (field == "scale")
                    return TScriptValue::Vec2(TEVector2{tc->Transform.Scale.Scale.x, tc->Transform.Scale.Scale.y});
            }
        }
        if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(varName))
        {
            if (const TEProperty *prop = cls->FindProperty(field); prop && prop->IsStatic())
            {
                TScriptValue outVal;
                return prop->ReadAt(nullptr, outVal) ? outVal : TScriptValue::Nil();
            }
        }
    }

    if (target && target->type == ASTNodeType::PropertyAccess)
    {
        auto parentProp = StaticCastRef<PropertyAccessNode>(target);
        if (parentProp->object && parentProp->object->type == ASTNodeType::Variable)
        {
            const TEString &objName = StaticCastRef<VariableNode>(parentProp->object)->name;
            if (objName == "transform" && m_BoundEntityID != 0 && m_Scene != nullptr)
            {
                auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(m_BoundEntityID);
                if (tc)
                {
                    if (parentProp->field == "position")
                    {
                        if (field == "x")
                            return TScriptValue::Number(tc->Transform.Position.x);
                        if (field == "y")
                            return TScriptValue::Number(tc->Transform.Position.y);
                        if (field == "z")
                            return TScriptValue::Number(tc->Transform.Position.z);
                    }
                    else if (parentProp->field == "scale")
                    {
                        if (field == "x")
                            return TScriptValue::Number(tc->Transform.Scale.Scale.x);
                        if (field == "y")
                            return TScriptValue::Number(tc->Transform.Scale.Scale.y);
                        if (field == "z")
                            return TScriptValue::Number(tc->Transform.Scale.Scale.z);
                    }
                }
            }
        }
    }

    TScriptValue base = EvalExpr(target);
    if (base.IsVec2())
    {
        TEVector2 v = base.AsVec2();
        if (field == "x")
            return TScriptValue::Number(v.x);
        if (field == "y")
            return TScriptValue::Number(v.y);
    }
    if (base.IsEntity() && m_Scene != nullptr)
    {
        uint64_t entId = base.AsEntity().entityID;
        if (field == "id")
            return TScriptValue::Number(static_cast<double>(entId));
        if (field == "is_valid")
            return TScriptValue::Bool(m_Scene->GetEntityManager().IsValid(entId));
        if (field == "tag")
        {
            auto *tagComp = m_Scene->GetEntityManager().GetComponent<TagComponent>(entId);
            return tagComp ? TScriptValue::String(tagComp->Tag) : TScriptValue::String("");
        }
        if (field == "transform" || field == "position")
        {
            auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(entId);
            if (tc)
                return TScriptValue::Vec2(TEVector2{tc->Transform.Position.x, tc->Transform.Position.y});
        }
    }
    TScriptValue objPropVal;
    if (TryReadObjectRefProperty(base, field, objPropVal))
        return objPropVal;
    return TScriptValue::Nil();
}

void TScriptInterpreter::SetProperty(const ExprNode &target, const TEString &field, const TEString &op,
                                     const TScriptValue &val)
{
    if (target && target->type == ASTNodeType::PropertyAccess)
    {
        auto propAccess = StaticCastRef<PropertyAccessNode>(target);
        if (propAccess->object && propAccess->object->type == ASTNodeType::Variable)
        {
            const TEString &objName = StaticCastRef<VariableNode>(propAccess->object)->name;
            if (objName == "transform" && m_BoundEntityID != 0 && m_Scene != nullptr)
            {
                auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(m_BoundEntityID);
                if (tc && propAccess->field == "position")
                {
                    float rhs = static_cast<float>(val.AsNumber());
                    if (field == "x")
                    {
                        if (op == "=")
                            tc->Transform.Position.x = rhs;
                        else if (op == "+=")
                            tc->Transform.Position.x += rhs;
                        else if (op == "-=")
                            tc->Transform.Position.x -= rhs;
                        else if (op == "*=")
                            tc->Transform.Position.x *= rhs;
                        else if (op == "/=")
                            tc->Transform.Position.x /= (rhs != 0.0f ? rhs : 1.0f);
                    }
                    else if (field == "y")
                    {
                        if (op == "=")
                            tc->Transform.Position.y = rhs;
                        else if (op == "+=")
                            tc->Transform.Position.y += rhs;
                        else if (op == "-=")
                            tc->Transform.Position.y -= rhs;
                        else if (op == "*=")
                            tc->Transform.Position.y *= rhs;
                        else if (op == "/=")
                            tc->Transform.Position.y /= (rhs != 0.0f ? rhs : 1.0f);
                    }
                    else if (field == "z")
                    {
                        if (op == "=")
                            tc->Transform.Position.z = rhs;
                        else if (op == "+=")
                            tc->Transform.Position.z += rhs;
                        else if (op == "-=")
                            tc->Transform.Position.z -= rhs;
                    }
                    return;
                }
                if (tc && propAccess->field == "scale")
                {
                    float rhs = static_cast<float>(val.AsNumber());
                    if (field == "x")
                    {
                        if (op == "=")
                            tc->Transform.Scale.Scale.x = rhs;
                        else if (op == "+=")
                            tc->Transform.Scale.Scale.x += rhs;
                    }
                    else if (field == "y")
                    {
                        if (op == "=")
                            tc->Transform.Scale.Scale.y = rhs;
                        else if (op == "+=")
                            tc->Transform.Scale.Scale.y += rhs;
                    }
                    return;
                }
            }
        }
    }

    if (target && target->type == ASTNodeType::Variable)
    {
        const TEString &varName = StaticCastRef<VariableNode>(target)->name;
        if (varName == "self")
        {
            if (TScriptValue *localProp = FindGlobalValuePtr(field))
            {
                *localProp = (op == "=") ? val : ApplyCompoundNumberOp(*localProp, op, val);
                return;
            }
            if (WriteReflectedProperty(field, op, val))
                return;
            SetGlobal(field, val);
            return;
        }
        if (varName == "transform" && m_BoundEntityID != 0 && m_Scene != nullptr)
        {
            auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(m_BoundEntityID);
            if (tc)
            {
                if (field == "position" && val.IsVec2())
                {
                    TEVector2 pos = val.AsVec2();
                    tc->Transform.Position.x = pos.x;
                    tc->Transform.Position.y = pos.y;
                    return;
                }
                if (field == "scale" && val.IsVec2())
                {
                    TEVector2 sc = val.AsVec2();
                    tc->Transform.Scale.Scale.x = sc.x;
                    tc->Transform.Scale.Scale.y = sc.y;
                    return;
                }
            }
        }

        if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(varName))
        {
            if (const TEProperty *prop = cls->FindProperty(field); prop && prop->IsStatic())
            {
                if (prop->IsReadOnly())
                {
                    TE_CORE_WARN("[TScript] Access denied: static property '{}.{}' is ReadOnly", varName.c_str(),
                                 field.c_str());
                    return;
                }
                TScriptValue finalVal = val;
                if (op != "=")
                {
                    TScriptValue cur;
                    if (!prop->ReadAt(nullptr, cur))
                        return;
                    finalVal = ApplyCompoundNumberOp(cur, op, val);
                }
                prop->WriteAt(nullptr, finalVal);
                return;
            }
        }

        const uint32_t slot = GetOrAddGlobalSlot(varName);
        TScriptValue &base = m_GlobalSlots[slot];
        {
            void *objPtr = nullptr;
            const TEString *typeName = nullptr;
            if (const TEClass *cls = ResolveObjectRefClass(base, objPtr, typeName))
            {
                if (const TEProperty *prop = cls->FindProperty(field))
                {
                    if (prop->IsReadOnly())
                    {
                        TE_CORE_WARN("[TScript] Access denied: property '{}.{}' is ReadOnly", typeName->c_str(),
                                     field.c_str());
                        return;
                    }
                    void *targetPtr = prop->IsStatic() ? nullptr : objPtr;
                    TScriptValue finalVal = val;
                    if (op != "=")
                    {
                        TScriptValue cur;
                        if (!prop->ReadAt(targetPtr, cur))
                            return;
                        finalVal = ApplyCompoundNumberOp(cur, op, val);
                    }
                    prop->WriteAt(targetPtr, finalVal);
                    return;
                }
            }
        }
        if (base.IsVec2())
        {
            TEVector2 v = base.AsVec2();
            float rhs = static_cast<float>(val.AsNumber());
            if (field == "x")
            {
                if (op == "=")
                    v.x = rhs;
                else if (op == "+=")
                    v.x += rhs;
                else if (op == "-=")
                    v.x -= rhs;
                else if (op == "*=")
                    v.x *= rhs;
                else if (op == "/=")
                    v.x /= (rhs != 0.0f ? rhs : 1.0f);
            }
            else if (field == "y")
            {
                if (op == "=")
                    v.y = rhs;
                else if (op == "+=")
                    v.y += rhs;
                else if (op == "-=")
                    v.y -= rhs;
                else if (op == "*=")
                    v.y *= rhs;
                else if (op == "/=")
                    v.y /= (rhs != 0.0f ? rhs : 1.0f);
            }
            base = TScriptValue::Vec2(v);
        }
    }
}

TScriptValue TScriptInterpreter::EvalExpr(const ExprNode &node)
{
    if (!node || !m_RuntimeError.IsEmpty())
        return TScriptValue::Nil();

    if (m_AstDepth >= kDefaultMaxAstDepth)
    {
        m_RuntimeError = "[TScript] Expression nesting depth exceeded.";
        return TScriptValue::Nil();
    }

    struct DepthGuard
    {
        uint32_t &D;
        explicit DepthGuard(uint32_t &d) : D(d) { ++D; }
        ~DepthGuard() { --D; }
    } guard(m_AstDepth);

    switch (node->type)
    {
    case ASTNodeType::Literal:
        return StaticCastRef<LiteralNode>(node)->value;
    case ASTNodeType::Variable:
    {
        auto varNode = StaticCastRef<VariableNode>(node);
        const TScriptValue *found = FindGlobalValuePtr(varNode->name);
        return found ? *found : TScriptValue::Nil();
    }
    case ASTNodeType::Assign:
    {
        auto assign = StaticCastRef<AssignNode>(node);
        TScriptValue rhs = EvalExpr(assign->value);
        const uint32_t slot = GetOrAddGlobalSlot(assign->name);
        if (assign->op == "=")
            m_GlobalSlots[slot] = rhs;
        else
            m_GlobalSlots[slot] = ApplyCompoundNumberOp(m_GlobalSlots[slot], assign->op, rhs);
        return m_GlobalSlots[slot];
    }
    case ASTNodeType::PropertyAccess:
    {
        auto prop = StaticCastRef<PropertyAccessNode>(node);
        return GetProperty(prop->object, prop->field);
    }
    case ASTNodeType::PropertySet:
    {
        auto propSet = StaticCastRef<PropertySetNode>(node);
        TScriptValue rhs = EvalExpr(propSet->value);
        SetProperty(propSet->object, propSet->field, propSet->op, rhs);
        return rhs;
    }
    case ASTNodeType::BinaryOp:
    {
        auto bin = StaticCastRef<BinaryOpNode>(node);
        TScriptValue lhs = EvalExpr(bin->left);
        if (bin->op == "&&" || bin->op == "and")
            return TScriptValue::Bool(lhs.IsTruthy() && EvalExpr(bin->right).IsTruthy());
        if (bin->op == "||" || bin->op == "or")
            return TScriptValue::Bool(lhs.IsTruthy() || EvalExpr(bin->right).IsTruthy());

        TScriptValue rhs = EvalExpr(bin->right);
        if (bin->op == "+")
        {
            if (lhs.IsString() || rhs.IsString())
                return TScriptValue::String(lhs.ToString() + rhs.ToString());
            return TScriptValue::Number(lhs.AsNumber() + rhs.AsNumber());
        }
        if (bin->op == "-")
            return TScriptValue::Number(lhs.AsNumber() - rhs.AsNumber());
        if (bin->op == "*")
            return TScriptValue::Number(lhs.AsNumber() * rhs.AsNumber());
        if (bin->op == "/")
            return TScriptValue::Number(rhs.AsNumber() != 0.0 ? lhs.AsNumber() / rhs.AsNumber() : 0.0);
        if (bin->op == "%")
            return TScriptValue::Number(rhs.AsNumber() != 0.0 ? Mod(lhs.AsNumber(), rhs.AsNumber()) : 0.0);
        if (bin->op == "**")
            return TScriptValue::Number(Pow(lhs.AsNumber(), rhs.AsNumber()));
        if (bin->op == "==")
            return TScriptValue::Bool(lhs == rhs);
        if (bin->op == "!=")
            return TScriptValue::Bool(lhs != rhs);
        if (bin->op == "<")
            return TScriptValue::Bool(lhs.AsNumber() < rhs.AsNumber());
        if (bin->op == ">")
            return TScriptValue::Bool(lhs.AsNumber() > rhs.AsNumber());
        if (bin->op == "<=")
            return TScriptValue::Bool(lhs.AsNumber() <= rhs.AsNumber());
        if (bin->op == ">=")
            return TScriptValue::Bool(lhs.AsNumber() >= rhs.AsNumber());
        return TScriptValue::Nil();
    }
    case ASTNodeType::UnaryOp:
    {
        auto un = StaticCastRef<UnaryOpNode>(node);
        TScriptValue val = EvalExpr(un->operand);
        if (un->op == "-" && val.IsNumber())
            return TScriptValue::Number(-val.AsNumber());
        if (un->op == "!" || un->op == "not")
            return TScriptValue::Bool(!val.IsTruthy());
        return TScriptValue::Nil();
    }
    case ASTNodeType::Call:
    {
        auto call = StaticCastRef<CallNode>(node);
        const size_t argCount = call->args.Num();
        TEFixedArray<TScriptValue, 8> stackArgs;
        TEArray<TScriptValue> heapArgs;
        const bool useStack = (argCount <= 8);
        if (!useStack)
            heapArgs.Reserve(argCount);
        for (size_t i = 0; i < argCount; ++i)
        {
            TScriptValue evaluated = EvalExpr(call->args[i]);
            if (useStack)
                stackArgs[i] = TEMove(evaluated);
            else
                heapArgs.Add(TEMove(evaluated));
        }
        TESpan<const TScriptValue> argSpan = useStack ? TESpan<const TScriptValue>(stackArgs.Data(), argCount)
                                                      : TESpan<const TScriptValue>(heapArgs.Data(), heapArgs.Num());

        if (call->callee && call->callee->type == ASTNodeType::Variable)
        {
            const TEString &calleeName = StaticCastRef<VariableNode>(call->callee)->name;
            if (calleeName == "self")
            {
                if (m_EventMap.Find(call->name) != nullptr)
                    return CallFunction(call->name, argSpan);
                TScriptValue reflectedRet;
                if (CallReflectedMethod(call->name, argSpan, reflectedRet))
                    return reflectedRet;
                return TScriptValue::Nil();
            }

            if (const TScriptValue *varVal = FindGlobalValuePtr(calleeName);
                varVal && varVal->type == EScriptValueType::ObjectRef)
            {
                TScriptValue callRet;
                if (TryCallObjectRefMethod(*varVal, call->name, argSpan, callRet))
                    return callRet;
                return TScriptValue::Nil();
            }

            TEString qualifiedName = calleeName + "." + call->name;
            if (const auto *globalFn = TEReflectionRegistry::Get().FindFunction(qualifiedName))
            {
                if (globalFn->IsValid())
                    return (*globalFn)(argSpan);
            }
            if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(calleeName))
            {
                if (const TEFunctionDesc *method = cls->FindMethod(call->name))
                {
                    if (method->IsValid() && method->IsStatic())
                        return method->Call(argSpan);
                }
            }
            return TScriptValue::Nil();
        }

        if (call->callee)
        {
            TScriptValue objVal = EvalExpr(call->callee);
            if (objVal.type == EScriptValueType::ObjectRef)
            {
                TScriptValue callRet;
                if (TryCallObjectRefMethod(objVal, call->name, argSpan, callRet))
                    return callRet;
                return TScriptValue::Nil();
            }
        }

        if (m_EventMap.Find(call->name) != nullptr)
            return CallFunction(call->name, argSpan);

        TScriptValue reflectedRet;
        if (CallReflectedMethod(call->name, argSpan, reflectedRet))
            return reflectedRet;

        if (call->name == "IsA" && argSpan.size() >= 1)
            return TScriptValue::Bool(IsA(argSpan[0].ToString()));

        if (const auto *fn = TEReflectionRegistry::Get().FindFunction(call->name); fn && fn->IsValid())
            return (*fn)(argSpan);
        return TScriptValue::Nil();
    }
    default:
        break;
    }
    return TScriptValue::Nil();
}

void TScriptInterpreter::ExecStmt(const StmtNode &node)
{
    if (!node || !ConsumeInstruction())
        return;

    const bool hasAnyBreakpoints = !m_LocalBreakpoints.IsEmpty() ||
                                   (!m_DebugScriptId.IsEmpty() && GetGlobalBreakpointStore().TotalCount.load() > 0u);
    if (hasAnyBreakpoints && node->line > 0 && node->type != ASTNodeType::Block)
    {
        const bool hitLocal = !m_LocalBreakpoints.IsEmpty() && m_LocalBreakpoints.Contains(node->line);
        const bool hitGlobal = !m_DebugScriptId.IsEmpty() && HasGlobalBreakpoint(m_DebugScriptId, node->line);
        if (hitLocal || hitGlobal)
        {
            const TEString id = !m_DebugScriptId.IsEmpty() ? m_DebugScriptId : m_ClassName;
            TE_CORE_INFO("[TScript Breakpoint] {0}:{1} ({2})", id.c_str(), node->line, m_ActiveFuncName.c_str());
            if (m_BreakpointHitFn)
                m_BreakpointHitFn(id, m_ActiveFuncName, node->line);

            BreakpointHitFn globalCb;
            {
                auto &store = GetGlobalBreakpointStore();
                TELockGuard<TEMutex> lock(store.Mutex);
                globalCb = store.GlobalHitFn;
            }
            if (globalCb)
                globalCb(id, m_ActiveFuncName, node->line);
        }
    }

    if (m_AstDepth >= kDefaultMaxAstDepth)
    {
        m_RuntimeError = "[TScript] Statement nesting depth exceeded.";
        return;
    }

    struct DepthGuard
    {
        uint32_t &D;
        explicit DepthGuard(uint32_t &d) : D(d) { ++D; }
        ~DepthGuard() { --D; }
    } guard(m_AstDepth);

    switch (node->type)
    {
    case ASTNodeType::Block:
        ExecBlock(*StaticCastRef<BlockNode>(node));
        break;
    case ASTNodeType::VarDecl:
    {
        auto varDecl = StaticCastRef<VarDeclNode>(node);
        SetGlobal(varDecl->name, varDecl->init ? EvalExpr(varDecl->init) : TScriptValue::Nil());
        break;
    }
    case ASTNodeType::If:
    {
        auto ifNode = StaticCastRef<IfNode>(node);
        if (EvalExpr(ifNode->condition).IsTruthy())
        {
            if (ifNode->thenBlock)
                ExecBlock(*ifNode->thenBlock);
        }
        else if (ifNode->elseBlock)
        {
            ExecBlock(*ifNode->elseBlock);
        }
        break;
    }
    case ASTNodeType::Switch:
    {
        auto swNode = StaticCastRef<SwitchNode>(node);
        TScriptValue target = EvalExpr(swNode->expr);
        const SwitchCaseDecl *matched = nullptr;
        const SwitchCaseDecl *defaultCase = nullptr;

        for (size_t i = 0; i < swNode->cases.Num(); ++i)
        {
            const auto &c = swNode->cases[i];
            if (c.isDefault)
            {
                defaultCase = &c;
                continue;
            }
            for (size_t v = 0; v < c.values.Num(); ++v)
            {
                if (ScriptValuesEqual(target, EvalExpr(c.values[v])))
                {
                    matched = &c;
                    break;
                }
            }
            if (matched)
                break;
        }

        const SwitchCaseDecl *toRun = matched ? matched : defaultCase;
        if (toRun && toRun->body)
        {
            ExecBlock(*toRun->body);
            m_HasBroken = false;
        }
        break;
    }
    case ASTNodeType::Break:
        m_HasBroken = true;
        break;
    case ASTNodeType::Parallel:
    {
        auto parNode = StaticCastRef<ParallelNode>(node);
        const size_t branchCount = parNode->branches.Num();
        if (branchCount == 0)
            break;

        TEMap<TEString, int32> writeCounts;
        for (size_t i = 0; i < branchCount; ++i)
        {
            TESet<TEString> assigned;
            CollectAssignedVars(parNode->branches[i], assigned);
            for (const auto &varName : assigned)
            {
                int32 *existing = writeCounts.Find(varName);
                writeCounts[varName] = existing ? (*existing + 1) : 1;
            }
        }
        writeCounts.ForEach(
            [&](const TEString &varName, int32 count)
            {
                if (count > 1)
                {
                    TEString warn = "[TScript] Parallel branch write conflict on variable '" + varName +
                                    "'; merging deterministically in declaration order.";
                    m_RuntimeWarnings.Add(warn);
                    TE_CORE_WARN("{}", warn.c_str());
                }
            });

        const TEArray<TScriptValue> baseSlots = m_GlobalSlots;
        const TEArray<TEString> baseNames = m_GlobalSlotNames;
        const TEMap<uint64_t, uint32_t> baseHashMap = m_GlobalNameHashToSlot;

        auto runBranch = [&](size_t i, TEArray<TScriptValue> &outSlots, TEArray<TEString> &outNames, TEString &outErr,
                             TEArray<TEString> &outWarns)
        {
            TScriptInterpreter child;
            child.m_Program = m_Program;
            child.m_GlobalSlots = baseSlots;
            child.m_GlobalSlotNames = baseNames;
            child.m_GlobalNameHashToSlot = baseHashMap;
            child.m_EventMap = m_EventMap;
            child.m_BoundEntityID = m_BoundEntityID;
            child.m_Scene = m_Scene;
            child.m_BoundObject = m_BoundObject;
            child.m_BoundObjectClassName = m_BoundObjectClassName;
            child.m_ClassName = m_ClassName;
            child.m_BaseClassNames = m_BaseClassNames;
            child.m_ClassTypeId = m_ClassTypeId;
            child.m_MaxInstructions = m_MaxInstructions;
            child.m_MaxCallDepth = m_MaxCallDepth;
            child.m_InParallelBranch = true;
            child.m_ForceSequentialParallel = m_ForceSequentialParallel;

            if (parNode->branches[i])
                child.ExecBlock(*parNode->branches[i]);
            outSlots = TEMove(child.m_GlobalSlots);
            outNames = TEMove(child.m_GlobalSlotNames);
            outErr = TEMove(child.m_RuntimeError);
            outWarns = TEMove(child.m_RuntimeWarnings);
        };

        TEArray<TEArray<TScriptValue>> branchSlots;
        TEArray<TEArray<TEString>> branchNames;
        TEArray<TEString> branchErrors;
        TEArray<TEArray<TEString>> branchWarnings;
        branchSlots.Resize(branchCount);
        branchNames.Resize(branchCount);
        branchErrors.Resize(branchCount);
        branchWarnings.Resize(branchCount);

        if (branchCount == 1 || m_InParallelBranch || m_ForceSequentialParallel)
        {
            for (size_t i = 0; i < branchCount; ++i)
                runBranch(i, branchSlots[i], branchNames[i], branchErrors[i], branchWarnings[i]);
        }
        else
        {
            TEMutex doneMutex;
            TEConditionVariable doneCV;
            size_t remaining = branchCount;
            ThreadPool &pool = GetTScriptParallelPool();
            for (size_t i = 0; i < branchCount; ++i)
            {
                pool.Enqueue(
                    [&, i]()
                    {
                        runBranch(i, branchSlots[i], branchNames[i], branchErrors[i], branchWarnings[i]);
                        {
                            TELockGuard<TEMutex> lock(doneMutex);
                            if (remaining > 0)
                                --remaining;
                        }
                        doneCV.notify_all();
                    });
            }
            TEUniqueLock<TEMutex> lock(doneMutex);
            doneCV.wait(lock, [&remaining]() { return remaining == 0; });
        }

        // Deterministic post-join merge in declaration order
        for (size_t i = 0; i < branchCount; ++i)
        {
            const auto &bSlots = branchSlots[i];
            const auto &bNames = branchNames[i];
            const size_t sharedCount = (bSlots.Num() < baseSlots.Num()) ? bSlots.Num() : baseSlots.Num();
            for (size_t s = 0; s < sharedCount; ++s)
            {
                if (!ScriptValuesEqual(baseSlots[s], bSlots[s]))
                    m_GlobalSlots[s] = bSlots[s];
            }
            for (size_t s = baseSlots.Num(); s < bSlots.Num() && s < bNames.Num(); ++s)
                SetGlobal(bNames[s], bSlots[s]);
            for (const auto &w : branchWarnings[i])
                m_RuntimeWarnings.Add(w);
            if (!branchErrors[i].IsEmpty() && m_RuntimeError.IsEmpty())
                m_RuntimeError = branchErrors[i];
        }
        break;
    }
    case ASTNodeType::While:
    {
        auto whileNode = StaticCastRef<WhileNode>(node);
        while (ConsumeInstruction() && EvalExpr(whileNode->condition).IsTruthy())
        {
            if (whileNode->body)
                ExecBlock(*whileNode->body);
            if (m_HasBroken)
            {
                m_HasBroken = false;
                break;
            }
            if (m_HasReturned || !m_RuntimeError.IsEmpty())
                break;
        }
        break;
    }
    case ASTNodeType::ForCStyle:
    {
        auto forNode = StaticCastRef<ForCStyleNode>(node);
        if (forNode->init)
            ExecStmt(forNode->init);
        while (ConsumeInstruction() && (!forNode->condition || EvalExpr(forNode->condition).IsTruthy()))
        {
            if (forNode->body)
                ExecBlock(*forNode->body);
            if (m_HasBroken)
            {
                m_HasBroken = false;
                break;
            }
            if (m_HasReturned || !m_RuntimeError.IsEmpty())
                break;
            if (forNode->step)
                ExecStmt(forNode->step);
        }
        break;
    }
    case ASTNodeType::Return:
    {
        auto retNode = StaticCastRef<ReturnNode>(node);
        m_ReturnValue = retNode->value ? EvalExpr(retNode->value) : TScriptValue::Nil();
        m_HasReturned = true;
        break;
    }
    default:
        EvalExpr(node);
        break;
    }
}

void TScriptInterpreter::ExecBlock(const BlockNode &block)
{
    for (size_t i = 0; i < block.statements.Num(); ++i)
    {
        if (m_ExecutionHook)
            m_ExecutionHook(m_ActiveFuncName, static_cast<int32_t>(i));
        ExecStmt(block.statements[i]);
        if (m_HasReturned || m_HasBroken || !m_RuntimeError.IsEmpty())
            break;
    }
}

void TScriptInterpreter::SetDebugScriptId(const TEString &scriptId)
{
    m_DebugScriptId = NormalizeDebugScriptId(scriptId);
}

void TScriptInterpreter::SetBreakpoint(int32_t line, bool enabled)
{
    if (line <= 0)
        return;
    if (enabled)
        m_LocalBreakpoints.Add(line);
    else
        m_LocalBreakpoints.Remove(line);
}

bool TScriptInterpreter::HasBreakpoint(int32_t line) const { return m_LocalBreakpoints.Contains(line); }

void TScriptInterpreter::ClearBreakpoints() { m_LocalBreakpoints.Clear(); }

void TScriptInterpreter::SetGlobalBreakpoint(const TEString &scriptId, int32_t line, bool enabled)
{
    const TEString key = NormalizeDebugScriptId(scriptId);
    if (key.IsEmpty() || line <= 0)
        return;
    auto &store = GetGlobalBreakpointStore();
    TELockGuard<TEMutex> lock(store.Mutex);
    if (enabled)
    {
        TESet<int32_t> &lines = store.ScriptLines[key];
        if (!lines.Contains(line))
        {
            lines.Add(line);
            store.TotalCount.fetch_add(1u);
        }
    }
    else if (TESet<int32_t> *lines = store.ScriptLines.Find(key))
    {
        if (lines->Contains(line))
        {
            lines->Remove(line);
            const uint32_t cur = store.TotalCount.load();
            if (cur > 0u)
                store.TotalCount.store(cur - 1u);
        }
        if (lines->IsEmpty())
            store.ScriptLines.Remove(key);
    }
}

bool TScriptInterpreter::HasGlobalBreakpoint(const TEString &scriptId, int32_t line)
{
    const TEString key = NormalizeDebugScriptId(scriptId);
    if (key.IsEmpty() || line <= 0)
        return false;
    auto &store = GetGlobalBreakpointStore();
    if (store.TotalCount.load() == 0u)
        return false;
    TELockGuard<TEMutex> lock(store.Mutex);
    if (const TESet<int32_t> *lines = store.ScriptLines.Find(key))
        return lines->Contains(line);
    return false;
}

void TScriptInterpreter::ClearGlobalBreakpoints(const TEString &scriptId)
{
    const TEString key = NormalizeDebugScriptId(scriptId);
    if (key.IsEmpty())
        return;
    auto &store = GetGlobalBreakpointStore();
    TELockGuard<TEMutex> lock(store.Mutex);
    if (const TESet<int32_t> *lines = store.ScriptLines.Find(key))
    {
        const uint32_t removed = static_cast<uint32_t>(lines->Num());
        const uint32_t cur = store.TotalCount.load();
        store.TotalCount.store(cur > removed ? (cur - removed) : 0u);
    }
    store.ScriptLines.Remove(key);
}

void TScriptInterpreter::ClearAllGlobalBreakpoints()
{
    auto &store = GetGlobalBreakpointStore();
    TELockGuard<TEMutex> lock(store.Mutex);
    store.ScriptLines.Clear();
    store.TotalCount.store(0u);
    store.GlobalHitFn = nullptr;
}

void TScriptInterpreter::SetGlobalBreakpointHitCallback(BreakpointHitFn fn)
{
    auto &store = GetGlobalBreakpointStore();
    TELockGuard<TEMutex> lock(store.Mutex);
    store.GlobalHitFn = TEMove(fn);
}

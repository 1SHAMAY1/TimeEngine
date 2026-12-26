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
#include "Threading/Threading.hpp"

void TScriptInterpreter::LoadProgram(const TScriptProgram &program)
{
    m_Program = program;
    m_Globals.clear();
    m_EventMap.clear();
    m_RuntimeError = "";
    m_RuntimeWarnings.Clear();
    m_ClassName = "";
    m_BaseClassNames.Clear();
    m_ClassTypeId = TE_INVALID_TYPE_ID;
    m_HasReturned = false;
    m_HasBroken = false;
    m_ReturnValue = TScriptValue::Nil();

    if (m_Program.classes.Num() > 0 && m_Program.classes[0])
    {
        m_ClassName = m_Program.classes[0]->className;
        m_BaseClassNames = m_Program.classes[0]->baseClasses;
        m_ClassTypeId = TEReflectionRegistry::Get().InternTypeId(m_ClassName);
    }

    // Process top-level and class elements
    for (const auto &cls : m_Program.classes)
    {
        for (const auto &member : cls->members)
        {
            if (member->type == ASTNodeType::PropertyDecl)
            {
                auto prop = StaticCastRef<PropertyDeclNode>(member);
                m_Globals[prop->name] = prop->defaultValue;
            }
            else if (member->type == ASTNodeType::VarDecl)
            {
                auto varDecl = StaticCastRef<VarDeclNode>(member);
                if (varDecl->init)
                {
                    m_Globals[varDecl->name] = EvalExpr(varDecl->init);
                }
                else
                {
                    m_Globals[varDecl->name] = TScriptValue::Nil();
                }
            }
            else if (member->type == ASTNodeType::EventFunc)
            {
                auto evt = StaticCastRef<EventFuncNode>(member);
                m_EventMap[evt->eventName] = evt.get();
            }
        }
    }

    for (const auto &stmt : m_Program.topLevel)
    {
        if (stmt->type == ASTNodeType::EventFunc)
        {
            auto evt = StaticCastRef<EventFuncNode>(stmt);
            m_EventMap[evt->eventName] = evt.get();
        }
        else
        {
            ExecStmt(stmt);
        }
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

TScriptValue TScriptInterpreter::CallFunction(const TEString &name, TESpan<const TScriptValue> args)
{
    auto it = m_EventMap.find(name);
    if (it == m_EventMap.end() || !it->second || !it->second->body)
        return TScriptValue::Nil();

    if (it->second->spec.Net.HasAuthorityGuard() &&
        !TEReflectionRegistry::Get().CheckNetAuthority(it->second->spec.Net.GetAuthorityGuard(), m_BoundObject, name))
    {
        return TScriptValue::Nil();
    }

    const size_t paramCount = it->second->params.Num();
    for (size_t i = 0; i < paramCount && i < args.size(); ++i)
    {
        m_Globals[it->second->params[i].name] = args[i];
    }

    m_HasReturned = false;
    m_HasBroken = false;
    m_ReturnValue = TScriptValue::Nil();
    ExecBlock(*it->second->body);
    TScriptValue result = m_HasReturned ? m_ReturnValue : TScriptValue::Nil();
    m_HasReturned = false;
    m_HasBroken = false;
    m_ReturnValue = TScriptValue::Nil();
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
    m_Globals["self_entity"] = TScriptValue::Number(static_cast<double>(entityID));
    if (m_Scene)
        m_Globals["scene"] = TScriptValue::ObjectRef(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(m_Scene)));
}

void TScriptInterpreter::BindObject(void *instance, const TEString &className)
{
    m_BoundObject = instance;
    m_BoundObjectClassName = className;
}

namespace
{
static TScriptValue ParseReflectedStringToScriptValue(const TEString &raw)
{
    if (raw == "true")
        return TScriptValue::Bool(true);
    if (raw == "false")
        return TScriptValue::Bool(false);

    bool isNum = !raw.IsEmpty();
    bool seenDot = false;
    for (size_t c = 0; c < raw.Length(); ++c)
    {
        char ch = raw[c];
        if (c == 0 && (ch == '-' || ch == '+'))
            continue;
        if (ch == '.' && !seenDot)
        {
            seenDot = true;
            continue;
        }
        if (ch < '0' || ch > '9')
        {
            isNum = false;
            break;
        }
    }
    if (isNum && !(raw.Length() == 1 && (raw[0] == '-' || raw[0] == '+' || raw[0] == '.')))
        return TScriptValue::Number(static_cast<double>(raw.ToFloat()));
    return TScriptValue::String(raw);
}

static const TEProperty *FindReflectedPropertyInHierarchy(const TEString &startClass, const TEString &propName,
                                                          const TEString &scriptClassName, bool &outIsInherited)
{
    auto &reg = TEReflectionRegistry::Get();
    TEString cur = startClass;
    bool inherited = (!scriptClassName.IsEmpty() && scriptClassName != startClass);
    int depth = 0;
    while (!cur.IsEmpty() && depth < 16)
    {
        const TEClass *cls = reg.FindClass(cur);
        if (!cls)
            break;
        if (const TEProperty *prop = cls->FindProperty(propName))
        {
            outIsInherited = inherited;
            return prop;
        }
        cur = cls->GetParentName();
        inherited = true;
        ++depth;
    }
    return nullptr;
}

static const TEFunctionDesc *FindReflectedMethodInHierarchy(const TEString &startClass, const TEString &methodName,
                                                            const TEString &scriptClassName, bool &outIsInherited)
{
    auto &reg = TEReflectionRegistry::Get();
    TEString cur = startClass;
    bool inherited = (!scriptClassName.IsEmpty() && scriptClassName != startClass);
    int depth = 0;
    while (!cur.IsEmpty() && depth < 16)
    {
        const TEClass *cls = reg.FindClass(cur);
        if (!cls)
            break;
        if (const TEFunctionDesc *fn = cls->FindMethod(methodName))
        {
            outIsInherited = inherited;
            return fn;
        }
        cur = cls->GetParentName();
        inherited = true;
        ++depth;
    }
    return nullptr;
}
} // namespace

bool TScriptInterpreter::ReadReflectedProperty(const TEString &field, TScriptValue &outVal) const
{
    if (!m_BoundObject || m_BoundObjectClassName.IsEmpty())
        return false;

    bool isInherited = false;
    const TEProperty *prop = FindReflectedPropertyInHierarchy(m_BoundObjectClassName, field, m_ClassName, isInherited);
    if (!prop)
        return false;

    if (prop->IsPrivate() && isInherited)
    {
        TE_CORE_WARN("[TScript] Access denied: cannot read private property '{}.{}'", m_BoundObjectClassName.c_str(),
                     field.c_str());
        return false;
    }

    outVal = ParseReflectedStringToScriptValue(prop->ToString(prop->IsStatic() ? nullptr : m_BoundObject));
    return true;
}

bool TScriptInterpreter::WriteReflectedProperty(const TEString &field, const TEString &op, const TScriptValue &val)
{
    if (!m_BoundObject || m_BoundObjectClassName.IsEmpty())
        return false;

    bool isInherited = false;
    const TEProperty *prop = FindReflectedPropertyInHierarchy(m_BoundObjectClassName, field, m_ClassName, isInherited);
    if (!prop)
        return false;

    if (prop->IsPrivate() && isInherited)
    {
        TE_CORE_WARN("[TScript] Access denied: cannot write private property '{}.{}'", m_BoundObjectClassName.c_str(),
                     field.c_str());
        return false;
    }

    if (prop->IsReadOnly())
    {
        TE_CORE_WARN("[TScript] Access denied: property '{}.{}' is ReadOnly", m_BoundObjectClassName.c_str(),
                     field.c_str());
        return false;
    }

    TScriptValue finalVal = val;
    if (op != "=")
    {
        TScriptValue cur = ParseReflectedStringToScriptValue(prop->ToString(prop->IsStatic() ? nullptr : m_BoundObject));
        if (op == "+=")
            finalVal = TScriptValue::Number(cur.AsNumber() + val.AsNumber());
        else if (op == "-=")
            finalVal = TScriptValue::Number(cur.AsNumber() - val.AsNumber());
        else if (op == "*=")
            finalVal = TScriptValue::Number(cur.AsNumber() * val.AsNumber());
        else if (op == "/=")
            finalVal = TScriptValue::Number(val.AsNumber() != 0.0 ? cur.AsNumber() / val.AsNumber() : cur.AsNumber());
    }

    return prop->FromString(prop->IsStatic() ? nullptr : m_BoundObject, finalVal.ToString());
}

bool TScriptInterpreter::CallReflectedMethod(const TEString &methodName, const TEArray<TScriptValue> &args,
                                             TScriptValue &outVal)
{
    if (!m_BoundObject || m_BoundObjectClassName.IsEmpty())
        return false;

    bool isInherited = false;
    const TEFunctionDesc *fn =
        FindReflectedMethodInHierarchy(m_BoundObjectClassName, methodName, m_ClassName, isInherited);
    if (!fn || !fn->IsValid())
        return false;

    if (fn->IsPrivate() && isInherited)
    {
        TE_CORE_WARN("[TScript] Access denied: cannot call private method '{}.{}'", m_BoundObjectClassName.c_str(),
                     methodName.c_str());
        outVal = TScriptValue::Nil();
        return true;
    }

    outVal = fn->IsStatic() ? fn->Call(TESpan<const TScriptValue>(args.Data(), args.Num()))
                            : fn->CallOn(m_BoundObject, TESpan<const TScriptValue>(args.Data(), args.Num()));
    return true;
}

void TScriptInterpreter::DispatchReady()
{
    auto it = m_EventMap.find("on_ready");
    if (it != m_EventMap.end() && it->second->body)
    {
        ExecBlock(*it->second->body);
    }
}

void TScriptInterpreter::DispatchUpdate(float dt)
{
    auto it = m_EventMap.find("on_update");
    if (it != m_EventMap.end() && it->second->body)
    {
        // Expose parameter dt if expected
        if (!it->second->params.empty())
        {
            m_Globals[it->second->params[0].name] = TScriptValue::Number(dt);
        }
        ExecBlock(*it->second->body);
    }
}

void TScriptInterpreter::DispatchCollision(uint64_t otherEntityID)
{
    auto it = m_EventMap.find("on_collision");
    if (it != m_EventMap.end() && it->second->body)
    {
        if (!it->second->params.empty())
        {
            m_Globals[it->second->params[0].name] = TScriptValue::Entity(otherEntityID);
        }
        ExecBlock(*it->second->body);
    }
}

void TScriptInterpreter::DispatchInput(const TEArray<InputActionBinding> &bindings)
{
    auto it = m_EventMap.find("on_input");
    if (it != m_EventMap.end() && it->second->body)
    {
        ExecBlock(*it->second->body);
    }
}

void TScriptInterpreter::DispatchAction(const TEString &actionName, float axisValue)
{
    auto it = m_EventMap.find("on_action");
    if (it != m_EventMap.end() && it->second->body)
    {
        if (!it->second->params.empty())
            m_Globals[it->second->params[0].name] = TScriptValue::String(actionName);
        if (it->second->params.size() >= 2)
            m_Globals[it->second->params[1].name] = TScriptValue::Number(axisValue);
        ExecBlock(*it->second->body);
    }
}

void TScriptInterpreter::DispatchTimer(const TEString &name)
{
    auto it = m_EventMap.find("on_timer");
    if (it != m_EventMap.end() && it->second->body)
    {
        if (!it->second->params.empty())
        {
            m_Globals[it->second->params[0].name] = TScriptValue::String(name);
        }
        ExecBlock(*it->second->body);
    }
}

void TScriptInterpreter::DispatchDestroy()
{
    auto it = m_EventMap.find("on_destroy");
    if (it != m_EventMap.end() && it->second->body)
    {
        ExecBlock(*it->second->body);
    }
}

TEMap<TEString, TScriptValue> TScriptInterpreter::SnapshotVariables() const { return m_Globals; }

void TScriptInterpreter::RestoreVariables(const TEMap<TEString, TScriptValue> &snapshot) { m_Globals = snapshot; }

TScriptValue TScriptInterpreter::GetProperty(const ExprNode &target, const TEString &field)
{
    // Special case: target is self or transform
    if (target && target->type == ASTNodeType::Variable)
    {
        TEString varName = StaticCastRef<VariableNode>(target)->name;
        if (varName == "self")
        {
            const TScriptValue *localProp = m_Globals.Find(field);
            if (localProp)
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
        // Static reflected property access: ClassName.StaticProp
        if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(varName))
        {
            if (const TEProperty *prop = cls->FindProperty(field); prop && prop->IsStatic())
            {
                if (prop->IsPrivate() && m_ClassName != varName)
                {
                    TE_CORE_WARN("[TScript] Access denied: cannot read private static property '{}.{}'",
                                 varName.c_str(), field.c_str());
                    return TScriptValue::Nil();
                }
                return ParseReflectedStringToScriptValue(prop->ToString(nullptr));
            }
        }
    }

    // Nested case: target is PropertyAccess (e.g. transform.position.x)
    if (target && target->type == ASTNodeType::PropertyAccess)
    {
        auto parentProp = StaticCastRef<PropertyAccessNode>(target);
        if (parentProp->object && parentProp->object->type == ASTNodeType::Variable)
        {
            TEString objName = StaticCastRef<VariableNode>(parentProp->object)->name;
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
    return TScriptValue::Nil();
}

void TScriptInterpreter::SetProperty(const ExprNode &target, const TEString &field, const TEString &op,
                                     const TScriptValue &val)
{
    // Special case 1: transform.position.x += 10.0 (target is PropertyAccess: transform.position)
    if (target && target->type == ASTNodeType::PropertyAccess)
    {
        auto propAccess = StaticCastRef<PropertyAccessNode>(target);
        if (propAccess->object && propAccess->object->type == ASTNodeType::Variable)
        {
            TEString objName = StaticCastRef<VariableNode>(propAccess->object)->name;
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

    // Special case 2: self.prop = ... or transform.position = {10, 20}
    if (target && target->type == ASTNodeType::Variable)
    {
        TEString varName = StaticCastRef<VariableNode>(target)->name;
        if (varName == "self")
        {
            if (TScriptValue *localProp = m_Globals.Find(field))
            {
                if (op == "=")
                    *localProp = val;
                else if (op == "+=")
                    *localProp = TScriptValue::Number(localProp->AsNumber() + val.AsNumber());
                else if (op == "-=")
                    *localProp = TScriptValue::Number(localProp->AsNumber() - val.AsNumber());
                else if (op == "*=")
                    *localProp = TScriptValue::Number(localProp->AsNumber() * val.AsNumber());
                else if (op == "/=")
                    *localProp = TScriptValue::Number(val.AsNumber() != 0.0 ? localProp->AsNumber() / val.AsNumber()
                                                                            : localProp->AsNumber());
                return;
            }
            if (WriteReflectedProperty(field, op, val))
                return;
            m_Globals[field] = val;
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

        // Static reflected property write: ClassName.StaticProp = val
        if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(varName))
        {
            if (const TEProperty *prop = cls->FindProperty(field); prop && prop->IsStatic())
            {
                if (prop->IsPrivate() && m_ClassName != varName)
                {
                    TE_CORE_WARN("[TScript] Access denied: cannot write private static property '{}.{}'",
                                 varName.c_str(), field.c_str());
                    return;
                }
                if (prop->IsReadOnly())
                {
                    TE_CORE_WARN("[TScript] Access denied: static property '{}.{}' is ReadOnly",
                                 varName.c_str(), field.c_str());
                    return;
                }
                TScriptValue finalVal = val;
                if (op != "=")
                {
                    TScriptValue cur = ParseReflectedStringToScriptValue(prop->ToString(nullptr));
                    if (op == "+=")
                        finalVal = TScriptValue::Number(cur.AsNumber() + val.AsNumber());
                    else if (op == "-=")
                        finalVal = TScriptValue::Number(cur.AsNumber() - val.AsNumber());
                    else if (op == "*=")
                        finalVal = TScriptValue::Number(cur.AsNumber() * val.AsNumber());
                    else if (op == "/=")
                        finalVal = TScriptValue::Number(val.AsNumber() != 0.0 ? cur.AsNumber() / val.AsNumber()
                                                                              : cur.AsNumber());
                }
                prop->FromString(nullptr, finalVal.ToString());
                return;
            }
        }

        TScriptValue base = m_Globals[varName];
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
                    v.x /= rhs;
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
                    v.y /= rhs;
            }
            m_Globals[varName] = TScriptValue::Vec2(v);
        }
    }
}

TScriptValue TScriptInterpreter::EvalExpr(const ExprNode &node)
{
    if (!node)
        return TScriptValue::Nil();

    switch (node->type)
    {
    case ASTNodeType::Literal:
    {
        auto lit = StaticCastRef<LiteralNode>(node);
        return lit->value;
    }
    case ASTNodeType::Variable:
    {
        auto varNode = StaticCastRef<VariableNode>(node);
        auto it = m_Globals.find(varNode->name);
        if (it != m_Globals.end())
            return it->second;
        return TScriptValue::Nil();
    }
    case ASTNodeType::Assign:
    {
        auto assign = StaticCastRef<AssignNode>(node);
        TScriptValue rhs = EvalExpr(assign->value);
        if (assign->op == "=")
        {
            m_Globals[assign->name] = rhs;
        }
        else if (assign->op == "+=")
        {
            m_Globals[assign->name] = TScriptValue::Number(m_Globals[assign->name].AsNumber() + rhs.AsNumber());
        }
        else if (assign->op == "-=")
        {
            m_Globals[assign->name] = TScriptValue::Number(m_Globals[assign->name].AsNumber() - rhs.AsNumber());
        }
        else if (assign->op == "*=")
        {
            m_Globals[assign->name] = TScriptValue::Number(m_Globals[assign->name].AsNumber() * rhs.AsNumber());
        }
        else if (assign->op == "/=")
        {
            m_Globals[assign->name] = TScriptValue::Number(m_Globals[assign->name].AsNumber() / rhs.AsNumber());
        }
        return m_Globals[assign->name];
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
        TScriptValue rhs = EvalExpr(bin->right);

        if (bin->op == "+")
        {
            if (lhs.IsString() || rhs.IsString())
            {
                return TScriptValue::String(lhs.ToString() + rhs.ToString());
            }
            return TScriptValue::Number(lhs.AsNumber() + rhs.AsNumber());
        }
        if (bin->op == "-")
            return TScriptValue::Number(lhs.AsNumber() - rhs.AsNumber());
        if (bin->op == "*")
            return TScriptValue::Number(lhs.AsNumber() * rhs.AsNumber());
        if (bin->op == "/")
            return TScriptValue::Number(lhs.AsNumber() / rhs.AsNumber());
        if (bin->op == "%")
            return TScriptValue::Number(Mod(lhs.AsNumber(), rhs.AsNumber()));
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
        if (bin->op == "&&" || bin->op == "or")
            return TScriptValue::Bool(lhs.IsTruthy() && rhs.IsTruthy());
        if (bin->op == "||" || bin->op == "or")
            return TScriptValue::Bool(lhs.IsTruthy() || rhs.IsTruthy());

        return TScriptValue::Nil();
    }
    case ASTNodeType::UnaryOp:
    {
        auto un = StaticCastRef<UnaryOpNode>(node);
        TScriptValue val = EvalExpr(un->operand);
        if (un->op == "-" && val.IsNumber())
            return TScriptValue::Number(-val.AsNumber());
        if ((un->op == "!" || un->op == "not"))
            return TScriptValue::Bool(!val.IsTruthy());
        return TScriptValue::Nil();
    }
    case ASTNodeType::Call:
    {
        auto call = StaticCastRef<CallNode>(node);
        TEArray<TScriptValue> args;
        for (const auto &a : call->args)
            args.push_back(EvalExpr(a));

        // Member or static qualified call: self.Method(...) or ClassName.StaticFunc(...)
        if (call->callee && call->callee->type == ASTNodeType::Variable)
        {
            TEString calleeName = StaticCastRef<VariableNode>(call->callee)->name;
            if (calleeName == "self")
            {
                auto evtIt = m_EventMap.find(call->name);
                if (evtIt != m_EventMap.end() && evtIt->second && evtIt->second->body)
                {
                    return CallFunction(call->name, TESpan<const TScriptValue>(args.Data(), args.Num()));
                }
                TScriptValue reflectedRet;
                if (CallReflectedMethod(call->name, args, reflectedRet))
                    return reflectedRet;
                return TScriptValue::Nil();
            }

            // Static function call on a class or TFunctionLibrary: ClassName.Func(...)
            TEString qualifiedName = calleeName + "." + call->name;
            if (const auto *globalFn = TEReflectionRegistry::Get().FindFunction(qualifiedName))
            {
                if (globalFn->IsValid())
                {
                    if (globalFn->IsPrivate())
                    {
                        TE_CORE_WARN("[TScript] Access denied: cannot call private static function '{}'",
                                     qualifiedName.c_str());
                        return TScriptValue::Nil();
                    }
                    return (*globalFn)(args);
                }
            }
            if (const TEClass *cls = TEReflectionRegistry::Get().FindClass(calleeName))
            {
                if (const TEFunctionDesc *method = cls->FindMethod(call->name))
                {
                    if (method->IsValid() && method->IsStatic())
                    {
                        if (method->IsPrivate())
                        {
                            TE_CORE_WARN("[TScript] Access denied: cannot call private static method '{}'",
                                         qualifiedName.c_str());
                            return TScriptValue::Nil();
                        }
                        return method->Call(TESpan<const TScriptValue>(args.Data(), args.Num()));
                    }
                }
            }
            return TScriptValue::Nil();
        }

        auto evtIt = m_EventMap.find(call->name);
        if (evtIt != m_EventMap.end() && evtIt->second && evtIt->second->body)
        {
            return CallFunction(call->name, TESpan<const TScriptValue>(args.Data(), args.Num()));
        }

        TScriptValue reflectedRet;
        if (CallReflectedMethod(call->name, args, reflectedRet))
            return reflectedRet;

        if (call->name == "IsA" && args.Num() >= 1)
            return TScriptValue::Bool(IsA(args[0].ToString()));

        if (const auto *fn = TEReflectionRegistry::Get().FindFunction(call->name); fn && fn->IsValid())
        {
            if (fn->IsPrivate())
            {
                TE_CORE_WARN("[TScript] Access denied: cannot call private reflected function '{}'",
                             call->name.c_str());
                return TScriptValue::Nil();
            }
            return (*fn)(args);
        }
        return TScriptValue::Nil();
    }
    default:
        break;
    }
    return TScriptValue::Nil();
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
        return a.stringVal == b.stringVal;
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

static ThreadPool &GetTScriptParallelPool()
{
    static ThreadPool s_Pool(4);
    return s_Pool;
}

void TScriptInterpreter::ExecStmt(const StmtNode &node)
{
    if (!node)
        return;

    switch (node->type)
    {
    case ASTNodeType::Block:
    {
        auto block = StaticCastRef<BlockNode>(node);
        ExecBlock(*block);
        break;
    }
    case ASTNodeType::VarDecl:
    {
        auto varDecl = StaticCastRef<VarDeclNode>(node);
        if (varDecl->init)
        {
            m_Globals[varDecl->name] = EvalExpr(varDecl->init);
        }
        else
        {
            m_Globals[varDecl->name] = TScriptValue::Nil();
        }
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
            // Implicit break per scoped case; clear explicit break so outer loops continue.
            m_HasBroken = false;
        }
        break;
    }
    case ASTNodeType::Break:
    {
        m_HasBroken = true;
        break;
    }
    case ASTNodeType::Parallel:
    {
        auto parNode = StaticCastRef<ParallelNode>(node);
        const size_t branchCount = parNode->branches.Num();
        if (branchCount == 0)
            break;

        // Detect conflicting writes across branches and emit a deterministic warning.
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

        // Snapshot baseline globals so each branch runs in isolation and only changed keys merge back.
        const TEMap<TEString, TScriptValue> baseSnapshot = m_Globals;

        if (branchCount == 1 || m_InParallelBranch || m_ForceSequentialParallel)
        {
            TEArray<TEMap<TEString, TScriptValue>> branchGlobals;
            branchGlobals.Resize(branchCount);
            TEArray<TEString> branchErrors;
            branchErrors.Resize(branchCount);

            for (size_t i = 0; i < branchCount; ++i)
            {
                TScriptInterpreter child;
                child.m_Program = m_Program;
                child.m_Globals = baseSnapshot;
                child.m_EventMap = m_EventMap;
                child.m_BoundEntityID = m_BoundEntityID;
                child.m_Scene = m_Scene;
                child.m_BoundObject = m_BoundObject;
                child.m_BoundObjectClassName = m_BoundObjectClassName;
                child.m_ClassName = m_ClassName;
                child.m_BaseClassNames = m_BaseClassNames;
                child.m_ClassTypeId = m_ClassTypeId;
                child.m_InParallelBranch = true;
                child.m_ForceSequentialParallel = m_ForceSequentialParallel;

                if (parNode->branches[i])
                    child.ExecBlock(*parNode->branches[i]);
                branchGlobals[i] = child.m_Globals;
                branchErrors[i] = child.m_RuntimeError;
                for (const auto &w : child.m_RuntimeWarnings)
                    m_RuntimeWarnings.Add(w);
            }

            for (size_t i = 0; i < branchCount; ++i)
            {
                branchGlobals[i].ForEach(
                    [&](const TEString &k, const TScriptValue &v)
                    {
                        const TScriptValue *orig = baseSnapshot.Find(k);
                        if (!orig || !ScriptValuesEqual(*orig, v))
                            m_Globals[k] = v;
                    });
                if (!branchErrors[i].IsEmpty() && m_RuntimeError.IsEmpty())
                    m_RuntimeError = branchErrors[i];
            }
            break;
        }

        // Multi-branch concurrent execution on existing ThreadPool with deterministic join & merge.
        TEArray<TEMap<TEString, TScriptValue>> branchGlobals;
        branchGlobals.Resize(branchCount);
        TEArray<TEString> branchErrors;
        branchErrors.Resize(branchCount);
        TEArray<TEArray<TEString>> branchWarnings;
        branchWarnings.Resize(branchCount);

        TEMutex doneMutex;
        TEConditionVariable doneCV;
        size_t remaining = branchCount;

        ThreadPool &pool = GetTScriptParallelPool();
        for (size_t i = 0; i < branchCount; ++i)
        {
            TERef<BlockNode> branchBody = parNode->branches[i];
            pool.Enqueue(
                [this, i, branchBody, &baseSnapshot, &branchGlobals, &branchErrors, &branchWarnings, &doneMutex,
                 &doneCV, &remaining]()
                {
                    TScriptInterpreter child;
                    child.m_Program = m_Program;
                    child.m_Globals = baseSnapshot;
                    child.m_EventMap = m_EventMap;
                    child.m_BoundEntityID = m_BoundEntityID;
                    child.m_Scene = m_Scene;
                    child.m_BoundObject = m_BoundObject;
                    child.m_BoundObjectClassName = m_BoundObjectClassName;
                    child.m_ClassName = m_ClassName;
                    child.m_BaseClassNames = m_BaseClassNames;
                    child.m_ClassTypeId = m_ClassTypeId;
                    child.m_InParallelBranch = true;

                    if (branchBody)
                        child.ExecBlock(*branchBody);
                    branchGlobals[i] = child.m_Globals;
                    branchErrors[i] = child.m_RuntimeError;
                    branchWarnings[i] = child.m_RuntimeWarnings;

                    {
                        TELockGuard<TEMutex> lock(doneMutex);
                        if (remaining > 0)
                            --remaining;
                    }
                    doneCV.notify_all();
                });
        }

        {
            TEUniqueLock<TEMutex> lock(doneMutex);
            doneCV.wait(lock, [&remaining]() { return remaining == 0; });
        }

        // Deterministic post-join merge in declaration order.
        for (size_t i = 0; i < branchCount; ++i)
        {
            branchGlobals[i].ForEach(
                [&](const TEString &k, const TScriptValue &v)
                {
                    const TScriptValue *orig = baseSnapshot.Find(k);
                    if (!orig || !ScriptValuesEqual(*orig, v))
                        m_Globals[k] = v;
                });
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
        while (EvalExpr(whileNode->condition).IsTruthy())
        {
            if (whileNode->body)
                ExecBlock(*whileNode->body);
            if (m_HasBroken)
            {
                m_HasBroken = false;
                break;
            }
            if (m_HasReturned)
                break;
        }
        break;
    }
    case ASTNodeType::ForCStyle:
    {
        auto forNode = StaticCastRef<ForCStyleNode>(node);
        if (forNode->init)
            ExecStmt(forNode->init);
        while (!forNode->condition || EvalExpr(forNode->condition).IsTruthy())
        {
            if (forNode->body)
                ExecBlock(*forNode->body);
            if (m_HasBroken)
            {
                m_HasBroken = false;
                break;
            }
            if (m_HasReturned)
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
    for (const auto &stmt : block.statements)
    {
        ExecStmt(stmt);
        if (m_HasReturned || m_HasBroken || !m_RuntimeError.IsEmpty())
            break;
    }
}

// ── Math & System Built-ins ──────────────────────────────────────────────────
namespace
{
static double ScriptMin(double a, double b) { return Min(a, b); }
static double ScriptMax(double a, double b) { return Max(a, b); }
static double ScriptAbs(double x) { return Abs(x); }
static double ScriptSqrt(double x) { return Sqrt(x); }
static double ScriptLerp(double a, double b, double t) { return a + (b - a) * t; }
} // namespace

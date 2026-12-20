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

void TScriptInterpreter::LoadProgram(const TScriptProgram &program)
{
    m_Program = program;
    m_Globals.clear();
    m_EventMap.clear();
    m_RuntimeError = "";
    m_ClassName = "";
    m_ClassTypeId = TE_INVALID_TYPE_ID;

    if (m_Program.classes.Num() > 0 && m_Program.classes[0])
    {
        m_ClassName = m_Program.classes[0]->className;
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

    const size_t paramCount = it->second->params.Num();
    for (size_t i = 0; i < paramCount && i < args.size(); ++i)
    {
        m_Globals[it->second->params[i].name] = args[i];
    }

    ExecBlock(*it->second->body);
    return TScriptValue::Nil();
}

uint64_t TScriptInterpreter::BindDelegate(void *target, const TEString &delegateName, const TEString &handlerName)
{
    if (!target || delegateName.IsEmpty() || handlerName.IsEmpty())
        return 0;
    return TEReflectedDelegateHub::Get().Bind(
        target, delegateName,
        [this, handlerName](TESpan<const TScriptValue> args) { this->CallFunction(handlerName, args); });
}

void TScriptInterpreter::UnbindDelegate(uint64_t handle)
{
    TEReflectedDelegateHub::Get().Unbind(handle);
}

void TScriptInterpreter::BindEntity(uint64_t entityID, TERef<Scene> scene)
{
    m_BoundEntityID = entityID;
    m_Scene = scene.get();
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

TScriptValue TScriptInterpreter::CallBuiltin(const TEString &name, const TEArray<TScriptValue> &args)
{
    // Context-sensitive Built-ins (requires bound Scene / Entity context)
    if (name == "find_entity" && args.size() >= 1 && m_Scene != nullptr)
    {
        TEString targetTag = args[0].ToString();
        auto &em = m_Scene->GetEntityManager();
        for (EntityID id : em.GetAliveEntities())
        {
            auto *tagComp = em.GetComponent<TagComponent>(id);
            if (tagComp && tagComp->Tag == targetTag)
            {
                return TScriptValue::Entity(id);
            }
        }
        return TScriptValue::Nil();
    }

    if (name == "spawn" && m_Scene != nullptr)
    {
        TEString entityName = args.size() >= 1 ? args[0].ToString() : "SpawnedEntity";
        TEVector2 pos = {0.0f, 0.0f};
        if (args.size() >= 3)
        {
            pos.x = static_cast<float>(args[1].AsNumber());
            pos.y = static_cast<float>(args[2].AsNumber());
        }
        else if (args.size() >= 2 && args[1].IsVec2())
        {
            pos = args[1].AsVec2();
        }
        Entity spawned = GameplayUtils::SpawnEntity(*m_Scene, entityName, pos);
        return TScriptValue::Entity(spawned.GetID());
    }

    if (name == "destroy" && args.size() >= 1 && m_Scene != nullptr)
    {
        uint64_t targetId = args[0].IsEntity() ? args[0].AsEntity().entityID : static_cast<uint64_t>(args[0].AsNumber());
        if (targetId != 0)
        {
            Entity ent(targetId, &m_Scene->GetEntityManager());
            GameplayUtils::Destroy(*m_Scene, ent);
            return TScriptValue::Bool(true);
        }
        return TScriptValue::Bool(false);
    }

    if (name == "destroy_self" && m_BoundEntityID != 0 && m_Scene != nullptr)
    {
        Entity ent(m_BoundEntityID, &m_Scene->GetEntityManager());
        GameplayUtils::Destroy(*m_Scene, ent);
        return TScriptValue::Bool(true);
    }

    if (name == "get_component" && args.size() >= 1 && m_Scene != nullptr)
    {
        TEString compName = args[0].ToString();
        uint64_t targetId = (args.size() >= 2 && args[1].IsEntity()) ? args[1].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0)
        {
            if (compName == "TransformComponent" || compName == "transform")
            {
                auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(targetId);
                if (tc)
                    return TScriptValue::Vec2(TEVector2{tc->Transform.Position.x, tc->Transform.Position.y});
            }
            if (compName == "TagComponent" || compName == "tag")
            {
                auto *tagComp = m_Scene->GetEntityManager().GetComponent<TagComponent>(targetId);
                if (tagComp)
                    return TScriptValue::String(tagComp->Tag);
            }
        }
        return TScriptValue::Nil();
    }

    if (name == "add_component" && args.size() >= 1 && m_Scene != nullptr)
    {
        TEString compName = args[0].ToString();
        uint64_t targetId = (args.size() >= 2 && args[1].IsEntity()) ? args[1].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0)
        {
            const auto *meta = ComponentRegistry::Get().GetMetadata(compName);
            if (meta && meta->Factory)
            {
                TComponent *comp = meta->Factory(&m_Scene->GetEntityManager(), targetId);
                return TScriptValue::Bool(comp != nullptr);
            }
        }
        return TScriptValue::Bool(false);
    }

    if (name == "has_component" && args.size() >= 1 && m_Scene != nullptr)
    {
        TEString compName = args[0].ToString();
        uint64_t targetId = (args.size() >= 2 && args[1].IsEntity()) ? args[1].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0)
        {
            if (compName == "TransformComponent" || compName == "transform")
                return TScriptValue::Bool(m_Scene->GetEntityManager().GetComponent<TransformComponent>(targetId) != nullptr);
            if (compName == "TagComponent" || compName == "tag")
                return TScriptValue::Bool(m_Scene->GetEntityManager().GetComponent<TagComponent>(targetId) != nullptr);
            auto allComps = m_Scene->GetEntityManager().GetAllComponents(targetId);
            for (TComponent *comp : allComps)
            {
                if (comp && comp->GetClassName() == compName)
                    return TScriptValue::Bool(true);
            }
        }
        return TScriptValue::Bool(false);
    }

    if (name == "get_parent" && m_Scene != nullptr)
    {
        uint64_t targetId = (args.size() >= 1 && args[0].IsEntity()) ? args[0].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0)
        {
            auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(targetId);
            if (tc && tc->Parent != 0)
                return TScriptValue::Entity(tc->Parent);
        }
        return TScriptValue::Nil();
    }

    if (name == "get_child" && args.size() >= 1 && m_Scene != nullptr)
    {
        TEString childName = args[0].ToString();
        uint64_t targetId = (args.size() >= 2 && args[1].IsEntity()) ? args[1].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0)
        {
            auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(targetId);
            if (tc)
            {
                for (EntityID childID : tc->Children)
                {
                    auto *tagComp = m_Scene->GetEntityManager().GetComponent<TagComponent>(childID);
                    if (tagComp && tagComp->Tag == childName)
                        return TScriptValue::Entity(childID);
                }
            }
        }
        return TScriptValue::Nil();
    }

    if (name == "get_child_count" && m_Scene != nullptr)
    {
        uint64_t targetId = (args.size() >= 1 && args[0].IsEntity()) ? args[0].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0)
        {
            if (auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(targetId))
                return TScriptValue::Number(static_cast<double>(tc->Children.Num()));
        }
        return TScriptValue::Number(0.0);
    }

    if (name == "get_child_at" && args.size() >= 1 && m_Scene != nullptr)
    {
        int idx = static_cast<int>(args[0].AsNumber());
        uint64_t targetId = (args.size() >= 2 && args[1].IsEntity()) ? args[1].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0 && idx >= 0)
        {
            if (auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(targetId))
            {
                if (static_cast<size_t>(idx) < tc->Children.Num())
                    return TScriptValue::Entity(tc->Children[static_cast<size_t>(idx)]);
            }
        }
        return TScriptValue::Nil();
    }

    if (name == "remove_component" && args.size() >= 1 && m_Scene != nullptr)
    {
        TEString compName = args[0].ToString();
        uint64_t targetId = (args.size() >= 2 && args[1].IsEntity()) ? args[1].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0 && compName != "TransformComponent" && compName != "TagComponent")
        {
            auto &em = m_Scene->GetEntityManager();
            auto allComps = em.GetAllComponents(targetId);
            for (TComponent *comp : allComps)
            {
                if (comp && comp->GetClassName() == compName)
                {
                    em.RemoveComponentInstance(targetId, comp);
                    return TScriptValue::Bool(true);
                }
            }
        }
        return TScriptValue::Bool(false);
    }

    if (name == "get_component_prop" && args.size() >= 2 && m_Scene != nullptr)
    {
        TEString compName = args[0].ToString();
        TEString propName = args[1].ToString();
        uint64_t targetId = (args.size() >= 3 && args[2].IsEntity()) ? args[2].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0)
        {
            const auto *meta = ComponentRegistry::Get().GetMetadata(compName);
            if (meta)
            {
                auto allComps = m_Scene->GetEntityManager().GetAllComponents(targetId);
                for (TComponent *comp : allComps)
                {
                    if (comp && comp->GetClassName() == compName)
                    {
                        for (const auto &prop : meta->Properties)
                        {
                            if (prop.Name == propName && prop.SerializeFunc)
                            {
                                TEString raw = prop.SerializeFunc(comp);
                                if (raw == "true")
                                    return TScriptValue::Bool(true);
                                if (raw == "false")
                                    return TScriptValue::Bool(false);
                                // Numeric check (single scalar number)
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
                        }
                    }
                }
            }
        }
        return TScriptValue::Nil();
    }

    if (name == "set_component_prop" && args.size() >= 3 && m_Scene != nullptr)
    {
        TEString compName = args[0].ToString();
        TEString propName = args[1].ToString();
        TEString serializedVal = args[2].ToString();
        uint64_t targetId = (args.size() >= 4 && args[3].IsEntity()) ? args[3].AsEntity().entityID : m_BoundEntityID;
        if (targetId != 0)
        {
            const auto *meta = ComponentRegistry::Get().GetMetadata(compName);
            if (meta)
            {
                auto allComps = m_Scene->GetEntityManager().GetAllComponents(targetId);
                for (TComponent *comp : allComps)
                {
                    if (comp && comp->GetClassName() == compName)
                    {
                        for (const auto &prop : meta->Properties)
                        {
                            if (prop.Name == propName && prop.DeserializeFunc)
                            {
                                prop.DeserializeFunc(comp, serializedVal);
                                return TScriptValue::Bool(true);
                            }
                        }
                    }
                }
            }
        }
        return TScriptValue::Bool(false);
    }

    if (name == "instantiate_subscene" && args.size() >= 1 && m_Scene != nullptr)
    {
        TEString scenePath = args[0].ToString();
        EntityID parentId = (args.size() >= 2 && args[1].IsEntity()) ? args[1].AsEntity().entityID : m_BoundEntityID;
        SceneSerializer ser(TERef<Scene>(m_Scene, [](Scene *) {}));
        TEArray<EntityID> roots;
        TEArray<EntityID> allSpawned;
        if (ser.DeserializeInto(scenePath, parentId, roots, allSpawned) && !roots.IsEmpty())
        {
            for (EntityID sid : allSpawned)
            {
                if (auto *tc = m_Scene->GetEntityManager().GetComponent<TransformComponent>(sid))
                    tc->bIsSubSceneInstance = true;
            }
            return TScriptValue::Entity(roots[0]);
        }
        return TScriptValue::Nil();
    }

    if (name == "broadcast_message" && args.size() >= 1)
    {
        TEString channel = args[0].ToString();
        GameplayMessagePayload payload;
        if (args.size() == 2)
        {
            payload.SetString("value", args[1].ToString());
        }
        else
        {
            for (size_t i = 1; i + 1 < args.size(); i += 2)
            {
                payload.SetString(args[i].ToString(), args[i + 1].ToString());
            }
        }
        GameplayMessageBus::Get().Broadcast(channel, payload);
        return TScriptValue::Bool(true);
    }

    if (name == "get_message_field" && args.size() >= 1)
    {
        TEString channel = args[0].ToString();
        TEString key = (args.size() >= 2) ? args[1].ToString() : TEString("value");
        GameplayMessagePayload payload;
        if (GameplayMessageBus::Get().TryGetLastPayload(channel, payload) && payload.Contains(key))
        {
            return TScriptValue::String(payload.GetString(key));
        }
        return TScriptValue::Nil();
    }

    if (name == "get_message_count" && args.size() >= 1)
    {
        return TScriptValue::Number(
            static_cast<double>(GameplayMessageBus::Get().GetBroadcastCount(args[0].ToString())));
    }

    if (name == "lerp_float" && args.size() >= 3)
    {
        double a = args[0].AsNumber();
        double b = args[1].AsNumber();
        double t = args[2].AsNumber();
        return TScriptValue::Number(a + (b - a) * t);
    }

    if (name == "smoothstep" && args.size() >= 3)
    {
        double e0 = args[0].AsNumber();
        double e1 = args[1].AsNumber();
        double x = args[2].AsNumber();
        double denom = (e1 - e0);
        double t = (denom != 0.0) ? ((x - e0) / denom) : 0.0;
        if (t < 0.0) t = 0.0;
        if (t > 1.0) t = 1.0;
        return TScriptValue::Number(t * t * (3.0 - 2.0 * t));
    }

    // Unified Reflection Casting & Hierarchy Queries
    if (name == "IsA" && args.Num() >= 1)
    {
        return TScriptValue::Bool(IsA(args[0].ToString()));
    }
    if (name == "Cast" && args.Num() >= 2)
    {
        const TScriptValue &val = args[0];
        TEString targetType = args[1].ToString();
        if (targetType.Equals("Int", ESearchCase::IgnoreCase) || targetType.Equals("int32", ESearchCase::IgnoreCase))
            return TScriptValue::Number(static_cast<double>(static_cast<int32_t>(val.AsNumber())));
        if (targetType.Equals("Float", ESearchCase::IgnoreCase) || targetType.Equals("Double", ESearchCase::IgnoreCase))
            return TScriptValue::Number(val.AsNumber());
        if (targetType.Equals("Bool", ESearchCase::IgnoreCase))
            return TScriptValue::Bool(val.IsTruthy());
        if (targetType.Equals("String", ESearchCase::IgnoreCase))
            return TScriptValue::String(val.ToString());
        if (const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(targetType))
        {
            if (val.IsString())
            {
                int64_t enumVal = 0;
                if (en->FindValueByName(val.AsString(), enumVal))
                    return TScriptValue::Number(static_cast<double>(enumVal));
            }
            return TScriptValue::Number(val.AsNumber());
        }
        return IsA(targetType) ? val : TScriptValue::Nil();
    }

    // Fallback to Global Reflected Functions
    const auto *fn = TEReflectionRegistry::Get().FindFunction(name);
    if (fn && fn->IsValid())
    {
        return (*fn)(args);
    }
    return TScriptValue::Nil();
}

TScriptValue TScriptInterpreter::GetProperty(const ExprNode &target, const TEString &field)
{
    // Special case: target is transform (e.g. transform.position)
    if (target && target->type == ASTNodeType::Variable)
    {
        TEString varName = StaticCastRef<VariableNode>(target)->name;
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
                        if (field == "x") return TScriptValue::Number(tc->Transform.Position.x);
                        if (field == "y") return TScriptValue::Number(tc->Transform.Position.y);
                        if (field == "z") return TScriptValue::Number(tc->Transform.Position.z);
                    }
                    else if (parentProp->field == "scale")
                    {
                        if (field == "x") return TScriptValue::Number(tc->Transform.Scale.Scale.x);
                        if (field == "y") return TScriptValue::Number(tc->Transform.Scale.Scale.y);
                        if (field == "z") return TScriptValue::Number(tc->Transform.Scale.Scale.z);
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
                        if (op == "=") tc->Transform.Position.x = rhs;
                        else if (op == "+=") tc->Transform.Position.x += rhs;
                        else if (op == "-=") tc->Transform.Position.x -= rhs;
                        else if (op == "*=") tc->Transform.Position.x *= rhs;
                        else if (op == "/=") tc->Transform.Position.x /= (rhs != 0.0f ? rhs : 1.0f);
                    }
                    else if (field == "y")
                    {
                        if (op == "=") tc->Transform.Position.y = rhs;
                        else if (op == "+=") tc->Transform.Position.y += rhs;
                        else if (op == "-=") tc->Transform.Position.y -= rhs;
                        else if (op == "*=") tc->Transform.Position.y *= rhs;
                        else if (op == "/=") tc->Transform.Position.y /= (rhs != 0.0f ? rhs : 1.0f);
                    }
                    else if (field == "z")
                    {
                        if (op == "=") tc->Transform.Position.z = rhs;
                        else if (op == "+=") tc->Transform.Position.z += rhs;
                        else if (op == "-=") tc->Transform.Position.z -= rhs;
                    }
                    return;
                }
                if (tc && propAccess->field == "scale")
                {
                    float rhs = static_cast<float>(val.AsNumber());
                    if (field == "x")
                    {
                        if (op == "=") tc->Transform.Scale.Scale.x = rhs;
                        else if (op == "+=") tc->Transform.Scale.Scale.x += rhs;
                    }
                    else if (field == "y")
                    {
                        if (op == "=") tc->Transform.Scale.Scale.y = rhs;
                        else if (op == "+=") tc->Transform.Scale.Scale.y += rhs;
                    }
                    return;
                }
            }
        }
    }

    // Special case 2: transform.position = {10, 20} (target is Variable: transform)
    if (target && target->type == ASTNodeType::Variable)
    {
        TEString varName = StaticCastRef<VariableNode>(target)->name;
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

        auto evtIt = m_EventMap.find(call->name);
        if (evtIt != m_EventMap.end() && evtIt->second && evtIt->second->body)
        {
            const auto *fn = evtIt->second;
            for (size_t pi = 0; pi < fn->params.size() && pi < args.size(); ++pi)
            {
                m_Globals[fn->params[pi].name] = args[pi];
            }
            ExecBlock(*fn->body);
            return TScriptValue::Nil();
        }
        return CallBuiltin(call->name, args);
    }
    default:
        break;
    }
    return TScriptValue::Nil();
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
    case ASTNodeType::While:
    {
        auto whileNode = StaticCastRef<WhileNode>(node);
        while (EvalExpr(whileNode->condition).IsTruthy())
        {
            if (whileNode->body)
                ExecBlock(*whileNode->body);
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
            if (forNode->step)
                ExecStmt(forNode->step);
        }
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
    }
}

// ── Math & System Built-ins ──────────────────────────────────────────────────
namespace {
    static double ScriptMin(double a, double b) { return Min(a, b); }
    static double ScriptMax(double a, double b) { return Max(a, b); }
    static double ScriptAbs(double x) { return Abs(x); }
    static double ScriptSqrt(double x) { return Sqrt(x); }
    static double ScriptLerp(double a, double b, double t) { return a + (b - a) * t; }
}

TE_FUNCTION("min", &ScriptMin)
TE_FUNCTION("max", &ScriptMax)
TE_FUNCTION("abs", &ScriptAbs)
TE_FUNCTION("sqrt", &ScriptSqrt)
TE_FUNCTION("lerp", &ScriptLerp)

// ── Variadic Logging Built-ins ────────────────────────────────────────────────
TE_FUNCTION("TELog.Info", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString msg;
    for (size_t i = 0; i < args.size(); ++i) { msg += args[i].ToString() + (i + 1 < args.size() ? " " : ""); }
    TE_CORE_INFO("[TScript] {0}", msg);
    return TScriptValue::Nil();
});
TE_FUNCTION("TE_CORE_INFO", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString msg;
    for (size_t i = 0; i < args.size(); ++i) { msg += args[i].ToString() + (i + 1 < args.size() ? " " : ""); }
    TE_CORE_INFO("[TScript] {0}", msg);
    return TScriptValue::Nil();
});
TE_FUNCTION("TE_CLIENT_LOG", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString msg;
    for (size_t i = 0; i < args.size(); ++i) { msg += args[i].ToString() + (i + 1 < args.size() ? " " : ""); }
    TE_CORE_INFO("[TScript] {0}", msg);
    return TScriptValue::Nil();
});
TE_FUNCTION("print", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString msg;
    for (size_t i = 0; i < args.size(); ++i) { msg += args[i].ToString() + (i + 1 < args.size() ? " " : ""); }
    TE_CORE_INFO("[TScript] {0}", msg);
    return TScriptValue::Nil();
});
TE_FUNCTION("TELog.Warn", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString msg;
    for (size_t i = 0; i < args.size(); ++i) { msg += args[i].ToString() + (i + 1 < args.size() ? " " : ""); }
    TE_CORE_WARN("[TScript] {0}", msg);
    return TScriptValue::Nil();
});
TE_FUNCTION("TE_CORE_WARN", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString msg;
    for (size_t i = 0; i < args.size(); ++i) { msg += args[i].ToString() + (i + 1 < args.size() ? " " : ""); }
    TE_CORE_WARN("[TScript] {0}", msg);
    return TScriptValue::Nil();
});
TE_FUNCTION("TELog.Error", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString msg;
    for (size_t i = 0; i < args.size(); ++i) { msg += args[i].ToString() + (i + 1 < args.size() ? " " : ""); }
    TE_CORE_ERROR("[TScript] {0}", msg);
    return TScriptValue::Nil();
});
TE_FUNCTION("TE_CORE_ERROR", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString msg;
    for (size_t i = 0; i < args.size(); ++i) { msg += args[i].ToString() + (i + 1 < args.size() ? " " : ""); }
    TE_CORE_ERROR("[TScript] {0}", msg);
    return TScriptValue::Nil();
});

// ── GameplayUtils Built-ins ──────────────────────────────────────────────────
TE_FUNCTION("quit_game", [](const TEArray<TScriptValue> &) -> TScriptValue {
    GameplayUtils::QuitGame();
    return TScriptValue::Nil();
});

TE_FUNCTION("raycast", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 4)
    {
        TEVector2 start(static_cast<float>(args[0].AsNumber()), static_cast<float>(args[1].AsNumber()));
        TEVector2 end(static_cast<float>(args[2].AsNumber()), static_cast<float>(args[3].AsNumber()));
        auto hit = GameplayUtils::SweepLine(start, end);
        return TScriptValue::Bool(hit.Hit);
    }
    if (args.size() >= 2 && args[0].IsVec2() && args[1].IsVec2())
    {
        auto hit = GameplayUtils::SweepLine(args[0].AsVec2(), args[1].AsVec2());
        return TScriptValue::Bool(hit.Hit);
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("sweep_line", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 4)
    {
        TEVector2 start(static_cast<float>(args[0].AsNumber()), static_cast<float>(args[1].AsNumber()));
        TEVector2 end(static_cast<float>(args[2].AsNumber()), static_cast<float>(args[3].AsNumber()));
        auto hit = GameplayUtils::SweepLine(start, end);
        return TScriptValue::Bool(hit.Hit);
    }
    if (args.size() >= 2 && args[0].IsVec2() && args[1].IsVec2())
    {
        auto hit = GameplayUtils::SweepLine(args[0].AsVec2(), args[1].AsVec2());
        return TScriptValue::Bool(hit.Hit);
    }
    return TScriptValue::Bool(false);
});

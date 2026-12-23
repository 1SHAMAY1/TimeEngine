#pragma once
#include "Editor/History/IEditorCommand.hpp"
#include "Scene.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"

class TE_API EntityHierarchyCommand : public IEditorCommand
{
public:
    enum class ActionType
    {
        Create,
        Delete
    };

    EntityHierarchyCommand(ActionType action, TERef<Scene> scene, EntityID entityID, const TEString &name = "Entity",
                           const TETransform &transform = TETransform())
        : m_Action(action), m_Scene(scene), m_EntityID(entityID), m_Name(name), m_Transform(transform)
    {
    }

    void Execute() override
    {
        if (!m_Scene)
            return;

        if (m_Action == ActionType::Create)
        {
            Entity e = m_Scene->CreateEntity(m_Name);
            m_EntityID = e.GetID();
            auto *tc = e.GetComponent<TransformComponent>();
            if (tc)
                tc->Transform = m_Transform;
        }
        else if (m_Action == ActionType::Delete)
        {
            Entity e(m_EntityID, &m_Scene->GetEntityManager());
            if (e.IsValid())
            {
                auto *tag = e.GetComponent<TagComponent>();
                if (tag)
                    m_Name = tag->Tag;
                auto *tc = e.GetComponent<TransformComponent>();
                if (tc)
                    m_Transform = tc->Transform;

                m_Scene->DestroyEntity(e);
            }
        }

        m_Scene->MarkDirty(true);
    }

    void Undo() override
    {
        if (!m_Scene)
            return;

        if (m_Action == ActionType::Create)
        {
            Entity e(m_EntityID, &m_Scene->GetEntityManager());
            if (e.IsValid())
            {
                m_Scene->DestroyEntity(e);
            }
        }
        else if (m_Action == ActionType::Delete)
        {
            Entity e = m_Scene->CreateEntity(m_Name);
            m_EntityID = e.GetID();
            auto *tc = e.GetComponent<TransformComponent>();
            if (tc)
                tc->Transform = m_Transform;
        }

        m_Scene->MarkDirty(true);
    }

    void Redo() override { Execute(); }

    TEString GetDescription() const override
    {
        if (m_Action == ActionType::Create)
            return "Create Entity '" + m_Name + "'";
        else
            return "Delete Entity '" + m_Name + "'";
    }

    EntityID GetEntityID() const { return m_EntityID; }

private:
    ActionType m_Action = ActionType::Create;
    TERef<Scene> m_Scene;
    EntityID m_EntityID = 0;
    TEString m_Name;
    TETransform m_Transform;
};

#pragma once
#include "Editor/History/IEditorCommand.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "EngineTypes/TEFunction.hpp"

class TE_API CreateEntityCommand : public IEditorCommand
{
public:
    CreateEntityCommand(TERef<Scene> scene, const TEString &name = "Entity",
                        TEFunction<void(EntityID, EntityManager *)> initCallback = nullptr)
        : m_Scene(scene), m_Name(name), m_InitCallback(initCallback)
    {
    }

    void Execute() override
    {
        if (!m_Scene)
            return;

        if (!m_EntitySnapshot.IsEmpty())
        {
            Entity e = SceneSerializer::DeserializeEntityFromString(m_Scene.get(), m_EntitySnapshot, m_CreatedEntityID);
            if (e.IsValid())
            {
                m_CreatedEntityID = e.GetID();
                m_Scene->MarkDirty(true);
                return;
            }
        }

        Entity e = m_Scene->CreateEntity(m_Name);
        m_CreatedEntityID = e.GetID();

        if (m_InitCallback)
        {
            m_InitCallback(m_CreatedEntityID, &m_Scene->GetEntityManager());
        }

        SceneSerializer::SerializeEntityToString(m_Scene.get(), e, m_EntitySnapshot);
        m_Scene->MarkDirty(true);
    }

    void Undo() override
    {
        if (!m_Scene || m_CreatedEntityID == 0)
            return;

        EntityManager &em = m_Scene->GetEntityManager();
        Entity e(m_CreatedEntityID, &em);
        if (e.IsValid())
        {
            SceneSerializer::SerializeEntityToString(m_Scene.get(), e, m_EntitySnapshot);
            m_Scene->DestroyEntity(e);
            m_Scene->MarkDirty(true);
        }
    }

    void Redo() override
    {
        Execute();
    }

    TEString GetDescription() const override
    {
        return "Create Entity: " + m_Name;
    }

    EntityID GetCreatedEntityID() const { return m_CreatedEntityID; }

private:
    TERef<Scene> m_Scene;
    TEString m_Name;
    EntityID m_CreatedEntityID = 0;
    TEString m_EntitySnapshot;
    TEFunction<void(EntityID, EntityManager *)> m_InitCallback = nullptr;
};

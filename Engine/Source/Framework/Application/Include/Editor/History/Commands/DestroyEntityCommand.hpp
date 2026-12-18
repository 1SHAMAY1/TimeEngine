#pragma once
#include "Editor/History/IEditorCommand.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"

class TE_API DestroyEntityCommand : public IEditorCommand
{
public:
    DestroyEntityCommand(TERef<Scene> scene, Entity entity)
        : m_Scene(scene)
    {
        if (scene && entity.IsValid())
        {
            m_EntityID = entity.GetID();
            auto *tag = entity.GetComponent<TagComponent>();
            m_EntityName = tag ? tag->Tag : "Entity";
            SceneSerializer::SerializeEntityToString(scene.get(), entity, m_EntitySnapshot);
        }
    }

    void Execute() override
    {
        if (!m_Scene || m_EntityID == 0)
            return;

        EntityManager &em = m_Scene->GetEntityManager();
        Entity e(m_EntityID, &em);
        if (e.IsValid())
        {
            SceneSerializer::SerializeEntityToString(m_Scene.get(), e, m_EntitySnapshot);
            m_Scene->DestroyEntity(e);
            m_Scene->MarkDirty(true);
        }
    }

    void Undo() override
    {
        if (!m_Scene || m_EntitySnapshot.IsEmpty())
            return;

        Entity e = SceneSerializer::DeserializeEntityFromString(m_Scene.get(), m_EntitySnapshot, m_EntityID);
        if (e.IsValid())
        {
            m_EntityID = e.GetID();
            m_Scene->MarkDirty(true);
        }
    }

    void Redo() override
    {
        Execute();
    }

    TEString GetDescription() const override
    {
        return "Delete Entity: " + m_EntityName;
    }

    EntityID GetEntityID() const { return m_EntityID; }

private:
    TERef<Scene> m_Scene;
    EntityID m_EntityID = 0;
    TEString m_EntityName;
    TEString m_EntitySnapshot;
};

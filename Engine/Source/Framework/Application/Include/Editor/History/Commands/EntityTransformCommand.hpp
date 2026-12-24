#pragma once
#include "Editor/History/IEditorCommand.hpp"
#include "Scene.hpp"
#include "TransformComponent.hpp"

class TE_API EntityTransformCommand : public IEditorCommand
{
public:
    EntityTransformCommand(EntityID entityID, TERef<Scene> scene, const TETransform &oldTransform,
                           const TETransform &newTransform)
        : m_EntityID(entityID), m_Scene(scene), m_OldTransform(oldTransform), m_NewTransform(newTransform)
    {
    }

    void Execute() override
    {
        if (!m_Scene)
            return;

        EntityManager &em = m_Scene->GetEntityManager();
        Entity e(m_EntityID, &em);
        if (e.IsValid())
        {
            auto *transform = e.GetComponent<TransformComponent>();
            if (transform)
            {
                transform->Transform = m_NewTransform;
                m_Scene->MarkDirty(true);
            }
        }
    }

    void Undo() override
    {
        if (!m_Scene)
            return;

        EntityManager &em = m_Scene->GetEntityManager();
        Entity e(m_EntityID, &em);
        if (e.IsValid())
        {
            auto *transform = e.GetComponent<TransformComponent>();
            if (transform)
            {
                transform->Transform = m_OldTransform;
                m_Scene->MarkDirty(true);
            }
        }
    }

    TEString GetDescription() const override
    {
        return "Transform Entity #" + TEString::FromInt(static_cast<int>(m_EntityID));
    }

    bool CanMergeWith(const IEditorCommand *other) const override
    {
        const auto *otherCmd = dynamic_cast<const EntityTransformCommand *>(other);
        if (!otherCmd)
            return false;
        return (m_EntityID == otherCmd->m_EntityID && m_Scene == otherCmd->m_Scene);
    }

    void MergeWith(const IEditorCommand *other) override
    {
        const auto *otherCmd = dynamic_cast<const EntityTransformCommand *>(other);
        if (otherCmd)
        {
            m_NewTransform = otherCmd->m_NewTransform;
        }
    }

private:
    EntityID m_EntityID = 0;
    TERef<Scene> m_Scene;
    TETransform m_OldTransform;
    TETransform m_NewTransform;
};

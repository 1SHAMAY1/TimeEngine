#pragma once
#include "PreRequisites.h"
#include "MathUtils.hpp"
#include "EntityManager.hpp"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

TE_CLASS(Component, Internal, DisplayName = "Transform Component")
class TransformComponent
{
public:
    GENERATED_BODY(TransformComponent)

    TE_PROPERTY(DisplayName = "Transform")
    TETransform Transform;

    TE_PROPERTY(DisplayName = "Parent")
    EntityID Parent = NullEntity;
    EntityID FirstChild = NullEntity;
    EntityID NextSibling = NullEntity;
    EntityID PrevSibling = NullEntity;
    bool bIsSubSceneInstance = false; // Transient: skipped when saving parent scene

    TransformComponent() = default;
    TransformComponent(const TEVector &position) { Transform.Position = position; }

    bool HasChildren() const { return FirstChild != NullEntity; }

    TE_FUNCTION()
    TEVector GetPosition() const { return Transform.Position; }

    TE_FUNCTION()
    void SetPosition(float32 x, float32 y, float32 z) { Transform.Position = TEVector(x, y, z); }

    TE_FUNCTION()
    TEVector GetRotationDeg() const { return Transform.Rotation.ToVec3(); }

    TE_FUNCTION()
    void SetRotationDeg(float32 pitch, float32 yaw, float32 roll)
    {
        Transform.Rotation = TERotator(pitch, yaw, roll);
    }

    TE_FUNCTION()
    TEVector GetScale() const { return Transform.Scale.Scale; }

    TE_FUNCTION()
    void SetScale(float32 x, float32 y, float32 z) { Transform.Scale.Scale = TEVector(x, y, z); }
};

struct WorldTransformComponent
{
    TEMatrix4 WorldMatrix = TEMatrix4(1.0f);
    uint32 DirtyVersion = 0;
};

inline void TETransformHierarchyUnlinkChild(EntityManager &em, EntityID childID)
{
    auto *childTC = em.GetComponent<TransformComponent>(childID);
    if (!childTC)
        return;

    const EntityID parentID = childTC->Parent;
    const EntityID prevID = childTC->PrevSibling;
    const EntityID nextID = childTC->NextSibling;

    if (prevID != NullEntity)
    {
        if (auto *prevTC = em.GetComponent<TransformComponent>(prevID))
            prevTC->NextSibling = nextID;
    }
    else if (parentID != NullEntity)
    {
        if (auto *parentTC = em.GetComponent<TransformComponent>(parentID))
        {
            if (parentTC->FirstChild == childID)
                parentTC->FirstChild = nextID;
        }
    }

    if (nextID != NullEntity)
    {
        if (auto *nextTC = em.GetComponent<TransformComponent>(nextID))
            nextTC->PrevSibling = prevID;
    }

    childTC->Parent = NullEntity;
    childTC->PrevSibling = NullEntity;
    childTC->NextSibling = NullEntity;
}

inline void TETransformHierarchyLinkChild(EntityManager &em, EntityID parentID, EntityID childID)
{
    if (childID == NullEntity || childID == parentID)
        return;

    TETransformHierarchyUnlinkChild(em, childID);

    auto *childTC = em.GetComponent<TransformComponent>(childID);
    if (!childTC)
        return;

    childTC->Parent = parentID;
    if (parentID == NullEntity)
        return;

    auto *parentTC = em.GetComponent<TransformComponent>(parentID);
    if (!parentTC)
        return;

    if (parentTC->FirstChild == NullEntity)
    {
        parentTC->FirstChild = childID;
        return;
    }

    EntityID tailID = parentTC->FirstChild;
    while (tailID != NullEntity)
    {
        auto *tailTC = em.GetComponent<TransformComponent>(tailID);
        if (!tailTC || tailTC->NextSibling == NullEntity)
        {
            if (tailTC)
            {
                tailTC->NextSibling = childID;
                childTC->PrevSibling = tailID;
            }
            break;
        }
        tailID = tailTC->NextSibling;
    }
}

template <typename Fn> inline void TETransformHierarchyForEachChild(EntityManager &em, EntityID parentID, Fn &&fn)
{
    auto *parentTC = em.GetComponent<TransformComponent>(parentID);
    if (!parentTC)
        return;
    EntityID cur = parentTC->FirstChild;
    while (cur != NullEntity)
    {
        EntityID next = NullEntity;
        if (auto *curTC = em.GetComponent<TransformComponent>(cur))
            next = curTC->NextSibling;
        fn(cur);
        cur = next;
    }
}

inline void TETransformHierarchyCollectChildren(EntityManager &em, EntityID parentID, TEArray<EntityID> &outChildren)
{
    outChildren.Clear();
    TETransformHierarchyForEachChild(em, parentID, [&](EntityID childID) { outChildren.Add(childID); });
}

inline void TETransformHierarchyReorderChild(EntityManager &em, EntityID parentID, EntityID childID, size_t newIndex)
{
    if (parentID == NullEntity || childID == NullEntity)
        return;

    TEArray<EntityID> siblings;
    TETransformHierarchyCollectChildren(em, parentID, siblings);

    int32 currentIdx = -1;
    for (size_t i = 0; i < siblings.Num(); ++i)
    {
        if (siblings[i] == childID)
        {
            currentIdx = TECast<int32>(i);
            break;
        }
    }
    if (currentIdx < 0)
        return;

    siblings.RemoveAt(TECast<size_t>(currentIdx));
    if (newIndex >= siblings.Num())
        siblings.Add(childID);
    else
        siblings.Insert(newIndex, childID);

    auto *parentTC = em.GetComponent<TransformComponent>(parentID);
    if (!parentTC)
        return;
    parentTC->FirstChild = siblings.IsEmpty() ? NullEntity : siblings[0];

    for (size_t i = 0; i < siblings.Num(); ++i)
    {
        if (auto *tc = em.GetComponent<TransformComponent>(siblings[i]))
        {
            tc->Parent = parentID;
            tc->PrevSibling = (i > 0) ? siblings[i - 1] : NullEntity;
            tc->NextSibling = (i + 1 < siblings.Num()) ? siblings[i + 1] : NullEntity;
        }
    }
}

inline void TETransformHierarchyPropagateWorldTransforms(EntityManager &em)
{
    TEArray<EntityID> roots;
    em.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (auto *tc = em.GetComponent<TransformComponent>(id))
            {
                if (tc->Parent == NullEntity || !em.IsValid(tc->Parent))
                    roots.Add(id);
            }
        });

    struct StackItem
    {
        EntityID ID;
        TEMatrix4 ParentWorld;
    };
    TEArray<StackItem> stack;
    stack.Reserve(roots.Num());
    for (size_t i = 0; i < roots.Num(); ++i)
        stack.Add({roots[i], TEMatrix4(1.0f)});

    while (!stack.IsEmpty())
    {
        StackItem item = stack[stack.Num() - 1];
        stack.PopBack();

        auto *tc = em.GetComponent<TransformComponent>(item.ID);
        if (!tc)
            continue;

        TEMatrix4 worldMat = item.ParentWorld * tc->Transform.GetMatrix();
        if (auto *wt = em.GetComponent<WorldTransformComponent>(item.ID))
        {
            wt->WorldMatrix = worldMat;
            ++wt->DirtyVersion;
        }

        EntityID child = tc->FirstChild;
        while (child != NullEntity)
        {
            EntityID next = NullEntity;
            if (auto *childTC = em.GetComponent<TransformComponent>(child))
                next = childTC->NextSibling;
            if (em.IsValid(child))
                stack.Add({child, worldMat});
            child = next;
        }
    }
}

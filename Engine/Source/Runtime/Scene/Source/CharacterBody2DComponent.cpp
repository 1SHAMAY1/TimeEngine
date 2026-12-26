#include "PreRequisites.h"
#include "CharacterBody2DComponent.hpp"
#include "BoxColliderComponent.hpp"
#include "PhysicsWorld.hpp"
#include "TransformComponent.hpp"

void CharacterBody2DComponent::Tick(float deltaTime)
{
    if (Gravity != 0.0f && !m_IsOnFloor)
    {
        Velocity.y -= Gravity * deltaTime;
    }
}

void CharacterBody2DComponent::MoveAndSlide(float dt, PhysicsWorld *physicsWorld, EntityManager *em, EntityID ownerID)
{
    if (!em || !em->IsValid(ownerID) || dt <= 0.0f)
        return;
    auto *transform = em->GetComponent<TransformComponent>(ownerID);
    if (!transform)
        return;

    m_IsOnFloor = false;
    m_IsOnWall = false;
    m_IsOnCeiling = false;
    m_FloorNormal = {0.0f, 1.0f};

    TEVector2 halfExtents = {0.5f, 0.5f};
    if (auto *box = em->GetComponent<BoxColliderComponent>(ownerID))
    {
        halfExtents = {box->Size.x * 0.5f, box->Size.y * 0.5f};
    }

    const float maxSlopeCos = Cos(MaxSlopeAngle * 0.0174532925f);
    const float skinWidth = 0.01f;
    const int maxBounces = 4;
    const uint64_t selfID = static_cast<uint64_t>(ownerID);

    TEVector2 position = {transform->Transform.Position.x, transform->Transform.Position.y};
    TEVector2 remainingMove = Velocity * dt;

    for (int bounce = 0; bounce < maxBounces; ++bounce)
    {
        const float moveLen = TEVector2::Length(remainingMove);
        if (moveLen < 0.0001f)
            break;

        const TEVector2 target = position + remainingMove;

        if (!physicsWorld)
        {
            position = target;
            break;
        }

        const auto allHits = physicsWorld->MultiSweepBox(position, target, halfExtents, 0.0f);
        bool foundHit = false;
        TESpatialHitResult bestHit;
        bestHit.Fraction = 2.0f;

        for (size_t i = 0; i < allHits.Num(); ++i)
        {
            const auto &hit = allHits[i];
            if (!hit.Hit)
                continue;
            if (hit.EntityID == selfID)
                continue;
            if (hit.Fraction < bestHit.Fraction)
            {
                bestHit = hit;
                foundHit = true;
            }
        }

        if (!foundHit)
        {
            position = target;
            break;
        }

        // Advance up to the contact point minus a small skin width
        const float travel = Max(0.0f, bestHit.Fraction - (skinWidth / moveLen));
        position += remainingMove * travel;

        const TEVector2 normal = bestHit.Normal;
        const float upDot = normal.y; // Assuming +Y up

        if (upDot >= maxSlopeCos)
        {
            m_IsOnFloor = true;
            m_FloorNormal = normal;
        }
        else if (upDot <= -maxSlopeCos)
        {
            m_IsOnCeiling = true;
        }
        else
        {
            m_IsOnWall = true;
        }

        // Project remaining displacement and velocity onto the slide plane
        const TEVector2 leftover = remainingMove * (1.0f - bestHit.Fraction);
        const float leftoverDot = leftover.x * normal.x + leftover.y * normal.y;
        remainingMove = leftover - normal * leftoverDot;

        const float velDot = Velocity.x * normal.x + Velocity.y * normal.y;
        if (velDot < 0.0f)
        {
            Velocity -= normal * velDot;
        }
    }

    transform->Transform.Position.x = position.x;
    transform->Transform.Position.y = position.y;
}

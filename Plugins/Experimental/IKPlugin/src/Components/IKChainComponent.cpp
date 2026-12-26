#include "IKChainComponent.hpp"
#include "../Solvers/TwoBoneIKSolver2D.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"

void IKChain2DComponent::OnUpdate(float dt, EntityManager *em, EntityID ownerID)
{
    (void)dt;
    if (!Enabled || Weight <= 0.0f || !em || !em->IsValid(ownerID))
        return;

    TEVector2 rootPos(0.0f, 0.0f);
    if (auto *tc = em->GetComponent<TransformComponent>(ownerID))
    {
        rootPos = TEVector2(tc->Transform.Position.x, tc->Transform.Position.y);
    }

    TEVector2 targetPos(m_TargetPosition.x, m_TargetPosition.y);
    TEVector2 midPos;
    float angleA, angleB;

    float lengthA = 50.0f;
    float lengthB = 50.0f;

    TwoBoneIKSolver2D::Solve(rootPos, lengthA, lengthB, targetPos, BendPositive, midPos, angleA, angleB);
}

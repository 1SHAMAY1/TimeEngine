#pragma once

#include "../Solvers/IIKSolver.hpp"
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "IK Chain 2D", Category = "2D Rendering", IconKey = "SkeletalTools/IKConstraintIcon")
class IKChain2DComponent
{
public:
    GENERATED_BODY(IKChain2DComponent)

    TE_PROPERTY(DisplayName = "Enabled")
    bool Enabled = true;
    TE_PROPERTY(DisplayName = "Weight")
    float Weight = 1.0f;
    TE_PROPERTY(DisplayName = "Root Bone")
    TEString RootBoneName = "thigh_r";
    TE_PROPERTY(DisplayName = "Mid Bone")
    TEString MidBoneName = "calf_r";
    TE_PROPERTY(DisplayName = "Tip Bone")
    TEString TipBoneName = "foot_r";
    TE_PROPERTY(DisplayName = "Bend Positive")
    bool BendPositive = true;

    IKChain2DComponent() = default;
    ~IKChain2DComponent() = default;

    void OnUpdate(float dt, EntityManager *em = nullptr, EntityID ownerID = NullEntity);

    IKSolverType SolverType = IKSolverType::TwoBone2D;

    void SetTargetPosition(const TEVector2 &pos) { m_TargetPosition = pos; }
    TEVector2 GetTargetPosition() const { return m_TargetPosition; }

private:
    TEVector2 m_TargetPosition = TEVector2(0.0f, 0.0f);
};

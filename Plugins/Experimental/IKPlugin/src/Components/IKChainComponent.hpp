#pragma once

#include "../Solvers/IIKSolver.hpp"
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "IK Chain 2D")
class IKChain2DComponent : public TComponent
{
public:
    GENERATED_BODY(IKChain2DComponent)

    TE_PROPERTY(bool, Enabled, "Enabled", true)
    TE_PROPERTY(float, Weight, "Weight", 1.0f)
    TE_PROPERTY(TEString, RootBoneName, "Root Bone", "thigh_r")
    TE_PROPERTY(TEString, MidBoneName, "Mid Bone", "calf_r")
    TE_PROPERTY(TEString, TipBoneName, "Tip Bone", "foot_r")
    TE_PROPERTY(bool, BendPositive, "Bend Positive", true)

    IKChain2DComponent() = default;
    virtual ~IKChain2DComponent() override = default;

    virtual TEString GetClassName() const override { return StaticClassName; }

    void OnUpdate(float dt);

    IKSolverType SolverType = IKSolverType::TwoBone2D;

    void SetTargetPosition(const TEVector2 &pos) { m_TargetPosition = pos; }
    TEVector2 GetTargetPosition() const { return m_TargetPosition; }

private:
    TEVector2 m_TargetPosition = TEVector2(0.0f, 0.0f);
};



#pragma once

#include "../Solvers/IIKSolver.hpp"
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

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

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(IKChain2DComponent, "IK Chain 2D")
TE_REGISTER_PROPERTY(IKChain2DComponent, bool, Enabled, "Enabled")
TE_REGISTER_PROPERTY(IKChain2DComponent, float, Weight, "Weight")
TE_REGISTER_PROPERTY(IKChain2DComponent, TEString, RootBoneName, "Root Bone")
TE_REGISTER_PROPERTY(IKChain2DComponent, TEString, MidBoneName, "Mid Bone")
TE_REGISTER_PROPERTY(IKChain2DComponent, TEString, TipBoneName, "Tip Bone")
TE_REGISTER_PROPERTY(IKChain2DComponent, bool, BendPositive, "Bend Positive")
#endif

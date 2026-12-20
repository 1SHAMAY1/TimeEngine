#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "SkeletalMesh2DComponent.hpp"
#include "MathUtils.hpp"

class BoneSocket2DComponent : public TComponent
{
public:
    GENERATED_BODY(BoneSocket2DComponent)

    TE_PROPERTY(TEString, TargetBoneName, "Target Bone", "hand_r")
    TE_PROPERTY(TEVector, LocalOffset, "Local Offset", TEVector(0.0f, 0.0f, 0.0f))
    TE_PROPERTY(float, RotationOffset, "Rotation Offset", 0.0f)
    TE_PROPERTY(bool, InheritScale, "Inherit Scale", true)

    BoneSocket2DComponent() = default;
    virtual ~BoneSocket2DComponent() = default;

    void OnUpdate(float dt);

    void SetTargetSkeletalComponent(SkeletalMesh2DComponent *skeletalComp) { m_TargetSkeletalComp = skeletalComp; }
    SkeletalMesh2DComponent *GetTargetSkeletalComponent() const { return m_TargetSkeletalComp; }

private:
    SkeletalMesh2DComponent *m_TargetSkeletalComp = nullptr;
};

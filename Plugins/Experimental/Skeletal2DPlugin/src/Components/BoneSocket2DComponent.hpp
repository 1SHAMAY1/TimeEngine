#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "SkeletalMesh2DComponent.hpp"
#include "MathUtils.hpp"

class BoneSocket2DComponent
{
public:
    GENERATED_BODY(BoneSocket2DComponent)

    TE_PROPERTY(DisplayName = "Target Bone")
    TEString TargetBoneName = "hand_r";
    TE_PROPERTY(DisplayName = "Local Offset")
    TEVector LocalOffset = TEVector(0.0f, 0.0f, 0.0f);
    TE_PROPERTY(DisplayName = "Rotation Offset")
    float RotationOffset = 0.0f;
    TE_PROPERTY(DisplayName = "Inherit Scale")
    bool InheritScale = true;

    BoneSocket2DComponent() = default;
    ~BoneSocket2DComponent() = default;

    void OnUpdate(float dt, EntityManager *em = nullptr, EntityID ownerID = NullEntity);

    void SetTargetSkeletalComponent(SkeletalMesh2DComponent *skeletalComp) { m_TargetSkeletalComp = skeletalComp; }
    SkeletalMesh2DComponent *GetTargetSkeletalComponent() const { return m_TargetSkeletalComp; }

private:
    SkeletalMesh2DComponent *m_TargetSkeletalComp = nullptr;
};

#pragma once

#include "AssetWorld.hpp"
#include "ComponentRegistry.hpp"
#include "GameplayUtils.hpp"

enum class MotionMatchingDimensionMode : uint8_t
{
    Sprite2D = 0,
    Skeletal2D = 1,
    Skeletal3D = 2
};

struct UnifiedPoseFeature
{
    TEVector3 Velocity = {0.0f, 0.0f, 0.0f};
    float AngularVelocity = 0.0f;
    TEVector3 TrajectoryFuture02s = {0.0f, 0.0f, 0.0f};
    TEVector3 TrajectoryFuture04s = {0.0f, 0.0f, 0.0f};
    TEVector3 TrajectoryFuture08s = {0.0f, 0.0f, 0.0f};
    float Phase = 0.0f;
};

TE_CLASS(Component, DisplayName = "Motion Matching Component")
class MotionMatchingComponent
{
public:
    GENERATED_BODY(MotionMatchingComponent)

    TE_PROPERTY(DisplayName = "Animation Database")
    AssetHandle AnimationDatabase = 0;
    TE_PROPERTY(DisplayName = "Blend Time")
    float BlendTime = 0.1f;

    MotionMatchingDimensionMode DimensionMode = MotionMatchingDimensionMode::Sprite2D;

    void OnUpdate(float dt);
    UnifiedPoseFeature BuildQueryFeature();
    int FindBestPoseIndex(const UnifiedPoseFeature &query);
};

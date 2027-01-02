#pragma once

#include "../Assets/SkeletalDataAsset.hpp"
#include "../Core/SkeletalPoseEvaluator.hpp"
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

class SkeletalMesh2DComponent
{
public:
    GENERATED_BODY(SkeletalMesh2DComponent)

    TE_PROPERTY(DisplayName = "Playing")
    bool Playing = true;
    TE_PROPERTY(DisplayName = "Loop")
    bool Loop = true;
    TE_PROPERTY(DisplayName = "Time Scale")
    float TimeScale = 1.0f;
    TE_PROPERTY(DisplayName = "Default Animation")
    TEString DefaultAnimation = "idle";
    TE_PROPERTY(DisplayName = "Skin")
    TEString ActiveSkin = "default";
    TE_PROPERTY(DisplayName = "Tint Color")
    TEColor TintColor = TEColor::White();
    TE_PROPERTY(DisplayName = "Show Bone Gizmos")
    bool ShowBoneGizmos = false;

    SkeletalMesh2DComponent();
    ~SkeletalMesh2DComponent() = default;

    void OnCreate();
    void OnUpdate(float dt);
    void OnRender(class Renderer2D *renderer, const TEMatrix4 &transform, void *userPayload = nullptr);

    // Skeletal Asset Binding
    void SetSkeletalAsset(TERef<SkeletalDataAsset> asset);
    TERef<SkeletalDataAsset> GetSkeletalAsset() const { return m_SkeletalAsset; }

    // Playback Controls
    void PlayAnimation(const TEString &name, bool loop = true, float crossfade = 0.2f, int track = 0);
    void Pause() { Playing = false; }
    void Resume() { Playing = true; }
    void Stop();

    // Bone Transform Queries
    bool GetBoneWorldTransform(const TEString &boneName, TEMatrix4 &outTransform) const;
    bool GetBoneWorldPosition(const TEString &boneName, TEVector2 &outPos) const;

    SkeletalPoseEvaluator &GetEvaluator() { return m_Evaluator; }
    const SkeletalPoseEvaluator &GetEvaluator() const { return m_Evaluator; }

private:
    TERef<SkeletalDataAsset> m_SkeletalAsset = nullptr;
    SkeletalPoseEvaluator m_Evaluator;
    TEMatrix4 m_CachedWorldTransform = TEMatrix4(1.0f);
};

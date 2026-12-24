#pragma once

#include "AnimationTrack.hpp"
#include "BoneHierarchy.hpp"
#include "IKConstraint.hpp"
#include "SkinTable.hpp"

class SkeletalPoseEvaluator
{
public:
    SkeletalPoseEvaluator();
    ~SkeletalPoseEvaluator() = default;

    void SetHierarchy(const BoneHierarchy &hierarchy);
    BoneHierarchy &GetHierarchy() { return m_Hierarchy; }
    const BoneHierarchy &GetHierarchy() const { return m_Hierarchy; }

    void SetSkinData(const SkinData &skinData);
    SkinData &GetSkinData() { return m_ActiveSkin; }
    const SkinData &GetSkinData() const { return m_ActiveSkin; }

    void SetIKConstraints(const TEArray<IKConstraint> &constraints);
    const TEArray<IKConstraint> &GetIKConstraints() const { return m_IKConstraints; }

    // Track Management
    void SetAnimation(int trackIndex, TERef<AnimationClip> clip, bool loop, float crossfadeDuration = 0.2f);
    void AddAnimation(int trackIndex, TERef<AnimationClip> clip, bool loop, float delay = 0.0f);
    void ClearTrack(int trackIndex);
    void ClearTracks();

    TrackEntry *GetTrack(int trackIndex);
    void SetTimeScale(float scale) { m_GlobalTimeScale = scale; }
    float GetTimeScale() const { return m_GlobalTimeScale; }

    // Update and Evaluation
    void Update(float dt, const TEMatrix4 &rootTransform);
    void EvaluateAtTime(TERef<AnimationClip> clip, float time, const TEMatrix4 &rootTransform);

    // Bone Transform Queries
    bool GetBoneWorldTransform(const TEString &boneName, TEMatrix4 &outMatrix) const;
    bool GetBoneWorldPosition(const TEString &boneName, TEVector2 &outPosition) const;

    // Skinning / Mesh Deform
    void EvaluateDeformedMeshes();

    // Event Dispatch
    using EventCallback = TEFunction<void(const EventKeyframe &)>;
    void SetEventCallback(EventCallback callback) { m_EventCallback = callback; }

private:
    void UpdateTracks(float dt);
    void EvaluateBonePoses();
    void SolveIKConstraints(const TEMatrix4 &rootTransform, TERef<AnimationClip> activeClip, float evalTime);

private:
    BoneHierarchy m_Hierarchy;
    SkinData m_ActiveSkin;
    TEArray<IKConstraint> m_IKConstraints;
    TEMap<int, TrackEntry> m_Tracks;
    float m_GlobalTimeScale = 1.0f;
    EventCallback m_EventCallback = nullptr;
};

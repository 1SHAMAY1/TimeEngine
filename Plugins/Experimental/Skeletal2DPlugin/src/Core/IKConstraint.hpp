#pragma once

#include "BoneHierarchy.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

struct IKConstraint
{
    TEString Name = "ik_constraint";
    TEArray<int> ChainBoneIndices; // Ordered root -> tip (supports 1-bone aim, 2-bone limb, or N-bone FABRIK)
    int TargetBoneIndex = -1;      // Optional target bone; if -1, uses TargetPosition
    TEVector2 TargetPosition = TEVector2(0.0f, 0.0f);
    float Mix = 1.0f;         // 0.0 = pure FK, 1.0 = pure IK
    int BendDirection = 1;    // +1 or -1 pole hint for 2-bone chains
    int MaxIterations = 12;   // FABRIK iterations
    float Tolerance = 0.5f;   // Stop threshold in pixels
    bool Enabled = true;
};

struct BoneSocketDef
{
    TEString Name = "socket";
    int BoneIndex = 0;
    TEVector2 LocalOffset = TEVector2(0.0f, 0.0f);
    float LocalRotation = 0.0f; // Radians
};

class IKConstraintSolver
{
public:
    static float WrapAngle(float angle)
    {
        constexpr float PI = 3.14159265358979323846f;
        constexpr float TWO_PI = PI * 2.0f;
        while (angle > PI)
            angle -= TWO_PI;
        while (angle < -PI)
            angle += TWO_PI;
        return angle;
    }

    static float LerpAngle(float a, float b, float t)
    {
        return a + WrapAngle(b - a) * t;
    }

    static TEVector2 GetBoneWorldPos(const BoneNode &bone)
    {
        return TEVector2(bone.WorldMatrix[3][0], bone.WorldMatrix[3][1]);
    }

    static float GetBoneWorldAngle(const BoneNode &bone)
    {
        return Atan2(bone.WorldMatrix[0][1], bone.WorldMatrix[0][0]);
    }

    static TEVector2 GetTargetWorldPosition(const BoneHierarchy &hierarchy, const IKConstraint &constraint)
    {
        if (constraint.TargetBoneIndex >= 0)
        {
            const BoneNode *targetBone = hierarchy.GetBone(constraint.TargetBoneIndex);
            if (targetBone)
                return GetBoneWorldPos(*targetBone);
        }
        return constraint.TargetPosition;
    }

    /// Solves any-bone IK (1-bone aim, 2-bone bend-hinted FABRIK, or N-bone FABRIK)
    /// and blends the resulting local rotations with the existing FK pose by `mix`.
    static void SolveConstraint(BoneHierarchy &hierarchy, const IKConstraint &constraint,
                                const TEMatrix4 &rootTransform, float mixOverride = -1.0f)
    {
        if (!constraint.Enabled || constraint.ChainBoneIndices.Num() == 0)
            return;

        float mix = (mixOverride >= 0.0f) ? Clamp(mixOverride, 0.0f, 1.0f) : Clamp(constraint.Mix, 0.0f, 1.0f);
        if (mix <= 0.0001f)
            return;

        TEVector2 target = GetTargetWorldPosition(hierarchy, constraint);
        int chainCount = TECast<int>(constraint.ChainBoneIndices.Num());

        // Validate indices
        for (int i = 0; i < chainCount; ++i)
        {
            if (!hierarchy.GetBone(constraint.ChainBoneIndices[i]))
                return;
        }

        // 1-bone Aim IK
        if (chainCount == 1)
        {
            int idx = constraint.ChainBoneIndices[0];
            BoneNode *bone = hierarchy.GetBone(idx);
            if (!bone)
                return;

            TEVector2 origin = GetBoneWorldPos(*bone);
            TEVector2 dir = target - origin;
            if (Hypot(dir.x, dir.y) < 1e-4f)
                return;

            float desiredWorldAngle = Atan2(dir.y, dir.x);
            float parentWorldAngle = 0.0f;
            if (bone->ParentIndex >= 0)
            {
                const BoneNode *parent = hierarchy.GetBone(bone->ParentIndex);
                if (parent)
                    parentWorldAngle = GetBoneWorldAngle(*parent);
            }

            float targetLocalRot = WrapAngle(desiredWorldAngle - parentWorldAngle);
            bone->LocalPose.Rotation = LerpAngle(bone->LocalPose.Rotation, targetLocalRot, mix);
            hierarchy.UpdateWorldMatrices(rootTransform);
            return;
        }

        // Save original FK local rotations for smooth FK/IK mix blending
        TEArray<float> fkLocalRots;
        fkLocalRots.Reserve(chainCount);

        // Build joint positions (chainCount + 1 points: each bone start + tip of last bone)
        TEArray<TEVector2> joints;
        TEArray<float> lengths;
        joints.Reserve(chainCount + 1);
        lengths.Reserve(chainCount);

        float totalLength = 0.0f;
        for (int i = 0; i < chainCount; ++i)
        {
            const BoneNode *bone = hierarchy.GetBone(constraint.ChainBoneIndices[i]);
            fkLocalRots.Add(bone->LocalPose.Rotation);
            TEVector2 pos = GetBoneWorldPos(*bone);
            joints.Add(pos);

            float len = Max(1.0f, bone->Length);
            if (i + 1 < chainCount)
            {
                const BoneNode *nextBone = hierarchy.GetBone(constraint.ChainBoneIndices[i + 1]);
                if (nextBone)
                {
                    TEVector2 nextPos = GetBoneWorldPos(*nextBone);
                    float dist = Hypot(nextPos.x - pos.x, nextPos.y - pos.y);
                    if (dist > 1.0f)
                        len = dist;
                }
            }
            lengths.Add(len);
            totalLength += len;
        }

        // Tip of the final bone
        const BoneNode *lastBone = hierarchy.GetBone(constraint.ChainBoneIndices[chainCount - 1]);
        float lastAngle = GetBoneWorldAngle(*lastBone);
        TEVector2 tipPos = joints[chainCount - 1] + TEVector2(Cos(lastAngle), Sin(lastAngle)) * lengths[chainCount - 1];
        joints.Add(tipPos);

        TEVector2 rootPos = joints[0];
        float distToTarget = Hypot(target.x - rootPos.x, target.y - rootPos.y);

        // Apply subtle bend hint for 2-bone chains so knees/elbows consistently pick BendDirection
        if (chainCount == 2 && distToTarget < totalLength * 0.999f && distToTarget > 1e-4f)
        {
            TEVector2 dir = (target - rootPos) / distToTarget;
            TEVector2 perp(-dir.y, dir.x);
            float l0 = lengths[0];
            float l1 = lengths[1];
            float cosAngle = Clamp((l0 * l0 + distToTarget * distToTarget - l1 * l1) / (2.0f * l0 * distToTarget), -1.0f, 1.0f);
            float sinAngle = Sqrt(Max(0.0f, 1.0f - cosAngle * cosAngle));
            float sign = (constraint.BendDirection >= 0) ? 1.0f : -1.0f;
            joints[1] = rootPos + dir * (l0 * cosAngle) + perp * (l0 * sinAngle * sign);
            joints[2] = target;
        }
        else if (distToTarget >= totalLength)
        {
            // Target out of reach: stretch straight toward target
            TEVector2 dir = (distToTarget > 1e-4f) ? (target - rootPos) / distToTarget : TEVector2(1.0f, 0.0f);
            for (int i = 0; i < chainCount; ++i)
            {
                joints[i + 1] = joints[i] + dir * lengths[i];
            }
        }
        else
        {
            // General N-bone FABRIK solver
            int iterations = Clamp(constraint.MaxIterations, 1, 64);
            float tol = Max(0.01f, constraint.Tolerance);

            for (int iter = 0; iter < iterations; ++iter)
            {
                if (Hypot(joints[chainCount].x - target.x, joints[chainCount].y - target.y) <= tol)
                    break;

                // Forward reaching (tip -> root)
                joints[chainCount] = target;
                for (int i = chainCount - 1; i >= 0; --i)
                {
                    TEVector2 d = joints[i] - joints[i + 1];
                    float r = Hypot(d.x, d.y);
                    float lambda = (r > 1e-5f) ? (lengths[i] / r) : 0.0f;
                    joints[i] = joints[i + 1] * (1.0f - lambda) + joints[i] * lambda;
                }

                // Backward reaching (root -> tip)
                joints[0] = rootPos;
                for (int i = 0; i < chainCount; ++i)
                {
                    TEVector2 d = joints[i + 1] - joints[i];
                    float r = Hypot(d.x, d.y);
                    float lambda = (r > 1e-5f) ? (lengths[i] / r) : 0.0f;
                    joints[i + 1] = joints[i] * (1.0f - lambda) + joints[i + 1] * lambda;
                }
            }
        }

        // Convert solved joint positions back into local rotations and blend with FK by `mix`
        for (int i = 0; i < chainCount; ++i)
        {
            int boneIdx = constraint.ChainBoneIndices[i];
            BoneNode *bone = hierarchy.GetBone(boneIdx);
            if (!bone)
                continue;

            TEVector2 segDir = joints[i + 1] - joints[i];
            if (Hypot(segDir.x, segDir.y) < 1e-4f)
                continue;

            float desiredWorldAngle = Atan2(segDir.y, segDir.x);
            float parentWorldAngle = 0.0f;
            if (bone->ParentIndex >= 0)
            {
                const BoneNode *parent = hierarchy.GetBone(bone->ParentIndex);
                if (parent)
                    parentWorldAngle = GetBoneWorldAngle(*parent);
            }

            float solvedLocalRot = WrapAngle(desiredWorldAngle - parentWorldAngle);
            bone->LocalPose.Rotation = LerpAngle(fkLocalRots[i], solvedLocalRot, mix);
            hierarchy.UpdateWorldMatrices(rootTransform);
        }
    }
};

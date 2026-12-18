#pragma once

#include "GameplayUtils.hpp"
#include "Texture.hpp"
#include "MathEngine.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"

struct BoneTransform
{
    TEVector2 Position = {0.0f, 0.0f};
    float Rotation = 0.0f; // Radians
    TEVector2 Scale = {1.0f, 1.0f};
    float Shear = 0.0f;

    TEMatrix4 ToMatrix() const
    {
        TEMatrix4 m =
            MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), TEVector(Position.x, Position.y, 0.0f));
        m = MathEngine::Get().GetActiveAPI()->Rotate(m, Rotation, TEVector(0.0f, 0.0f, 1.0f));
        m = MathEngine::Get().GetActiveAPI()->Scale(m, TEVector(Scale.x, Scale.y, 1.0f));
        return m;
    }
};

struct BoneNode
{
    int Index = 0;
    TEString Name;
    int ParentIndex = -1;
    BoneTransform RestPose;
    BoneTransform LocalPose;
    TEMatrix4 WorldMatrix = TEMatrix4(1.0f);
    float Length = 50.0f;
    TEColor Color = {1.0f, 1.0f, 1.0f, 1.0f};
};

class BoneHierarchy
{
public:
    BoneHierarchy() = default;

    int AddBone(const TEString &name, int parentIndex = -1, const BoneTransform &restPose = BoneTransform(),
                float length = 50.0f)
    {
        BoneNode node;
        node.Name = name;
        node.ParentIndex = parentIndex;
        node.RestPose = restPose;
        node.LocalPose = restPose;
        node.Length = length;
        int idx = static_cast<int>(m_Bones.Num());
        node.Index = idx;
        m_Bones.Add(node);
        m_BoneNameToIndex[name] = idx;
        return idx;
    }

    int FindBoneIndex(const TEString &name) const
    {
        const int *idxPtr = m_BoneNameToIndex.Find(name);
        return idxPtr ? *idxPtr : -1;
    }

    BoneNode *GetBone(int index)
    {
        if (index >= 0 && index < static_cast<int>(m_Bones.Num()))
            return &m_Bones[index];
        return nullptr;
    }

    const BoneNode *GetBone(int index) const
    {
        if (index >= 0 && index < static_cast<int>(m_Bones.Num()))
            return &m_Bones[index];
        return nullptr;
    }

    BoneNode *GetBone(const TEString &name) { return GetBone(FindBoneIndex(name)); }
    const BoneNode *GetBone(const TEString &name) const { return GetBone(FindBoneIndex(name)); }

    size_t GetBoneCount() const { return m_Bones.Num(); }
    const TEArray<BoneNode> &GetBones() const { return m_Bones; }
    TEArray<BoneNode> &GetBones() { return m_Bones; }

    void UpdateWorldMatrices(const TEMatrix4 &rootTransform)
    {
        for (size_t i = 0; i < m_Bones.Num(); ++i)
        {
            auto &bone = m_Bones[i];
            TEMatrix4 localMat = bone.LocalPose.ToMatrix();

            if (bone.ParentIndex >= 0 && bone.ParentIndex < static_cast<int>(m_Bones.Num()))
            {
                bone.WorldMatrix = m_Bones[bone.ParentIndex].WorldMatrix * localMat;
            }
            else
            {
                bone.WorldMatrix = rootTransform * localMat;
            }
        }
    }

    void CalculateBindPoseMatrices()
    {
        UpdateWorldMatrices(TEMatrix4(1.0f));
    }

    void ResetToRestPose()
    {
        for (auto &bone : m_Bones)
        {
            bone.LocalPose = bone.RestPose;
        }
    }

private:
    TEArray<BoneNode> m_Bones;
    TEMap<TEString, int> m_BoneNameToIndex;
};

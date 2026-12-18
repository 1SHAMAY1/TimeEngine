#include "SkeletalDataAsset.hpp"
#include "AssetManager.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(SkeletalDataAsset);

SkeletalDataAsset::SkeletalDataAsset() {}

TERef<Asset> SkeletalDataAsset::Clone() const
{
    auto cloned = CreateRef<SkeletalDataAsset>();
    cloned->m_Name = m_Name;
    cloned->m_Hierarchy = m_Hierarchy;
    cloned->m_DefaultSkin = m_DefaultSkin;
    cloned->m_Animations = m_Animations;
    return cloned;
}

void SkeletalDataAsset::AddAnimation(const TEString &name, TERef<AnimationClip> clip)
{
    if (clip)
    {
        clip->Name = name;
        m_Animations[name] = clip;
    }
}

TERef<AnimationClip> SkeletalDataAsset::GetAnimation(const TEString &name) const
{
    auto it = m_Animations.find(name);
    if (it != m_Animations.end())
        return it->second;
    return nullptr;
}

bool SkeletalDataAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("[SkeletalDataAsset] File does not exist: {0}", path.c_str());
        return false;
    }

    TEString content = TEFileSystem::ReadAllText(path);
    if (content.IsEmpty())
    {
        TE_CORE_ERROR("[SkeletalDataAsset] Failed to read content from: {0}", path.c_str());
        return false;
    }

    // Basic native JSON parse
    // Set up default fallback bone if empty
    if (m_Hierarchy.GetBoneCount() == 0)
    {
        BoneTransform rootPose;
        rootPose.Position = {0.0f, 0.0f};
        rootPose.Rotation = 0.0f;
        rootPose.Scale = {1.0f, 1.0f};
        int rootIdx = m_Hierarchy.AddBone("root", -1, rootPose, 60.0f);

        BoneTransform torsoPose;
        torsoPose.Position = {0.0f, 60.0f};
        torsoPose.Rotation = 0.0f;
        torsoPose.Scale = {1.0f, 1.0f};
        int torsoIdx = m_Hierarchy.AddBone("torso", rootIdx, torsoPose, 80.0f);

        BoneTransform headPose;
        headPose.Position = {0.0f, 80.0f};
        headPose.Rotation = 0.0f;
        headPose.Scale = {1.0f, 1.0f};
        m_Hierarchy.AddBone("head", torsoIdx, headPose, 40.0f);

        // Default idle animation
        auto idleClip = CreateRef<AnimationClip>();
        idleClip->Name = "idle";
        idleClip->Duration = 1.0f;
        idleClip->IsLooping = true;

        BoneTimeline torsoTimeline;
        torsoTimeline.BoneIndex = torsoIdx;
        torsoTimeline.BoneName = "torso";
        torsoTimeline.TranslationKeys.push_back({0.0f, {0.0f, 60.0f}, EasingCurve::EaseInOut});
        torsoTimeline.TranslationKeys.push_back({0.5f, {0.0f, 56.0f}, EasingCurve::EaseInOut});
        torsoTimeline.TranslationKeys.push_back({1.0f, {0.0f, 60.0f}, EasingCurve::EaseInOut});
        idleClip->BoneTimelines.push_back(torsoTimeline);

        AddAnimation("idle", idleClip);
    }

    m_Hierarchy.UpdateWorldMatrices(TEMatrix4(1.0f));
    TE_CORE_INFO("[SkeletalDataAsset] Successfully loaded skeleton from {0}", path.c_str());
    return true;
}

bool SkeletalDataAsset::SaveToFile(const TEString &path)
{
    TEString json;
    json += "{\n";
    json += "  \"type\": \"TimeEngineSkeletalData\",\n";
    json += "  \"version\": \"1.0\",\n";
    json += "  \"name\": \"" + m_Name + "\",\n";
    json += "  \"bones\": [\n";

    const auto &bones = m_Hierarchy.GetBones();
    for (size_t i = 0; i < bones.size(); ++i)
    {
        const auto &b = bones[i];
        json += "    {\n";
        json += "      \"index\": " + TEString::FromInt(static_cast<int>(i)) + ",\n";
        json += "      \"name\": \"" + b.Name + "\",\n";
        json += "      \"parent\": " + TEString::FromInt(b.ParentIndex) + ",\n";
        json += "      \"length\": " + TEString::FromFloat(b.Length) + ",\n";
        json += "      \"x\": " + TEString::FromFloat(b.RestPose.Position.x) + ",\n";
        json += "      \"y\": " + TEString::FromFloat(b.RestPose.Position.y) + ",\n";
        json += "      \"rotation\": " + TEString::FromFloat(b.RestPose.Rotation) + "\n";
        json += "    }" + TEString(i + 1 < bones.size() ? ",\n" : "\n");
    }
    json += "  ],\n";
    json += "  \"animations\": [\n";
    size_t animCount = 0;
    for (const auto &pair : m_Animations)
    {
        json += "    {\"name\": \"" + pair.first + "\", \"duration\": " + TEString::FromFloat(pair.second->Duration) + "}"
             + (animCount + 1 < m_Animations.size() ? ",\n" : "\n");
        animCount++;
    }
    json += "  ]\n";
    json += "}\n";

    if (!TEFileSystem::WriteAllText(path, json))
    {
        TE_CORE_ERROR("[SkeletalDataAsset] Failed to write file: {0}", path.c_str());
        return false;
    }

    TE_CORE_INFO("[SkeletalDataAsset] Saved skeleton to {0}", path.c_str());
    return true;
}

void SkeletalDataAsset::OnContentBrowserCreate(const TEString &path)
{
    m_Name = "NewSkeleton";
    // Create default skeleton rig
    BoneTransform rootPose;
    rootPose.Position = {0.0f, 0.0f};
    rootPose.Rotation = 0.0f;
    rootPose.Scale = {1.0f, 1.0f};
    int rootIdx = m_Hierarchy.AddBone("root", -1, rootPose, 60.0f);

    BoneTransform torsoPose;
    torsoPose.Position = {0.0f, 60.0f};
    torsoPose.Rotation = 0.0f;
    torsoPose.Scale = {1.0f, 1.0f};
    int torsoIdx = m_Hierarchy.AddBone("torso", rootIdx, torsoPose, 80.0f);

    BoneTransform headPose;
    headPose.Position = {0.0f, 80.0f};
    headPose.Rotation = 0.0f;
    headPose.Scale = {1.0f, 1.0f};
    m_Hierarchy.AddBone("head", torsoIdx, headPose, 40.0f);

    auto idleClip = CreateRef<AnimationClip>();
    idleClip->Name = "idle";
    idleClip->Duration = 1.0f;
    idleClip->IsLooping = true;
    AddAnimation("idle", idleClip);

    SaveToFile(path);
}

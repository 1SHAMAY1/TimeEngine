#include "SkeletalTimelinePanel.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorMode.hpp"
#include "EditorUtils.hpp"
#include "SkeletalAnimationEditorMode.hpp"
#include "SkeletalGizmoHelper.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

SkeletalAssetEditor::SkeletalAssetEditor() {}

TEString SkeletalAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return SkeletalDataAsset::BuildDefaultTemplateJson(name);
}

void SkeletalAssetEditor::DrawEditor(EditorTab &tab)
{
    auto asset = DynamicCastRef<SkeletalDataAsset>(tab.LoadedAsset);
    bool needsSync = false;
    if (!asset)
    {
        asset = CreateRef<SkeletalDataAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
        {
            asset->LoadFromFile(tab.AssetPath);
        }
        else
        {
            // Seed a default in-memory rig (e.g. when launched from Asset Editor Test Studio)
            asset->SetName(tab.AssetPath.GetStem().IsEmpty() ? "SampleSkeleton" : tab.AssetPath.GetStem());
            BoneTransform rootPose;
            rootPose.Position = {0.0f, -50.0f};
            int rootIdx = asset->GetHierarchy().AddBone("root", -1, rootPose, 50.0f);
            BoneTransform torsoPose;
            torsoPose.Position = {0.0f, 50.0f};
            asset->GetHierarchy().AddBone("torso", rootIdx, torsoPose, 60.0f);
            asset->GetHierarchy().CalculateBindPoseMatrices();

            auto idleClip = CreateRef<AnimationClip>();
            idleClip->Name = "idle";
            idleClip->Duration = 1.0f;
            idleClip->IsLooping = true;
            asset->AddAnimation("idle", idleClip);
        }
        tab.LoadedAsset = asset;
        m_ActiveAsset = asset;
        needsSync = true;
    }
    else if (m_ActiveAsset != asset)
    {
        m_ActiveAsset = asset;
        needsSync = true;
    }

    if (needsSync && m_ActiveAsset)
    {
        m_Evaluator.SetHierarchy(m_ActiveAsset->GetHierarchy());
        m_Evaluator.SetSkinData(m_ActiveAsset->GetDefaultSkin());
        m_Evaluator.SetIKConstraints(m_ActiveAsset->GetIKConstraints());
        if (!m_ActiveAsset->GetAnimation(m_SelectedAnimation) && !m_ActiveAsset->GetAnimations().IsEmpty())
            m_SelectedAnimation = m_ActiveAsset->GetAnimations().begin()->first;
        m_Evaluator.EvaluateAtTime(m_ActiveAsset->GetAnimation(m_SelectedAnimation), m_CurrentTime, TEMatrix4(1.0f));
    }

    TimeGUI::TextColored(TEVector4(0.3f, 0.85f, 0.95f, 1.0f), "Skeletal Rig Asset: %s", tab.AssetPath.c_str());
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Open in Skeletal Rig Studio##OpenStudio", SkeletalIcons::SetupMode))
    {
        SkeletalAnimationEditorMode::QueueOpenAssetPath(tab.AssetPath);
        EditorModeRegistry::SetActiveMode("Skeletal Rig");
    }
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save Asset##SkelSave", SkeletalIcons::Save))
    {
        if (m_ActiveAsset && m_ActiveAsset->SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::Separator();

    // Asset summary stats
    if (m_ActiveAsset)
    {
        TimeGUI::Text("Bones: %d  |  IK Chains: %d  |  Sockets: %d  |  Slots: %d  |  Clips: %d",
                      TECast<int>(m_ActiveAsset->GetHierarchy().GetBoneCount()),
                      TECast<int>(m_ActiveAsset->GetIKConstraints().Num()),
                      TECast<int>(m_ActiveAsset->GetSockets().Num()),
                      TECast<int>(m_ActiveAsset->GetDefaultSkin().Slots.size()),
                      TECast<int>(m_ActiveAsset->GetAnimations().size()));
        TimeGUI::Separator();
    }

    // Playback Controls
    bool toggleClicked = m_IsPlaying ? EditorUtils::WarningIconButton("Pause##SkelPlay", SkeletalIcons::Pause)
                                     : EditorUtils::SuccessIconButton("Play##SkelPlay", SkeletalIcons::Play);
    if (toggleClicked)
    {
        m_IsPlaying = !m_IsPlaying;
        if (m_IsPlaying && m_ActiveAsset)
        {
            auto clip = m_ActiveAsset->GetAnimation(m_SelectedAnimation);
            if (clip)
                m_Evaluator.SetAnimation(0, clip, true, 0.15f);
        }
        else
        {
            m_Evaluator.ClearTrack(0);
        }
    }

    TimeGUI::SameLine();
    if (EditorUtils::DangerIconButton("Stop##SkelStop", SkeletalIcons::Stop))
    {
        m_IsPlaying = false;
        m_CurrentTime = 0.0f;
        m_Evaluator.ClearTracks();
        if (m_ActiveAsset)
            m_Evaluator.EvaluateAtTime(m_ActiveAsset->GetAnimation(m_SelectedAnimation), 0.0f, TEMatrix4(1.0f));
    }

    TimeGUI::SameLine();
    float timeScale = m_Evaluator.GetTimeScale();
    TimeGUI::SetNextItemWidth(100);
    if (TimeGUI::SliderFloat("Speed##SkelSpeed", &timeScale, 0.1f, 3.0f, "%.1fx"))
        m_Evaluator.SetTimeScale(timeScale);

    // Animation Selector & Exact Time Scrubber
    if (m_ActiveAsset)
    {
        const auto &anims = m_ActiveAsset->GetAnimations();
        if (TimeGUI::BeginCombo("Animation##SkelAnim", m_SelectedAnimation.c_str()))
        {
            for (const auto &pair : anims)
            {
                bool isSelected = (m_SelectedAnimation == pair.first);
                if (TimeGUI::Selectable(pair.first.c_str(), isSelected))
                {
                    m_SelectedAnimation = pair.first;
                    m_CurrentTime = 0.0f;
                    if (m_IsPlaying)
                        m_Evaluator.SetAnimation(0, pair.second, true, 0.15f);
                    else
                        m_Evaluator.EvaluateAtTime(pair.second, 0.0f, TEMatrix4(1.0f));
                }
            }
            TimeGUI::EndCombo();
        }

        auto clip = m_ActiveAsset->GetAnimation(m_SelectedAnimation);
        float duration = clip ? Max(0.1f, clip->Duration) : 1.0f;
        TrackEntry *track = m_Evaluator.GetTrack(0);
        if (track && m_IsPlaying)
            m_CurrentTime = track->TrackTime;

        if (TimeGUI::SliderFloat("Time (s)##SkelTime", &m_CurrentTime, 0.0f, duration, "%.2f s"))
        {
            m_IsPlaying = false;
            m_Evaluator.ClearTracks();
            m_Evaluator.EvaluateAtTime(clip, m_CurrentTime, TEMatrix4(1.0f));
        }
    }

    TimeGUI::Separator();
    TimeGUI::Text("Bone Hierarchy (%d bones):", TECast<int>(m_Evaluator.GetHierarchy().GetBoneCount()));

    TimeGUI::BeginChild("BoneHierarchyTree", TEVector2(0, 180), true);
    const auto &bones = m_Evaluator.GetHierarchy().GetBones();
    for (size_t i = 0; i < bones.Num(); ++i)
    {
        const auto &bone = bones[i];
        bool isSelected = (m_SelectedBoneIndex == TECast<int>(i));
        TEString lbl = bone.Name + " (Parent: " + (bone.ParentIndex >= 0 ? TEString::FromInt(bone.ParentIndex) : "None") + ")";
        if (TimeGUI::Selectable(lbl.c_str(), isSelected))
            m_SelectedBoneIndex = TECast<int>(i);
    }
    TimeGUI::EndChild();

    if (m_SelectedBoneIndex >= 0 && m_SelectedBoneIndex < TECast<int>(bones.Num()))
    {
        const auto &bone = bones[m_SelectedBoneIndex];
        TimeGUI::Text("Selected Bone: %s (Parent: %d)", bone.Name.c_str(), bone.ParentIndex);
        TimeGUI::Text("Length: %.1f px", bone.Length);
        TimeGUI::Text("Rest Pose: (%.1f, %.1f) Rot: %.2f rad  Scale: (%.2f, %.2f)",
                      bone.RestPose.Position.x, bone.RestPose.Position.y, bone.RestPose.Rotation,
                      bone.RestPose.Scale.x, bone.RestPose.Scale.y);
    }
}

void SkeletalAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Skeletal2DPlugin/PluginIcon", min, max);
}

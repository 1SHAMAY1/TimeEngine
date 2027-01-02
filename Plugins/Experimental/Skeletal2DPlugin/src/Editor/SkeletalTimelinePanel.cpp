#include "PreRequisites.h"
#include "SkeletalTimelinePanel.hpp"
#include "../Assets/SkeletalDataAsset.hpp"
#include "../Core/SkeletalPoseEvaluator.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Input.hpp"
#include "MathUtils.hpp"
#include "SkeletalAnimationEditorMode.hpp"
#include "SkeletalGizmoHelper.hpp"
#include "Texture.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

static constexpr float SKEL_PREVIEW_RAD2DEG = 180.0f / 3.14159265358979323846f;

struct SkeletalTabState
{
    TERef<SkeletalDataAsset> ActiveAsset = nullptr;
    SkeletalPoseEvaluator Evaluator;
    int SelectedBoneIndex = -1;
    float CurrentTime = 0.0f;
    bool IsPlaying = false;
    TEString SelectedAnimation = "idle";
    TEVector2 PreviewPan = TEVector2(0.0f, 0.0f);
    float PreviewZoom = 1.0f;
    TEMap<TEString, TERef<Texture>> TextureCache;
};

static TEMap<TEString, TERef<SkeletalTabState>> &GetSkeletalTabStates()
{
    static TEMap<TEString, TERef<SkeletalTabState>> s_States;
    return s_States;
}

static SkeletalTabState &GetOrCreateSkeletalTabState(const TEString &assetPath)
{
    TEMap<TEString, TERef<SkeletalTabState>> &map = GetSkeletalTabStates();
    if (TERef<SkeletalTabState> *found = map.Find(assetPath); found && *found)
        return **found;
    TERef<SkeletalTabState> st = CreateRef<SkeletalTabState>();
    map[assetPath] = st;
    return *st;
}

static void SkelDrawPreviewViewport(SkeletalTabState &st, float width, float height)
{
    TimeGUI::BeginPanel("##SkelPreviewViewport", TEVector2(width, height), true);

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    TimeGUI::InvisibleButton("##SkelPreviewCanvas", TEVector2(Max(1.0f, avail.x), Max(1.0f, avail.y)));
    TEVector4 rect = TimeGUI::GetItemRect();
    TEVector2 origin(rect.x, rect.y);
    TEVector2 size(Max(1.0f, rect.z), Max(1.0f, rect.w));
    TEVector2 center = origin + size * 0.5f;
    TEVector2 mousePos = TimeGUI::GetMousePos();
    bool hovered = TimeGUI::IsItemHovered();

    if (hovered)
    {
        float wheel = TimeGUI::GetMouseWheel();
        if (wheel != 0.0f)
        {
            float factor = (wheel > 0.0f) ? 1.12f : (1.0f / 1.12f);
            st.PreviewZoom = Clamp(st.PreviewZoom * factor, 0.25f, 4.0f);
        }
        if (TimeGUI::IsMouseDown(1) || TimeGUI::IsMouseDown(2))
        {
            TEVector2 delta = TimeGUI::GetMouseDelta();
            st.PreviewPan.x += delta.x / st.PreviewZoom;
            st.PreviewPan.y += delta.y / st.PreviewZoom;
        }
    }
    if (hovered && (Input::IsKeyPressed(Key::F) || Input::IsKeyPressed(Key::Home)))
    {
        st.PreviewPan = TEVector2(0.0f, 0.0f);
        st.PreviewZoom = 1.0f;
    }

    auto ToScreen = [&](const TEVector2 &worldPos) -> TEVector2
    { return center + (worldPos + st.PreviewPan) * st.PreviewZoom; };
    auto ToWorld = [&](const TEVector2 &screenPos) -> TEVector2
    { return (screenPos - center) / st.PreviewZoom - st.PreviewPan; };

    TimeGUIDrawList dl = TimeGUI::GetDrawList();
    dl.PushClipRect(origin, origin + size);

    dl.AddRectFilled(origin, origin + size, TEColor::FromRGBA8(13, 19, 32, 255));
    float gridStep = 40.0f * st.PreviewZoom;
    if (gridStep >= 10.0f)
    {
        TEVector2 originScr = ToScreen(TEVector2(0.0f, 0.0f));
        for (float x = fmodf(originScr.x - origin.x, gridStep); x < size.x; x += gridStep)
            dl.AddLine(TEVector2(origin.x + x, origin.y), TEVector2(origin.x + x, origin.y + size.y),
                       TEColor::FromRGBA8(255, 255, 255, 16), 1.0f);
        for (float y = fmodf(originScr.y - origin.y, gridStep); y < size.y; y += gridStep)
            dl.AddLine(TEVector2(origin.x, origin.y + y), TEVector2(origin.x + size.x, origin.y + y),
                       TEColor::FromRGBA8(255, 255, 255, 16), 1.0f);
    }

    TEVector2 orgScr = ToScreen(TEVector2(0.0f, 0.0f));
    dl.AddLine(TEVector2(origin.x, orgScr.y), TEVector2(origin.x + size.x, orgScr.y),
               TEColor::FromRGBA8(239, 68, 68, 120), 1.2f);
    dl.AddLine(TEVector2(orgScr.x, origin.y), TEVector2(orgScr.x, origin.y + size.y),
               TEColor::FromRGBA8(34, 197, 94, 120), 1.2f);

    if (st.ActiveAsset)
    {
        const BoneHierarchy &pose = st.Evaluator.GetHierarchy();

        TEArray<const SkinSlot *> sortedSlots;
        for (const auto &pair : st.ActiveAsset->GetDefaultSkin().Slots)
            sortedSlots.Add(&pair.second);
        for (size_t i = 1; i < sortedSlots.Num(); ++i)
        {
            const SkinSlot *cur = sortedSlots[i];
            size_t j = i;
            while (j > 0 && sortedSlots[j - 1]->DrawOrder > cur->DrawOrder)
            {
                sortedSlots[j] = sortedSlots[j - 1];
                --j;
            }
            sortedSlots[j] = cur;
        }

        for (size_t i = 0; i < sortedSlots.Num(); ++i)
        {
            const SkinSlot *slot = sortedSlots[i];
            if (!slot || slot->ActiveAttachmentName.IsEmpty())
                continue;
            const BoneNode *bone = pose.GetBone(slot->BoneIndex);
            if (!bone)
                continue;
            auto attIt = slot->Attachments.find(slot->ActiveAttachmentName);
            if (attIt == slot->Attachments.end())
                continue;
            const SkinAttachment &att = attIt->second;

            TERef<Texture> tex = att.Texture;
            if (!tex && !att.Path.IsEmpty())
            {
                auto cIt = st.TextureCache.find(att.Path);
                if (cIt != st.TextureCache.end())
                    tex = cIt->second;
                else if (TEFileSystem::Exists(att.Path))
                {
                    tex = CreateRef<Texture>();
                    if (tex->LoadFromFile(att.Path))
                        st.TextureCache[att.Path] = tex;
                    else
                        tex = nullptr;
                }
            }
            if (!tex || tex->GetRendererID() == 0)
                continue;

            float hw = att.Size.x * 0.5f * att.Scale.x;
            float hh = att.Size.y * 0.5f * att.Scale.y;
            float cosA = Cos(att.Rotation);
            float sinA = Sin(att.Rotation);
            TEVector2 localCorners[4] = {{-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh}};
            TEVector2 pMin(1e9f, 1e9f);
            TEVector2 pMax(-1e9f, -1e9f);
            for (int c = 0; c < 4; ++c)
            {
                TEVector2 rp(localCorners[c].x * cosA - localCorners[c].y * sinA + att.Offset.x,
                             localCorners[c].x * sinA + localCorners[c].y * cosA + att.Offset.y);
                TEVector4 wp = bone->WorldMatrix * TEVector4(rp.x, rp.y, 0.0f, 1.0f);
                TEVector2 sp = ToScreen(TEVector2(wp.x, wp.y));
                pMin.x = Min(pMin.x, sp.x);
                pMin.y = Min(pMin.y, sp.y);
                pMax.x = Max(pMax.x, sp.x);
                pMax.y = Max(pMax.y, sp.y);
            }
            dl.AddImage(tex->GetRendererID(), pMin, pMax, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f), att.Color);
        }

        const auto &bones = pose.GetBones();
        for (size_t i = 0; i < bones.Num(); ++i)
        {
            const BoneNode &bone = bones[i];
            bool isSelected = (TECast<int>(i) == st.SelectedBoneIndex);
            TEVector2 bStart = IKConstraintSolver::GetBoneWorldPos(bone);
            float rad = IKConstraintSolver::GetBoneWorldAngle(bone);
            float cosR = Cos(rad);
            float sinR = Sin(rad);
            TEVector2 bTip = bStart + TEVector2(cosR * bone.Length, sinR * bone.Length);

            float wingOffset = bone.Length * 0.22f;
            float wingWidth = Max(4.0f, bone.Length * 0.14f);
            TEVector2 bMid = bStart + TEVector2(cosR * wingOffset, sinR * wingOffset);
            TEVector2 normal(-sinR * wingWidth, cosR * wingWidth);

            TEVector2 sStart = ToScreen(bStart);
            TEVector2 sTip = ToScreen(bTip);
            TEVector2 sWing1 = ToScreen(bMid + normal);
            TEVector2 sWing2 = ToScreen(bMid - normal);
            TEVector2 quad[4] = {sStart, sWing1, sTip, sWing2};

            TEColor fillCol = isSelected ? TEColor::FromRGBA8(56, 189, 248, 150) : TEColor::FromRGBA8(0, 137, 133, 95);
            TEColor lineCol =
                isSelected ? TEColor::FromRGBA8(250, 204, 21, 255) : TEColor::FromRGBA8(129, 236, 236, 255);
            dl.AddConvexPolyFilled(quad, 4, fillCol);
            dl.AddPolyline(quad, 4, lineCol, isSelected ? 2.2f : 1.3f, true);
            dl.AddCircleFilled(sStart, isSelected ? 5.0f : 3.5f,
                               isSelected ? TEColor::FromRGBA8(250, 204, 21, 255)
                                          : TEColor::FromRGBA8(56, 189, 248, 255));
            dl.AddCircleFilled(sTip, 3.0f, TEColor::FromRGBA8(85, 239, 196, 255));
            if (isSelected)
                dl.AddText(TEVector2(sStart.x + 8.0f, sStart.y - 14.0f), bone.Name,
                           TEColor::FromRGBA8(250, 204, 21, 255));
        }

        const auto &iks = st.ActiveAsset->GetIKConstraints();
        for (int i = 0; i < TECast<int>(iks.Num()); ++i)
        {
            const IKConstraint &ik = iks[i];
            TEVector2 tScr = ToScreen(IKConstraintSolver::GetTargetWorldPosition(pose, ik));
            if (ik.ChainBoneIndices.Num() > 0)
            {
                if (const BoneNode *tip = pose.GetBone(ik.ChainBoneIndices[ik.ChainBoneIndices.Num() - 1]))
                {
                    TEVector2 tp = IKConstraintSolver::GetBoneWorldPos(*tip);
                    float ang = IKConstraintSolver::GetBoneWorldAngle(*tip);
                    tp += TEVector2(Cos(ang), Sin(ang)) * tip->Length;
                    EditorUtils::DrawDottedLine(dl, ToScreen(tp), tScr, TEColor::FromRGBA8(244, 114, 182, 220),
                                                TEColor::FromRGBA8(15, 23, 42, 255), 5.0f, 1.4f);
                }
            }
            float r = 6.5f;
            TEVector2 dia[4] = {{tScr.x, tScr.y - r}, {tScr.x + r, tScr.y}, {tScr.x, tScr.y + r}, {tScr.x - r, tScr.y}};
            dl.AddPolyline(dia, 4, TEColor::FromRGBA8(244, 114, 182, 255), 1.6f, true);
        }

        const auto &sockets = st.ActiveAsset->GetSockets();
        for (int i = 0; i < TECast<int>(sockets.Num()); ++i)
        {
            const BoneSocketDef &sk = sockets[i];
            const BoneNode *bone = pose.GetBone(sk.BoneIndex);
            if (!bone)
                continue;
            TEVector4 wp = bone->WorldMatrix * TEVector4(sk.LocalOffset.x, sk.LocalOffset.y, 0.0f, 1.0f);
            TEVector2 sp = ToScreen(TEVector2(wp.x, wp.y));
            TEColor col = TEColor::FromRGBA8(251, 191, 36, 255);
            dl.AddCircle(sp, 5.0f, col, 12, 1.5f);
            dl.AddLine(TEVector2(sp.x - 8.0f, sp.y), TEVector2(sp.x + 8.0f, sp.y), col, 1.2f);
            dl.AddLine(TEVector2(sp.x, sp.y - 8.0f), TEVector2(sp.x, sp.y + 8.0f), col, 1.2f);
        }

        if (hovered && TimeGUI::IsMouseClicked(0))
        {
            TEVector2 clickWorld = ToWorld(mousePos);
            int bestIdx = -1;
            float bestDist = 16.0f / st.PreviewZoom;
            for (int i = TECast<int>(bones.Num()) - 1; i >= 0; --i)
            {
                const BoneNode &bone = bones[i];
                TEVector2 bStart = IKConstraintSolver::GetBoneWorldPos(bone);
                float ang = IKConstraintSolver::GetBoneWorldAngle(bone);
                TEVector2 bTip = bStart + TEVector2(Cos(ang), Sin(ang)) * bone.Length;
                float d = SkeletalGizmoHelper::PointToSegmentDist(clickWorld, bStart, bTip);
                if (d <= bestDist)
                {
                    bestDist = d;
                    bestIdx = i;
                }
            }
            if (bestIdx >= 0)
                st.SelectedBoneIndex = bestIdx;
        }
    }

    int zoomPct = TECast<int>(st.PreviewZoom * 100.0f + 0.5f);
    TEString hud =
        "PREVIEW  |  Zoom: " + TEString::FromInt(zoomPct) + "%  |  Scroll: Zoom  |  RMB/MMB: Pan  |  F: Reset";
    dl.AddRectFilled(TEVector2(origin.x + 8.0f, origin.y + size.y - 24.0f),
                     TEVector2(origin.x + 390.0f, origin.y + size.y - 6.0f), TEColor::FromRGBA8(15, 23, 42, 195), 4.0f);
    dl.AddText(TEVector2(origin.x + 14.0f, origin.y + size.y - 22.0f), hud, TEColor::FromRGBA8(203, 213, 225, 255));

    dl.PopClipRect();
    TimeGUI::EndPanel();
}

static void SkelDrawBoneTreeRecursive(SkeletalTabState &st, int boneIndex, int depth, bool isLastChild)
{
    if (!st.ActiveAsset)
        return;

    const auto &bones = st.ActiveAsset->GetHierarchy().GetBones();
    if (boneIndex < 0 || boneIndex >= TECast<int>(bones.Num()))
        return;

    const BoneNode &bone = bones[boneIndex];
    bool isSelected = (st.SelectedBoneIndex == boneIndex);

    bool hasTexture = (st.ActiveAsset->GetDefaultSkin().Slots.find(bone.Name + "_slot") !=
                       st.ActiveAsset->GetDefaultSkin().Slots.end());
    bool hasIK = false;
    for (size_t i = 0; i < st.ActiveAsset->GetIKConstraints().Num(); ++i)
    {
        const auto &chain = st.ActiveAsset->GetIKConstraints()[i].ChainBoneIndices;
        if (chain.Num() > 0 && chain[chain.Num() - 1] == boneIndex)
        {
            hasIK = true;
            break;
        }
    }
    bool hasSocket = false;
    for (size_t i = 0; i < st.ActiveAsset->GetSockets().Num(); ++i)
    {
        if (st.ActiveAsset->GetSockets()[i].BoneIndex == boneIndex)
        {
            hasSocket = true;
            break;
        }
    }

    TEString prefix;
    for (int d = 0; d < depth; ++d)
        prefix += "   ";
    if (depth > 0)
        prefix += isLastChild ? "+- " : "|- ";

    TEString label = prefix + bone.Name + "##SkelTreeBone_" + TEString::FromInt(boneIndex);
    TimeGUI::BeginRow(4.0f);
    if (TimeGUI::Selectable(label, isSelected))
        st.SelectedBoneIndex = boneIndex;

    if (hasTexture)
        EditorUtils::DrawBadge("TEX", 0.14f, 0.56f, 0.85f, 0.30f);
    if (hasIK)
        EditorUtils::DrawBadge("IK", 0.92f, 0.32f, 0.65f, 0.30f);
    if (hasSocket)
        EditorUtils::DrawBadge("SOCK", 0.95f, 0.68f, 0.16f, 0.30f);
    TimeGUI::EndRow();

    TEArray<int> children;
    for (size_t i = 0; i < bones.Num(); ++i)
    {
        if (bones[i].ParentIndex == boneIndex)
            children.Add(TECast<int>(i));
    }
    for (size_t c = 0; c < children.Num(); ++c)
        SkelDrawBoneTreeRecursive(st, children[c], depth + 1, (c + 1 == children.Num()));
}

static void SkelDrawSelectedBoneDetails(SkeletalTabState &st)
{
    EditorUtils::DrawSectionHeader("BONE DETAILS");
    if (!st.ActiveAsset)
        return;

    const auto &bones = st.Evaluator.GetHierarchy().GetBones();
    if (st.SelectedBoneIndex < 0 || st.SelectedBoneIndex >= TECast<int>(bones.Num()))
    {
        TimeGUI::TextMuted("Click a bone in the preview or hierarchy tree.");
        return;
    }

    const BoneNode &bone = bones[st.SelectedBoneIndex];
    const BoneNode *parent = st.ActiveAsset->GetHierarchy().GetBone(bone.ParentIndex);

    if (EditorUtils::BeginCard("SkelBoneDetailCard", nullptr))
    {
        TimeGUI::BeginRow(6.0f);
        TimeGUI::TextColored(TEColor(0.98f, 0.82f, 0.25f, 1.0f), bone.Name);
        TimeGUI::TextMuted(parent ? ("(Child of " + parent->Name + ")") : TEString("(Root Bone)"));
        TimeGUI::EndRow();
        TimeGUI::Separator();

        TimeGUI::Text(TEString::Format("Length: %.1f px", bone.Length));
        TimeGUI::Text(TEString::Format("Rest Pos: (%.1f, %.1f)", bone.RestPose.Position.x, bone.RestPose.Position.y));
        TimeGUI::Text(TEString::Format("Rest Rot: %.1f deg", bone.RestPose.Rotation * SKEL_PREVIEW_RAD2DEG));
        TimeGUI::Text(TEString::Format("Rest Scale: (%.2f, %.2f)", bone.RestPose.Scale.x, bone.RestPose.Scale.y));

        auto slotIt = st.ActiveAsset->GetDefaultSkin().Slots.find(bone.Name + "_slot");
        if (slotIt != st.ActiveAsset->GetDefaultSkin().Slots.end())
        {
            TimeGUI::Separator();
            TimeGUI::Text(TEString::Format("Draw Order: %d", slotIt->second.DrawOrder));
            auto attIt = slotIt->second.Attachments.find(slotIt->second.ActiveAttachmentName);
            if (attIt != slotIt->second.Attachments.end() && !attIt->second.Path.IsEmpty())
                TimeGUI::Text("Texture: " + attIt->second.Path.GetFilename());
        }
    }
    EditorUtils::EndCard();
}

static void DrawSkeletalDataEditor(AssetEditorTabComponent &tab)
{
    SkeletalTabState &st = GetOrCreateSkeletalTabState(tab.AssetPath);
    AssetWorld &assetWorld = AssetWorld::Get();
    auto asset =
        (tab.LoadedAssetHandle != 0) ? assetWorld.GetPayloadRef<SkeletalDataAsset>(tab.LoadedAssetHandle) : nullptr;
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
        if (tab.LoadedAssetHandle != 0)
            assetWorld.SetPayloadRef<SkeletalDataAsset>(tab.LoadedAssetHandle, asset);
        st.ActiveAsset = asset;
        needsSync = true;
    }
    else if (st.ActiveAsset != asset)
    {
        st.ActiveAsset = asset;
        needsSync = true;
    }

    if (needsSync && st.ActiveAsset)
    {
        st.TextureCache.Clear();
        st.Evaluator.SetHierarchy(st.ActiveAsset->GetHierarchy());
        st.Evaluator.SetSkinData(st.ActiveAsset->GetDefaultSkin());
        st.Evaluator.SetIKConstraints(st.ActiveAsset->GetIKConstraints());
        if (!st.ActiveAsset->GetAnimation(st.SelectedAnimation) && !st.ActiveAsset->GetAnimations().IsEmpty())
            st.SelectedAnimation = st.ActiveAsset->GetAnimations().begin()->first;
        if (st.SelectedBoneIndex < 0 && st.ActiveAsset->GetHierarchy().GetBoneCount() > 0)
            st.SelectedBoneIndex = 0;
        st.Evaluator.EvaluateAtTime(st.ActiveAsset->GetAnimation(st.SelectedAnimation), st.CurrentTime,
                                    TEMatrix4(1.0f));
    }

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.3f, 0.85f, 0.95f, 1.0f), "Skeletal Rig Asset: " + tab.AssetPath);
    if (EditorUtils::PrimaryIconButton("Open in Skeletal Rig Studio##OpenStudio", SkeletalIcons::SetupMode))
    {
        SkeletalAnimationEditorMode::QueueOpenAssetPath(tab.AssetPath);
        EditorWorld::SetActiveMode("Skeletal Rig");
    }
    if (EditorUtils::SuccessIconButton("Save Asset##SkelSave", SkeletalIcons::Save))
    {
        if (st.ActiveAsset && st.ActiveAsset->SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    if (st.ActiveAsset)
    {
        TimeGUI::TextMuted(TEString::Format("  |  Bones: %d  IK: %d  Sockets: %d  Slots: %d  Clips: %d",
                                            TECast<int>(st.ActiveAsset->GetHierarchy().GetBoneCount()),
                                            TECast<int>(st.ActiveAsset->GetIKConstraints().Num()),
                                            TECast<int>(st.ActiveAsset->GetSockets().Num()),
                                            TECast<int>(st.ActiveAsset->GetDefaultSkin().Slots.size()),
                                            TECast<int>(st.ActiveAsset->GetAnimations().size())));
    }
    TimeGUI::EndRow();
    TimeGUI::Separator();

    if (st.IsPlaying && st.ActiveAsset)
    {
        st.Evaluator.Update(TimeGUI::GetDeltaTime(), TEMatrix4(1.0f));
        if (TrackEntry *track = st.Evaluator.GetTrack(0))
            st.CurrentTime = track->TrackTime;
    }

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float availW = Max(400.0f, avail.x);
    float availH = Max(260.0f, avail.y - 4.0f);
    float leftW = availW * 0.60f;
    float rightW = availW - leftW - 8.0f;

    TimeGUI::BeginRow(8.0f);

    TimeGUI::BeginPanel("##SkelLeftCol", TEVector2(leftW, availH), false);
    float controlsH = 74.0f;
    float previewH = Max(160.0f, availH - controlsH - 8.0f);
    SkelDrawPreviewViewport(st, 0.0f, previewH);

    TimeGUI::Spacer(6.0f);
    TimeGUI::BeginRow(6.0f);
    bool toggleClicked = st.IsPlaying ? EditorUtils::WarningIconButton("Pause##SkelPlay", SkeletalIcons::Pause)
                                      : EditorUtils::SuccessIconButton("Play##SkelPlay", SkeletalIcons::Play);
    if (toggleClicked)
    {
        st.IsPlaying = !st.IsPlaying;
        if (st.IsPlaying && st.ActiveAsset)
        {
            auto clip = st.ActiveAsset->GetAnimation(st.SelectedAnimation);
            if (clip)
                st.Evaluator.SetAnimation(0, clip, true, 0.15f);
        }
        else
        {
            st.Evaluator.ClearTrack(0);
        }
    }
    if (EditorUtils::DangerIconButton("Stop##SkelStop", SkeletalIcons::Stop))
    {
        st.IsPlaying = false;
        st.CurrentTime = 0.0f;
        st.Evaluator.ClearTracks();
        if (st.ActiveAsset)
            st.Evaluator.EvaluateAtTime(st.ActiveAsset->GetAnimation(st.SelectedAnimation), 0.0f, TEMatrix4(1.0f));
    }
    float timeScale = st.Evaluator.GetTimeScale();
    if (TimeGUI::SliderFloat("Speed##SkelSpeed", &timeScale, 0.1f, 3.0f))
        st.Evaluator.SetTimeScale(timeScale);

    if (st.ActiveAsset)
    {
        TEArray<TEString> animNames;
        int curAnimIdx = 0;
        for (const auto &pair : st.ActiveAsset->GetAnimations())
        {
            if (pair.first == st.SelectedAnimation)
                curAnimIdx = TECast<int>(animNames.Num());
            animNames.Add(pair.first);
        }
        if (!animNames.IsEmpty() && TimeGUI::Combo("##SkelAnim", &curAnimIdx, animNames))
        {
            st.SelectedAnimation = animNames[curAnimIdx];
            st.CurrentTime = 0.0f;
            auto clip = st.ActiveAsset->GetAnimation(st.SelectedAnimation);
            if (st.IsPlaying)
                st.Evaluator.SetAnimation(0, clip, true, 0.15f);
            else
                st.Evaluator.EvaluateAtTime(clip, 0.0f, TEMatrix4(1.0f));
        }
    }
    TimeGUI::EndRow();

    if (st.ActiveAsset)
    {
        auto clip = st.ActiveAsset->GetAnimation(st.SelectedAnimation);
        float duration = clip ? Max(0.1f, clip->Duration) : 1.0f;
        if (TimeGUI::SliderFloat("Time##SkelTime", &st.CurrentTime, 0.0f, duration))
        {
            st.IsPlaying = false;
            st.Evaluator.ClearTracks();
            st.Evaluator.EvaluateAtTime(clip, st.CurrentTime, TEMatrix4(1.0f));
        }
    }
    TimeGUI::EndPanel();

    TimeGUI::BeginPanel("##SkelRightCol", TEVector2(rightW, availH), false);
    EditorUtils::DrawSectionHeader("BONE HIERARCHY");
    float treeH = Max(120.0f, availH * 0.50f);
    TimeGUI::BeginPanel("##SkelBoneHierarchyTree", TEVector2(0.0f, treeH), true);
    if (st.ActiveAsset)
    {
        const auto &bones = st.ActiveAsset->GetHierarchy().GetBones();
        TEArray<int> roots;
        for (size_t i = 0; i < bones.Num(); ++i)
        {
            if (bones[i].ParentIndex < 0)
                roots.Add(TECast<int>(i));
        }
        for (size_t r = 0; r < roots.Num(); ++r)
            SkelDrawBoneTreeRecursive(st, roots[r], 0, (r + 1 == roots.Num()));
    }
    TimeGUI::EndPanel();

    TimeGUI::Spacer(6.0f);
    SkelDrawSelectedBoneDetails(st);
    TimeGUI::EndPanel();

    TimeGUI::EndRow();
}

AssetEditorDescriptorComponent BuildSkeletalDataEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "SkeletalData";
    desc.Extension = ".teasset";
    desc.Category = "Animation";
    desc.Description = "2D Skeletal Mesh & Bone Rig Asset";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return SkeletalDataAsset::BuildDefaultTemplateJson(name); };
    desc.DrawEditorFn = &DrawSkeletalDataEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab)
    {
        TERef<SkeletalDataAsset> asset;
        if (TERef<SkeletalTabState> *found = GetSkeletalTabStates().Find(tab.AssetPath); found && *found)
            asset = (*found)->ActiveAsset;
        if (asset && asset->SaveToFile(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetSkeletalTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Skeletal2DPlugin/PluginIcon", min, max); };
    return desc;
}

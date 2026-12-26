#include "SkeletalTimelinePanel.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorMode.hpp"
#include "EditorUtils.hpp"
#include "MathUtils.hpp"
#include "SkeletalAnimationEditorMode.hpp"
#include "SkeletalGizmoHelper.hpp"
#include "Texture.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

static constexpr float SKEL_PREVIEW_RAD2DEG = 180.0f / 3.14159265358979323846f;

static unsigned int PreviewColorToU32(const TEColor &c)
{
    unsigned int r = TECast<unsigned int>(Clamp(c.r, 0.0f, 1.0f) * 255.0f);
    unsigned int g = TECast<unsigned int>(Clamp(c.g, 0.0f, 1.0f) * 255.0f);
    unsigned int b = TECast<unsigned int>(Clamp(c.b, 0.0f, 1.0f) * 255.0f);
    unsigned int a = TECast<unsigned int>(Clamp(c.a, 0.0f, 1.0f) * 255.0f);
    return TIMEGUI_COL32(r, g, b, a);
}

SkeletalAssetEditor::SkeletalAssetEditor() {}

TEString SkeletalAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return SkeletalDataAsset::BuildDefaultTemplateJson(name);
}

void SkeletalAssetEditor::DrawPreviewViewport(float width, float height)
{
    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(0, 0));
    TimeGUI::BeginChild("##SkelPreviewViewport", TEVector2(width, height), true,
                        TimeGUIWindowFlags_NoScrollbar | TimeGUIWindowFlags_NoScrollWithMouse);

    TEVector2 origin = TimeGUI::GetCursorScreenPos();
    TEVector2 size = TimeGUI::GetContentRegionAvail();
    TEVector2 center = origin + size * 0.5f;
    TEVector2 mousePos = TimeGUI::GetMousePos();
    bool hovered = TimeGUI::IsWindowHovered(0);

    if (hovered)
    {
        float wheel = TimeGUI::GetIO().MouseWheel;
        if (wheel != 0.0f)
        {
            float factor = (wheel > 0.0f) ? 1.12f : (1.0f / 1.12f);
            m_PreviewZoom = Clamp(m_PreviewZoom * factor, 0.25f, 4.0f);
        }
        if (TimeGUI::IsMouseDragging(TimeGUIMouseButton_Right) || TimeGUI::IsMouseDragging(TimeGUIMouseButton_Middle))
        {
            m_PreviewPan.x += TimeGUI::GetIO().MouseDelta.x / m_PreviewZoom;
            m_PreviewPan.y += TimeGUI::GetIO().MouseDelta.y / m_PreviewZoom;
        }
    }
    if (TimeGUI::IsKeyPressed(TimeGUIKey_F) || TimeGUI::IsKeyPressed(TimeGUIKey_Home))
    {
        m_PreviewPan = TEVector2(0.0f, 0.0f);
        m_PreviewZoom = 1.0f;
    }

    auto ToScreen = [&](const TEVector2 &worldPos) -> TEVector2
    { return center + (worldPos + m_PreviewPan) * m_PreviewZoom; };
    auto ToWorld = [&](const TEVector2 &screenPos) -> TEVector2
    { return (screenPos - center) / m_PreviewZoom - m_PreviewPan; };

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(origin, origin + size, true);

    // Dark slate background & subtle grid
    dl.AddRectFilled(origin, origin + size, TIMEGUI_COL32(13, 19, 32, 255));
    float gridStep = 40.0f * m_PreviewZoom;
    if (gridStep >= 10.0f)
    {
        TEVector2 originScr = ToScreen(TEVector2(0.0f, 0.0f));
        for (float x = fmodf(originScr.x - origin.x, gridStep); x < size.x; x += gridStep)
            dl.AddLine(TEVector2(origin.x + x, origin.y), TEVector2(origin.x + x, origin.y + size.y),
                       TIMEGUI_COL32(255, 255, 255, 16), 1.0f);
        for (float y = fmodf(originScr.y - origin.y, gridStep); y < size.y; y += gridStep)
            dl.AddLine(TEVector2(origin.x, origin.y + y), TEVector2(origin.x + size.x, origin.y + y),
                       TIMEGUI_COL32(255, 255, 255, 16), 1.0f);
    }

    // Origin cross axes
    TEVector2 orgScr = ToScreen(TEVector2(0.0f, 0.0f));
    dl.AddLine(TEVector2(origin.x, orgScr.y), TEVector2(origin.x + size.x, orgScr.y), TIMEGUI_COL32(239, 68, 68, 120),
               1.2f);
    dl.AddLine(TEVector2(orgScr.x, origin.y), TEVector2(orgScr.x, origin.y + size.y), TIMEGUI_COL32(34, 197, 94, 120),
               1.2f);

    if (m_ActiveAsset)
    {
        const BoneHierarchy &pose = m_Evaluator.GetHierarchy();

        // 1. Render Texture2D (.teasset) attachments sorted by draw order
        TEArray<const SkinSlot *> sortedSlots;
        for (const auto &pair : m_ActiveAsset->GetDefaultSkin().Slots)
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
                auto cIt = m_TextureCache.find(att.Path);
                if (cIt != m_TextureCache.end())
                    tex = cIt->second;
                else if (TEFileSystem::Exists(att.Path))
                {
                    tex = CreateRef<Texture>();
                    if (tex->LoadFromFile(att.Path))
                        m_TextureCache[att.Path] = tex;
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
            uintptr_t texID = static_cast<uintptr_t>(tex->GetRendererID());
            dl.AddImage(reinterpret_cast<void *>(texID), pMin, pMax, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f),
                        PreviewColorToU32(att.Color));
        }

        // 2. Render bones
        const auto &bones = pose.GetBones();
        for (size_t i = 0; i < bones.Num(); ++i)
        {
            const BoneNode &bone = bones[i];
            bool isSelected = (TECast<int>(i) == m_SelectedBoneIndex);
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

            unsigned int fillCol = isSelected ? TIMEGUI_COL32(56, 189, 248, 150) : TIMEGUI_COL32(0, 137, 133, 95);
            unsigned int lineCol = isSelected ? TIMEGUI_COL32(250, 204, 21, 255) : TIMEGUI_COL32(129, 236, 236, 255);
            dl.AddConvexPolyFilled(quad, 4, fillCol);
            dl.AddPolyline(quad, 4, lineCol, 1, isSelected ? 2.2f : 1.3f);
            dl.AddCircleFilled(sStart, isSelected ? 5.0f : 3.5f,
                               isSelected ? TIMEGUI_COL32(250, 204, 21, 255) : TIMEGUI_COL32(56, 189, 248, 255));
            dl.AddCircleFilled(sTip, 3.0f, TIMEGUI_COL32(85, 239, 196, 255));
            if (isSelected)
                dl.AddText(TEVector2(sStart.x + 8.0f, sStart.y - 14.0f), TIMEGUI_COL32(250, 204, 21, 255),
                           bone.Name.c_str());
        }

        // 3. Render IK targets & dotted lines
        const auto &iks = m_ActiveAsset->GetIKConstraints();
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
                    EditorUtils::DrawDottedLine(dl, ToScreen(tp), tScr, TIMEGUI_COL32(244, 114, 182, 220),
                                                TIMEGUI_COL32(15, 23, 42, 255), 5.0f, 1.4f);
                }
            }
            float r = 6.5f;
            TEVector2 dia[4] = {{tScr.x, tScr.y - r}, {tScr.x + r, tScr.y}, {tScr.x, tScr.y + r}, {tScr.x - r, tScr.y}};
            dl.AddPolyline(dia, 4, TIMEGUI_COL32(244, 114, 182, 255), 1, 1.6f);
        }

        // 4. Render sockets
        const auto &sockets = m_ActiveAsset->GetSockets();
        for (int i = 0; i < TECast<int>(sockets.Num()); ++i)
        {
            const BoneSocketDef &sk = sockets[i];
            const BoneNode *bone = pose.GetBone(sk.BoneIndex);
            if (!bone)
                continue;
            TEVector4 wp = bone->WorldMatrix * TEVector4(sk.LocalOffset.x, sk.LocalOffset.y, 0.0f, 1.0f);
            TEVector2 sp = ToScreen(TEVector2(wp.x, wp.y));
            unsigned int col = TIMEGUI_COL32(251, 191, 36, 255);
            dl.AddCircle(sp, 5.0f, col, 12, 1.5f);
            dl.AddLine(TEVector2(sp.x - 8.0f, sp.y), TEVector2(sp.x + 8.0f, sp.y), col, 1.2f);
            dl.AddLine(TEVector2(sp.x, sp.y - 8.0f), TEVector2(sp.x, sp.y + 8.0f), col, 1.2f);
        }

        // Click-to-select bone in preview viewport
        if (hovered && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
        {
            TEVector2 clickWorld = ToWorld(mousePos);
            int bestIdx = -1;
            float bestDist = 16.0f / m_PreviewZoom;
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
                m_SelectedBoneIndex = bestIdx;
        }
    }

    // Subtle HUD
    int zoomPct = TECast<int>(m_PreviewZoom * 100.0f + 0.5f);
    TEString hud =
        "PREVIEW  |  Zoom: " + TEString::FromInt(zoomPct) + "%  |  Scroll: Zoom  |  RMB/MMB: Pan  |  F: Reset";
    dl.AddRectFilled(TEVector2(origin.x + 8.0f, origin.y + size.y - 24.0f),
                     TEVector2(origin.x + 390.0f, origin.y + size.y - 6.0f), TIMEGUI_COL32(15, 23, 42, 195), 4.0f);
    dl.AddText(TEVector2(origin.x + 14.0f, origin.y + size.y - 22.0f), TIMEGUI_COL32(203, 213, 225, 255), hud.c_str());

    dl.PopClipRect();
    TimeGUI::EndChild();
    TimeGUI::PopStyleVar();
}

void SkeletalAssetEditor::DrawBoneTreeRecursive(int boneIndex, int depth, bool isLastChild)
{
    if (!m_ActiveAsset)
        return;

    const auto &bones = m_ActiveAsset->GetHierarchy().GetBones();
    if (boneIndex < 0 || boneIndex >= TECast<int>(bones.Num()))
        return;

    const BoneNode &bone = bones[boneIndex];
    bool isSelected = (m_SelectedBoneIndex == boneIndex);

    // Check badges for this bone
    bool hasTexture = (m_ActiveAsset->GetDefaultSkin().Slots.find(bone.Name + "_slot") !=
                       m_ActiveAsset->GetDefaultSkin().Slots.end());
    bool hasIK = false;
    for (size_t i = 0; i < m_ActiveAsset->GetIKConstraints().Num(); ++i)
    {
        const auto &chain = m_ActiveAsset->GetIKConstraints()[i].ChainBoneIndices;
        if (chain.Num() > 0 && chain[chain.Num() - 1] == boneIndex)
        {
            hasIK = true;
            break;
        }
    }
    bool hasSocket = false;
    for (size_t i = 0; i < m_ActiveAsset->GetSockets().Num(); ++i)
    {
        if (m_ActiveAsset->GetSockets()[i].BoneIndex == boneIndex)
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
    if (TimeGUI::Selectable(label.c_str(), isSelected))
        m_SelectedBoneIndex = boneIndex;

    if (hasTexture)
    {
        TimeGUI::SameLine(0.0f, 6.0f);
        EditorUtils::DrawBadge("TEX", 0.14f, 0.56f, 0.85f, 0.30f);
    }
    if (hasIK)
    {
        TimeGUI::SameLine(0.0f, 4.0f);
        EditorUtils::DrawBadge("IK", 0.92f, 0.32f, 0.65f, 0.30f);
    }
    if (hasSocket)
    {
        TimeGUI::SameLine(0.0f, 4.0f);
        EditorUtils::DrawBadge("SOCK", 0.95f, 0.68f, 0.16f, 0.30f);
    }

    TEArray<int> children;
    for (size_t i = 0; i < bones.Num(); ++i)
    {
        if (bones[i].ParentIndex == boneIndex)
            children.Add(TECast<int>(i));
    }
    for (size_t c = 0; c < children.Num(); ++c)
    {
        DrawBoneTreeRecursive(children[c], depth + 1, (c + 1 == children.Num()));
    }
}

void SkeletalAssetEditor::DrawSelectedBoneDetails()
{
    EditorUtils::DrawSectionHeader("BONE DETAILS");
    if (!m_ActiveAsset)
        return;

    const auto &bones = m_Evaluator.GetHierarchy().GetBones();
    if (m_SelectedBoneIndex < 0 || m_SelectedBoneIndex >= TECast<int>(bones.Num()))
    {
        TimeGUI::TextDisabled("Click a bone in the preview or hierarchy tree.");
        return;
    }

    const BoneNode &bone = bones[m_SelectedBoneIndex];
    const BoneNode *parent = m_ActiveAsset->GetHierarchy().GetBone(bone.ParentIndex);

    if (EditorUtils::BeginCard("SkelBoneDetailCard", nullptr))
    {
        TimeGUI::TextColored(TEVector4(0.98f, 0.82f, 0.25f, 1.0f), "%s", bone.Name.c_str());
        TimeGUI::SameLine();
        TimeGUI::TextDisabled("(%s)", parent ? ("Child of " + parent->Name).c_str() : "Root Bone");
        TimeGUI::Separator();

        TimeGUI::Text("Length: %.1f px", bone.Length);
        TimeGUI::Text("Rest Pos: (%.1f, %.1f)", bone.RestPose.Position.x, bone.RestPose.Position.y);
        TimeGUI::Text("Rest Rot: %.1f deg", bone.RestPose.Rotation * SKEL_PREVIEW_RAD2DEG);
        TimeGUI::Text("Rest Scale: (%.2f, %.2f)", bone.RestPose.Scale.x, bone.RestPose.Scale.y);

        auto slotIt = m_ActiveAsset->GetDefaultSkin().Slots.find(bone.Name + "_slot");
        if (slotIt != m_ActiveAsset->GetDefaultSkin().Slots.end())
        {
            TimeGUI::Separator();
            TimeGUI::Text("Draw Order: %d", slotIt->second.DrawOrder);
            auto attIt = slotIt->second.Attachments.find(slotIt->second.ActiveAttachmentName);
            if (attIt != slotIt->second.Attachments.end() && !attIt->second.Path.IsEmpty())
                TimeGUI::Text("Texture: %s", attIt->second.Path.GetFilename().c_str());
        }
    }
    EditorUtils::EndCard();
}

void SkeletalAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &assetWorld = AssetWorld::Get();
    auto asset = (tab.LoadedAssetHandle != 0) ? assetWorld.GetPayloadRef<SkeletalDataAsset>(tab.LoadedAssetHandle) : nullptr;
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
        if (tab.LoadedAssetHandle != 0)
            assetWorld.SetPayloadRef<SkeletalDataAsset>(tab.LoadedAssetHandle, asset);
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
        m_TextureCache.Clear();
        m_Evaluator.SetHierarchy(m_ActiveAsset->GetHierarchy());
        m_Evaluator.SetSkinData(m_ActiveAsset->GetDefaultSkin());
        m_Evaluator.SetIKConstraints(m_ActiveAsset->GetIKConstraints());
        if (!m_ActiveAsset->GetAnimation(m_SelectedAnimation) && !m_ActiveAsset->GetAnimations().IsEmpty())
            m_SelectedAnimation = m_ActiveAsset->GetAnimations().begin()->first;
        if (m_SelectedBoneIndex < 0 && m_ActiveAsset->GetHierarchy().GetBoneCount() > 0)
            m_SelectedBoneIndex = 0;
        m_Evaluator.EvaluateAtTime(m_ActiveAsset->GetAnimation(m_SelectedAnimation), m_CurrentTime, TEMatrix4(1.0f));
    }

    // Header Bar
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

    if (m_ActiveAsset)
    {
        TimeGUI::SameLine();
        TimeGUI::TextDisabled("  |  Bones: %d  IK: %d  Sockets: %d  Slots: %d  Clips: %d",
                              TECast<int>(m_ActiveAsset->GetHierarchy().GetBoneCount()),
                              TECast<int>(m_ActiveAsset->GetIKConstraints().Num()),
                              TECast<int>(m_ActiveAsset->GetSockets().Num()),
                              TECast<int>(m_ActiveAsset->GetDefaultSkin().Slots.size()),
                              TECast<int>(m_ActiveAsset->GetAnimations().size()));
    }
    TimeGUI::Separator();

    // Advance playback smoothly
    if (m_IsPlaying && m_ActiveAsset)
    {
        m_Evaluator.Update(TimeGUI::GetIO().DeltaTime, TEMatrix4(1.0f));
        if (TrackEntry *track = m_Evaluator.GetTrack(0))
            m_CurrentTime = track->TrackTime;
    }

    // Split Pane: Left (Live Preview + Playback) | Right (Visual Bone Tree + Details Card)
    float availH = Max(260.0f, TimeGUI::GetContentRegionAvail().y - 4.0f);
    if (TimeGUI::BeginTable("##SkelAssetSplit", 2, TimeGUITableFlags_Resizable | TimeGUITableFlags_BordersInnerV,
                            TEVector2(0, availH)))
    {
        TimeGUI::TableSetupColumn("Preview", TimeGUITableColumnFlags_WidthStretch, 0.60f);
        TimeGUI::TableSetupColumn("Hierarchy", TimeGUITableColumnFlags_WidthStretch, 0.40f);

        // Left Column: Live 2D Preview Viewport + Transport Bar
        TimeGUI::TableNextColumn();
        float controlsH = 74.0f;
        float previewH = Max(160.0f, availH - controlsH - 8.0f);
        DrawPreviewViewport(0.0f, previewH);

        TimeGUI::Spacing();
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
        TimeGUI::SetNextItemWidth(90);
        if (TimeGUI::SliderFloat("Speed##SkelSpeed", &timeScale, 0.1f, 3.0f, "%.1fx"))
            m_Evaluator.SetTimeScale(timeScale);

        if (m_ActiveAsset)
        {
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(120);
            if (TimeGUI::BeginCombo("##SkelAnim", m_SelectedAnimation.c_str()))
            {
                for (const auto &pair : m_ActiveAsset->GetAnimations())
                {
                    if (TimeGUI::Selectable(pair.first.c_str(), m_SelectedAnimation == pair.first))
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
            TimeGUI::SetNextItemWidth(-1.0f);
            if (TimeGUI::SliderFloat("##SkelTime", &m_CurrentTime, 0.0f, duration, "Time: %.2f s"))
            {
                m_IsPlaying = false;
                m_Evaluator.ClearTracks();
                m_Evaluator.EvaluateAtTime(clip, m_CurrentTime, TEMatrix4(1.0f));
            }
        }

        // Right Column: Visual Bone Hierarchy Tree + Details Card
        TimeGUI::TableNextColumn();
        EditorUtils::DrawSectionHeader("BONE HIERARCHY");
        float treeH = Max(120.0f, availH * 0.50f);
        TimeGUI::BeginChild("##SkelBoneHierarchyTree", TEVector2(0, treeH), true);
        if (m_ActiveAsset)
        {
            const auto &bones = m_ActiveAsset->GetHierarchy().GetBones();
            TEArray<int> roots;
            for (size_t i = 0; i < bones.Num(); ++i)
            {
                if (bones[i].ParentIndex < 0)
                    roots.Add(TECast<int>(i));
            }
            for (size_t r = 0; r < roots.Num(); ++r)
                DrawBoneTreeRecursive(roots[r], 0, (r + 1 == roots.Num()));
        }
        TimeGUI::EndChild();

        TimeGUI::Spacing();
        DrawSelectedBoneDetails();

        TimeGUI::EndTable();
    }
}

void SkeletalAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Skeletal2DPlugin/PluginIcon", min, max);
}

#include "SkeletalAnimationEditorMode.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "EditorUtils.hpp"
#include "Input.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include "Project/Project.hpp"
#include "ShortcutManager.hpp"
#include "Texture.hpp"
#include "Utils/TEFileSystem.hpp"

TEString SkeletalAnimationEditorMode::s_PendingOpenAssetPath;

namespace
{
static constexpr float PI_F = 3.14159265358979323846f;
static constexpr float RAD2DEG = 180.0f / PI_F;
static constexpr float DEG2RAD = PI_F / 180.0f;

static void SortSlotsByDrawOrder(const TEMap<TEString, SkinSlot> &slots, TEArray<const SkinSlot *> &outSorted)
{
    outSorted.Clear();
    for (const auto &pair : slots)
        outSorted.Add(&pair.second);

    for (size_t i = 1; i < outSorted.Num(); ++i)
    {
        const SkinSlot *cur = outSorted[i];
        size_t j = i;
        while (j > 0 && outSorted[j - 1]->DrawOrder > cur->DrawOrder)
        {
            outSorted[j] = outSorted[j - 1];
            --j;
        }
        outSorted[j] = cur;
    }
}

static bool IsAncestorBone(const BoneHierarchy &hierarchy, int potentialAncestor, int boneIndex)
{
    int cur = boneIndex;
    int guard = 0;
    while (cur >= 0 && guard < 256)
    {
        if (cur == potentialAncestor)
            return true;
        const BoneNode *node = hierarchy.GetBone(cur);
        cur = node ? node->ParentIndex : -1;
        ++guard;
    }
    return false;
}

static unsigned int ColorToU32(const TEColor &c)
{
    unsigned int r = TECast<unsigned int>(Clamp(c.r, 0.0f, 1.0f) * 255.0f);
    unsigned int g = TECast<unsigned int>(Clamp(c.g, 0.0f, 1.0f) * 255.0f);
    unsigned int b = TECast<unsigned int>(Clamp(c.b, 0.0f, 1.0f) * 255.0f);
    unsigned int a = TECast<unsigned int>(Clamp(c.a, 0.0f, 1.0f) * 255.0f);
    return TIMEGUI_COL32(r, g, b, a);
}

static const char *CurveLabel(EasingCurve c)
{
    switch (c)
    {
    case EasingCurve::EaseIn:
        return "EaseIn";
    case EasingCurve::EaseOut:
        return "EaseOut";
    case EasingCurve::EaseInOut:
        return "EaseInOut";
    case EasingCurve::Stepped:
        return "Stepped";
    case EasingCurve::Linear:
    default:
        return "Linear";
    }
}
} // namespace

void SkeletalAnimationEditorMode::QueueOpenAssetPath(const TEString &path) { s_PendingOpenAssetPath = path; }

SkeletalAnimationEditorMode::SkeletalAnimationEditorMode() {}

void SkeletalAnimationEditorMode::OnEnter()
{
    TE_CORE_INFO("[SkeletalAnimationEditorMode] Entering Skeletal 2D Studio Mode...");
    m_TextureCache.Clear();

    if (!s_PendingOpenAssetPath.IsEmpty())
    {
        TEString pathToOpen = s_PendingOpenAssetPath;
        s_PendingOpenAssetPath.Clear();
        if (LoadAssetFromPath(pathToOpen))
            return;
    }

    if (!m_ActiveAsset)
        NewRig();
    else
        SyncEvaluatorFromAsset(true);
}

void SkeletalAnimationEditorMode::OnExit()
{
    TE_CORE_INFO("[SkeletalAnimationEditorMode] Exiting Skeletal 2D Studio Mode...");
    m_IsPlaying = false;
}

void SkeletalAnimationEditorMode::NewRig()
{
    m_ActiveAsset = CreateRef<SkeletalDataAsset>();
    m_ActiveAsset->SetName("NewSkeleton");
    m_ActiveAssetPath.Clear();
    m_IsDirty = false;
    m_TextureCache.Clear();
    m_SlotTextureHandles.Clear();
    m_PickerTexHandle = 0;
    m_PickerTexRef = nullptr;
    m_LastSyncedPickerBoneIndex = -2;

    // Seed default root & torso bones
    BoneTransform rootPose;
    rootPose.Position = {0.0f, -50.0f};
    rootPose.Rotation = 0.0f;
    rootPose.Scale = {1.0f, 1.0f};
    int rootIdx = m_ActiveAsset->GetHierarchy().AddBone("root", -1, rootPose, 50.0f);

    BoneTransform torsoPose;
    torsoPose.Position = {0.0f, 50.0f};
    torsoPose.Rotation = 0.0f;
    torsoPose.Scale = {1.0f, 1.0f};
    m_ActiveAsset->GetHierarchy().AddBone("torso", rootIdx, torsoPose, 60.0f);

    m_ActiveAsset->GetHierarchy().CalculateBindPoseMatrices();

    auto idleClip = CreateRef<AnimationClip>();
    idleClip->Name = "idle";
    idleClip->Duration = 1.0f;
    idleClip->IsLooping = true;
    m_ActiveAsset->AddAnimation("idle", idleClip);

    m_SelectedAnimation = "idle";
    m_SelectedBoneIndex = 0;
    m_SelectedIKIndex = -1;
    m_SelectedSocketIndex = -1;
    m_SelectedKey.Clear();
    m_CurrentTime = 0.0f;
    m_IsPlaying = false;

    m_UndoStack.Clear();
    m_RedoStack.Clear();
    SyncEvaluatorFromAsset(true);
    ResetCamera();
    SaveUndoState();
}

void SkeletalAnimationEditorMode::SetActiveAsset(TERef<SkeletalDataAsset> asset)
{
    m_ActiveAsset = asset;
    m_ActiveAssetPath = asset ? asset->GetSourcePath() : TEString();
    m_IsDirty = false;
    m_TextureCache.Clear();
    m_SlotTextureHandles.Clear();
    m_PickerTexHandle = 0;
    m_PickerTexRef = nullptr;
    m_LastSyncedPickerBoneIndex = -2;
    m_SelectedBoneIndex = -1;
    m_SelectedIKIndex = -1;
    m_SelectedSocketIndex = -1;
    m_SelectedKey.Clear();

    if (m_ActiveAsset)
    {
        if (!m_ActiveAsset->GetAnimation(m_SelectedAnimation))
        {
            const auto &anims = m_ActiveAsset->GetAnimations();
            if (!anims.IsEmpty())
                m_SelectedAnimation = anims.begin()->first;
        }
        if (m_ActiveAsset->GetHierarchy().GetBoneCount() > 0)
            m_SelectedBoneIndex = 0;
    }

    m_UndoStack.Clear();
    m_RedoStack.Clear();
    SyncEvaluatorFromAsset(true);
    ResetCamera();
    SaveUndoState();
}

bool SkeletalAnimationEditorMode::LoadAssetFromPath(const TEString &path)
{
    auto asset = CreateRef<SkeletalDataAsset>();
    if (!asset->LoadFromFile(path))
    {
        TE_CORE_ERROR("[SkeletalAnimationEditorMode] Failed to load SkeletalData (.teasset): {0}", path.c_str());
        return false;
    }
    SetActiveAsset(asset);
    m_ActiveAssetPath = path;
    m_IsDirty = false;
    return true;
}

void SkeletalAnimationEditorMode::OpenAssetDialog()
{
    EditorUtils::FileBrowserConfig cfg;
    cfg.Title = "Open Skeletal Rig (.teasset)";
    cfg.ActionButtonText = "Open";
    cfg.InitialDirectory = Project::GetAssetDirectory();
    cfg.FilterExtension = ".teasset";
    cfg.AllowFilenameInput = false;

    EditorUtils::OpenFileBrowser(cfg,
                                 [this](const TEString &selectedPath)
                                 {
                                     if (!selectedPath.IsEmpty())
                                         LoadAssetFromPath(selectedPath);
                                 });
}

void SkeletalAnimationEditorMode::SaveAsset()
{
    if (!m_ActiveAsset)
        return;

    if (m_ActiveAssetPath.IsEmpty())
    {
        SaveAssetAsDialog();
        return;
    }

    if (m_ActiveAsset->SaveToFile(m_ActiveAssetPath))
    {
        m_IsDirty = false;
        TE_CORE_INFO("[SkeletalAnimationEditorMode] Saved skeleton asset to: {0}", m_ActiveAssetPath.c_str());
    }
}

void SkeletalAnimationEditorMode::SaveAssetAsDialog()
{
    if (!m_ActiveAsset)
        return;

    EditorUtils::FileBrowserConfig cfg;
    cfg.Title = "Save / Export Skeletal Rig (.teasset)";
    cfg.ActionButtonText = "Save";
    cfg.InitialDirectory = Project::GetAssetDirectory();
    cfg.DefaultFilename = m_ActiveAsset->GetName() + ".teasset";
    cfg.FilterExtension = ".teasset";
    cfg.AllowFilenameInput = true;

    EditorUtils::OpenFileBrowser(cfg,
                                 [this](const TEString &selectedPath)
                                 {
                                     if (selectedPath.IsEmpty() || !m_ActiveAsset)
                                         return;

                                     TEString finalPath = selectedPath;
                                     if (!finalPath.GetExtension().Equals(".teasset", ESearchCase::IgnoreCase))
                                         finalPath += ".teasset";

                                     if (m_ActiveAsset->SaveToFile(finalPath))
                                     {
                                         m_ActiveAssetPath = finalPath;
                                         m_IsDirty = false;
                                     }
                                 });
}

void SkeletalAnimationEditorMode::RefreshTextureAssets() { m_TextureCache.Clear(); }

void SkeletalAnimationEditorMode::SyncEvaluatorFromAsset(bool reevaluate)
{
    if (!m_ActiveAsset)
        return;

    m_ActiveAsset->GetHierarchy().CalculateBindPoseMatrices();
    m_Evaluator.SetHierarchy(m_ActiveAsset->GetHierarchy());
    m_Evaluator.SetSkinData(m_ActiveAsset->GetDefaultSkin());
    m_Evaluator.SetIKConstraints(m_ActiveAsset->GetIKConstraints());

    if (reevaluate)
    {
        TERef<AnimationClip> clip = GetActiveClip();
        if (m_WorkMode == SkeletalWorkMode::Animate)
        {
            m_Evaluator.EvaluateAtTime(clip, m_CurrentTime, TEMatrix4(1.0f));
        }
        else
        {
            m_Evaluator.EvaluateAtTime(nullptr, 0.0f, TEMatrix4(1.0f));
        }
    }
}

TERef<AnimationClip> SkeletalAnimationEditorMode::GetActiveClip() const
{
    if (!m_ActiveAsset)
        return nullptr;
    return m_ActiveAsset->GetAnimation(m_SelectedAnimation);
}

void SkeletalAnimationEditorMode::SaveUndoState()
{
    if (m_IsUndoingRedoing || !m_ActiveAsset)
        return;

    SkeletalModeState state;
    state.Hierarchy = m_ActiveAsset->GetHierarchy();
    state.ActiveSkin = m_ActiveAsset->GetDefaultSkin();
    state.IKConstraints = m_ActiveAsset->GetIKConstraints();
    state.Sockets = m_ActiveAsset->GetSockets();
    for (const auto &pair : m_ActiveAsset->GetAnimations())
    {
        if (pair.second)
            state.Animations[pair.first] = pair.second->Clone();
    }
    state.SelectedAnimation = m_SelectedAnimation;
    state.SelectedBoneIndex = m_SelectedBoneIndex;
    state.SelectedIKIndex = m_SelectedIKIndex;
    state.SelectedSocketIndex = m_SelectedSocketIndex;
    state.CurrentTime = m_CurrentTime;

    m_UndoStack.Add(state);
    if (m_UndoStack.Num() > 50)
        m_UndoStack.erase(m_UndoStack.begin());
    m_RedoStack.Clear();
}

void SkeletalAnimationEditorMode::Undo()
{
    if (m_UndoStack.Num() <= 1 || !m_ActiveAsset)
        return;

    m_IsUndoingRedoing = true;

    // Push current state onto redo stack
    SkeletalModeState current;
    current.Hierarchy = m_ActiveAsset->GetHierarchy();
    current.ActiveSkin = m_ActiveAsset->GetDefaultSkin();
    current.IKConstraints = m_ActiveAsset->GetIKConstraints();
    current.Sockets = m_ActiveAsset->GetSockets();
    for (const auto &pair : m_ActiveAsset->GetAnimations())
    {
        if (pair.second)
            current.Animations[pair.first] = pair.second->Clone();
    }
    current.SelectedAnimation = m_SelectedAnimation;
    current.SelectedBoneIndex = m_SelectedBoneIndex;
    current.SelectedIKIndex = m_SelectedIKIndex;
    current.SelectedSocketIndex = m_SelectedSocketIndex;
    current.CurrentTime = m_CurrentTime;
    m_RedoStack.Add(current);

    m_UndoStack.pop_back();
    const SkeletalModeState &prev = m_UndoStack.Last();

    m_ActiveAsset->SetHierarchy(prev.Hierarchy);
    m_ActiveAsset->SetDefaultSkin(prev.ActiveSkin);
    m_ActiveAsset->SetIKConstraints(prev.IKConstraints);
    m_ActiveAsset->SetSockets(prev.Sockets);
    m_ActiveAsset->GetAnimationsMutable().Clear();
    for (const auto &pair : prev.Animations)
    {
        if (pair.second)
            m_ActiveAsset->AddAnimation(pair.first, pair.second->Clone());
    }
    m_SelectedAnimation = prev.SelectedAnimation;
    m_SelectedBoneIndex = prev.SelectedBoneIndex;
    m_SelectedIKIndex = prev.SelectedIKIndex;
    m_SelectedSocketIndex = prev.SelectedSocketIndex;
    m_CurrentTime = prev.CurrentTime;
    m_SelectedKey.Clear();

    SyncEvaluatorFromAsset(true);
    m_IsUndoingRedoing = false;
}

void SkeletalAnimationEditorMode::Redo()
{
    if (m_RedoStack.IsEmpty() || !m_ActiveAsset)
        return;

    m_IsUndoingRedoing = true;

    SkeletalModeState next = m_RedoStack.Last();
    m_RedoStack.pop_back();
    m_UndoStack.Add(next);

    m_ActiveAsset->SetHierarchy(next.Hierarchy);
    m_ActiveAsset->SetDefaultSkin(next.ActiveSkin);
    m_ActiveAsset->SetIKConstraints(next.IKConstraints);
    m_ActiveAsset->SetSockets(next.Sockets);
    m_ActiveAsset->GetAnimationsMutable().Clear();
    for (const auto &pair : next.Animations)
    {
        if (pair.second)
            m_ActiveAsset->AddAnimation(pair.first, pair.second->Clone());
    }
    m_SelectedAnimation = next.SelectedAnimation;
    m_SelectedBoneIndex = next.SelectedBoneIndex;
    m_SelectedIKIndex = next.SelectedIKIndex;
    m_SelectedSocketIndex = next.SelectedSocketIndex;
    m_CurrentTime = next.CurrentTime;
    m_SelectedKey.Clear();

    SyncEvaluatorFromAsset(true);
    m_IsUndoingRedoing = false;
}

void SkeletalAnimationEditorMode::CreateBone(const TEString &name, int parentIndex, const TEVector2 &startPos,
                                             const TEVector2 &endPos)
{
    if (!m_ActiveAsset)
        return;

    auto &hierarchy = m_ActiveAsset->GetHierarchy();
    float dx = endPos.x - startPos.x;
    float dy = endPos.y - startPos.y;
    float length = Hypot(dx, dy);
    if (length < 10.0f)
        length = 45.0f;

    float worldRot = Atan2(dy, dx);
    BoneTransform restPose;
    restPose.Scale = {1.0f, 1.0f};

    if (parentIndex >= 0)
    {
        const BoneNode *parent = hierarchy.GetBone(parentIndex);
        if (parent)
        {
            TEVector2 pWorld(parent->WorldMatrix[3][0], parent->WorldMatrix[3][1]);
            float pRot = Atan2(parent->WorldMatrix[0][1], parent->WorldMatrix[0][0]);
            TEVector2 rel = startPos - pWorld;
            float cosP = Cos(-pRot);
            float sinP = Sin(-pRot);
            restPose.Position = TEVector2(rel.x * cosP - rel.y * sinP, rel.x * sinP + rel.y * cosP);
            restPose.Rotation = IKConstraintSolver::WrapAngle(worldRot - pRot);
        }
    }
    else
    {
        restPose.Position = startPos;
        restPose.Rotation = worldRot;
    }

    int newIdx = hierarchy.AddBone(name, parentIndex, restPose, length);
    m_SelectedBoneIndex = newIdx;
    m_SelectedIKIndex = -1;
    m_SelectedSocketIndex = -1;
    MarkDirty();
    SyncEvaluatorFromAsset(true);
    SaveUndoState();
}

void SkeletalAnimationEditorMode::DeleteBone(int boneIndex)
{
    if (!m_ActiveAsset || boneIndex < 0 || boneIndex >= TECast<int>(m_ActiveAsset->GetHierarchy().GetBoneCount()))
        return;

    auto &bones = m_ActiveAsset->GetHierarchy().GetBones();
    bones.erase(bones.begin() + boneIndex);

    for (size_t i = 0; i < bones.Num(); ++i)
    {
        bones[i].Index = TECast<int>(i);
        if (bones[i].ParentIndex == boneIndex)
            bones[i].ParentIndex = -1;
        else if (bones[i].ParentIndex > boneIndex)
            bones[i].ParentIndex -= 1;
    }

    // Re-index slots
    auto &slots = m_ActiveAsset->GetDefaultSkin().Slots;
    for (auto &pair : slots)
    {
        if (pair.second.BoneIndex == boneIndex)
            pair.second.BoneIndex = -1;
        else if (pair.second.BoneIndex > boneIndex)
            pair.second.BoneIndex -= 1;
    }

    // Clean up sockets referencing deleted bone
    auto &sockets = m_ActiveAsset->GetSockets();
    for (int i = TECast<int>(sockets.Num()) - 1; i >= 0; --i)
    {
        if (sockets[i].BoneIndex == boneIndex)
            sockets.erase(sockets.begin() + i);
        else if (sockets[i].BoneIndex > boneIndex)
            sockets[i].BoneIndex -= 1;
    }

    // Clean up IK chains referencing deleted bone
    auto &iks = m_ActiveAsset->GetIKConstraints();
    for (int i = TECast<int>(iks.Num()) - 1; i >= 0; --i)
    {
        if (iks[i].TargetBoneIndex == boneIndex)
            iks[i].TargetBoneIndex = -1;
        else if (iks[i].TargetBoneIndex > boneIndex)
            iks[i].TargetBoneIndex -= 1;

        for (int c = TECast<int>(iks[i].ChainBoneIndices.Num()) - 1; c >= 0; --c)
        {
            if (iks[i].ChainBoneIndices[c] == boneIndex)
                iks[i].ChainBoneIndices.erase(iks[i].ChainBoneIndices.begin() + c);
            else if (iks[i].ChainBoneIndices[c] > boneIndex)
                iks[i].ChainBoneIndices[c] -= 1;
        }
        if (iks[i].ChainBoneIndices.Num() == 0)
            iks.erase(iks.begin() + i);
    }

    m_SelectedBoneIndex = -1;
    m_SelectedIKIndex = -1;
    m_SelectedSocketIndex = -1;
    MarkDirty();
    SyncEvaluatorFromAsset(true);
    SaveUndoState();
}

void SkeletalAnimationEditorMode::AttachTextureToSelectedBone(const TEString &texturePath)
{
    if (!m_ActiveAsset || m_SelectedBoneIndex < 0 || texturePath.IsEmpty())
        return;

    BoneNode *bone = m_ActiveAsset->GetHierarchy().GetBone(m_SelectedBoneIndex);
    if (!bone)
        return;

    SkinData &skin = m_ActiveAsset->GetDefaultSkin();
    TEString slotName = bone->Name + "_slot";

    SkinSlot slot;
    auto existingIt = skin.Slots.find(slotName);
    if (existingIt != skin.Slots.end())
    {
        slot = existingIt->second;
    }
    else
    {
        slot.Index = TECast<int>(skin.Slots.size());
        slot.Name = slotName;
        slot.BoneIndex = m_SelectedBoneIndex;
        slot.DrawOrder = TECast<int>(skin.Slots.size());
    }

    TEString attachName = bone->Name + "_tex";
    slot.ActiveAttachmentName = attachName;

    SkinAttachment attach;
    auto attIt = slot.Attachments.find(attachName);
    if (attIt != slot.Attachments.end())
        attach = attIt->second;
    else
    {
        attach.Name = attachName;
        attach.Type = AttachmentType::Region;
        attach.Size = {Max(32.0f, bone->Length), Max(32.0f, bone->Length)};
        attach.Offset = {bone->Length * 0.5f, 0.0f};
    }
    attach.Path = texturePath;
    attach.Texture = ResolveTextureCached(texturePath);

    slot.Attachments[attachName] = attach;
    skin.Slots[slotName] = slot;

    MarkDirty();
    SyncEvaluatorFromAsset(true);
    SaveUndoState();
}

int SkeletalAnimationEditorMode::CreateIKFromSelectedBone(int chainLength)
{
    if (!m_ActiveAsset)
        return -1;

    auto &hierarchy = m_ActiveAsset->GetHierarchy();
    if (hierarchy.GetBoneCount() == 0)
        return -1;

    int tipIdx = (m_SelectedBoneIndex >= 0) ? m_SelectedBoneIndex : TECast<int>(hierarchy.GetBoneCount() - 1);
    TEArray<int> reversed;
    int cur = tipIdx;
    while (cur >= 0 && TECast<int>(reversed.Num()) < chainLength)
    {
        reversed.Add(cur);
        const BoneNode *node = hierarchy.GetBone(cur);
        cur = node ? node->ParentIndex : -1;
    }

    IKConstraint ik;
    ik.Name = "ik_" + TEString::FromInt(TECast<int>(m_ActiveAsset->GetIKConstraints().Num()));
    for (int i = TECast<int>(reversed.Num()) - 1; i >= 0; --i)
        ik.ChainBoneIndices.Add(reversed[i]);

    const BoneNode *tipBone = hierarchy.GetBone(tipIdx);
    if (tipBone)
    {
        TEVector2 start = IKConstraintSolver::GetBoneWorldPos(*tipBone);
        float angle = IKConstraintSolver::GetBoneWorldAngle(*tipBone);
        ik.TargetPosition = start + TEVector2(Cos(angle), Sin(angle)) * tipBone->Length;
    }

    m_ActiveAsset->GetIKConstraints().Add(ik);
    int idx = TECast<int>(m_ActiveAsset->GetIKConstraints().Num()) - 1;
    m_SelectedIKIndex = idx;
    m_SelectedSocketIndex = -1;
    MarkDirty();
    SyncEvaluatorFromAsset(true);
    SaveUndoState();
    return idx;
}

void SkeletalAnimationEditorMode::DeleteIKConstraint(int ikIndex)
{
    if (!m_ActiveAsset || ikIndex < 0 || ikIndex >= TECast<int>(m_ActiveAsset->GetIKConstraints().Num()))
        return;

    m_ActiveAsset->GetIKConstraints().erase(m_ActiveAsset->GetIKConstraints().begin() + ikIndex);
    m_SelectedIKIndex = -1;
    m_SelectedKey.Clear();
    MarkDirty();
    SyncEvaluatorFromAsset(true);
    SaveUndoState();
}

int SkeletalAnimationEditorMode::CreateSocketOnSelectedBone()
{
    if (!m_ActiveAsset || m_ActiveAsset->GetHierarchy().GetBoneCount() == 0)
        return -1;

    int boneIdx = (m_SelectedBoneIndex >= 0) ? m_SelectedBoneIndex : 0;
    const BoneNode *bone = m_ActiveAsset->GetHierarchy().GetBone(boneIdx);

    BoneSocketDef sk;
    sk.Name = "socket_" + TEString::FromInt(TECast<int>(m_ActiveAsset->GetSockets().Num()));
    sk.BoneIndex = boneIdx;
    sk.LocalOffset = TEVector2(bone ? bone->Length : 20.0f, 0.0f);
    sk.LocalRotation = 0.0f;

    m_ActiveAsset->GetSockets().Add(sk);
    int idx = TECast<int>(m_ActiveAsset->GetSockets().Num()) - 1;
    m_SelectedSocketIndex = idx;
    m_SelectedIKIndex = -1;
    MarkDirty();
    SaveUndoState();
    return idx;
}

void SkeletalAnimationEditorMode::DeleteSocket(int socketIndex)
{
    if (!m_ActiveAsset || socketIndex < 0 || socketIndex >= TECast<int>(m_ActiveAsset->GetSockets().Num()))
        return;

    m_ActiveAsset->GetSockets().erase(m_ActiveAsset->GetSockets().begin() + socketIndex);
    m_SelectedSocketIndex = -1;
    MarkDirty();
    SaveUndoState();
}

void SkeletalAnimationEditorMode::InsertBoneKey(int boneIndex, SelectedKeyChannel channel)
{
    if (!m_ActiveAsset || boneIndex < 0)
        return;
    TERef<AnimationClip> clip = GetActiveClip();
    if (!clip)
        return;

    const BoneNode *evalBone = m_Evaluator.GetHierarchy().GetBone(boneIndex);
    const BoneNode *restBone = m_ActiveAsset->GetHierarchy().GetBone(boneIndex);
    const BoneNode *src = evalBone ? evalBone : restBone;
    if (!src)
        return;

    BoneTimeline *tl = clip->FindOrCreateBoneTimeline(boneIndex, src->Name);
    if (channel == SelectedKeyChannel::Translation)
        BoneTimeline::SetOrInsertKey(tl->TranslationKeys, m_CurrentTime, src->LocalPose.Position);
    else if (channel == SelectedKeyChannel::Rotation)
        BoneTimeline::SetOrInsertKey(tl->RotationKeys, m_CurrentTime, src->LocalPose.Rotation);
    else if (channel == SelectedKeyChannel::Scale)
        BoneTimeline::SetOrInsertKey(tl->ScaleKeys, m_CurrentTime, src->LocalPose.Scale);

    MarkDirty();
    SaveUndoState();
}

void SkeletalAnimationEditorMode::InsertIKMixKey(int ikIndex)
{
    if (!m_ActiveAsset || ikIndex < 0 || ikIndex >= TECast<int>(m_ActiveAsset->GetIKConstraints().Num()))
        return;
    TERef<AnimationClip> clip = GetActiveClip();
    if (!clip)
        return;

    const IKConstraint &ik = m_ActiveAsset->GetIKConstraints()[ikIndex];
    IKTimeline *tl = clip->FindOrCreateIKTimeline(ik.Name);
    BoneTimeline::SetOrInsertKey(tl->MixKeys, m_CurrentTime, ik.Mix);
    MarkDirty();
    SaveUndoState();
}

void SkeletalAnimationEditorMode::DeleteSelectedKeyframe()
{
    if (!m_SelectedKey.IsValid())
        return;
    TERef<AnimationClip> clip = GetActiveClip();
    if (!clip)
        return;

    if (m_SelectedKey.Channel == SelectedKeyChannel::IKMix)
    {
        IKTimeline *tl = clip->FindIKTimeline(m_SelectedKey.OwnerName);
        if (tl && m_SelectedKey.KeyIndex < TECast<int>(tl->MixKeys.Num()))
            tl->MixKeys.erase(tl->MixKeys.begin() + m_SelectedKey.KeyIndex);
    }
    else
    {
        BoneTimeline *tl = clip->FindBoneTimeline(m_SelectedKey.OwnerName);
        if (tl)
        {
            if (m_SelectedKey.Channel == SelectedKeyChannel::Translation &&
                m_SelectedKey.KeyIndex < TECast<int>(tl->TranslationKeys.Num()))
                tl->TranslationKeys.erase(tl->TranslationKeys.begin() + m_SelectedKey.KeyIndex);
            else if (m_SelectedKey.Channel == SelectedKeyChannel::Rotation &&
                     m_SelectedKey.KeyIndex < TECast<int>(tl->RotationKeys.Num()))
                tl->RotationKeys.erase(tl->RotationKeys.begin() + m_SelectedKey.KeyIndex);
            else if (m_SelectedKey.Channel == SelectedKeyChannel::Scale &&
                     m_SelectedKey.KeyIndex < TECast<int>(tl->ScaleKeys.Num()))
                tl->ScaleKeys.erase(tl->ScaleKeys.begin() + m_SelectedKey.KeyIndex);
        }
    }

    m_SelectedKey.Clear();
    MarkDirty();
    SyncEvaluatorFromAsset(true);
    SaveUndoState();
}

bool SkeletalAnimationEditorMode::OnShortcut(const TEString &shortcutId)
{
    if (shortcutId == "Undo")
    {
        Undo();
        return true;
    }
    if (shortcutId == "Redo")
    {
        Redo();
        return true;
    }
    if (shortcutId == "Save")
    {
        SaveAsset();
        return true;
    }
    if (shortcutId == "Delete")
    {
        if (m_SelectedKey.IsValid())
        {
            DeleteSelectedKeyframe();
            return true;
        }
        if (m_SelectedBoneIndex >= 0)
        {
            DeleteBone(m_SelectedBoneIndex);
            return true;
        }
    }
    return false;
}

void SkeletalAnimationEditorMode::OnUpdate(float dt)
{
    if (!m_ActiveAsset)
        return;

    if (m_IsPlaying)
    {
        m_WorkMode = SkeletalWorkMode::Animate;
        TERef<AnimationClip> clip = GetActiveClip();
        if (clip && clip->Duration > 0.0f)
        {
            m_CurrentTime += dt * m_PlaybackSpeed;
            if (m_Loop)
            {
                while (m_CurrentTime >= clip->Duration)
                    m_CurrentTime -= clip->Duration;
            }
            else if (m_CurrentTime >= clip->Duration)
            {
                m_CurrentTime = clip->Duration;
                m_IsPlaying = false;
            }
        }
    }

    TERef<AnimationClip> clip = GetActiveClip();
    if (m_WorkMode == SkeletalWorkMode::Animate)
        m_Evaluator.EvaluateAtTime(clip, m_CurrentTime, TEMatrix4(1.0f));
    else
        m_Evaluator.EvaluateAtTime(nullptr, 0.0f, TEMatrix4(1.0f));
}

TERef<Texture> SkeletalAnimationEditorMode::ResolveTextureCached(const TEString &path, AssetHandle handle)
{
    if (path.IsEmpty() && handle == 0)
        return nullptr;

    if (!path.IsEmpty())
    {
        auto it = m_TextureCache.find(path);
        if (it != m_TextureCache.end())
            return it->second;
    }

    TERef<Texture> tex = nullptr;
    if (handle != 0)
        tex = AssetManager::GetAsset<Texture>(handle);
    if (!tex && !path.IsEmpty() && TEFileSystem::Exists(path))
    {
        tex = CreateRef<Texture>();
        if (!tex->LoadFromFile(path))
            tex = nullptr;
    }

    if (tex && !path.IsEmpty())
        m_TextureCache[path] = tex;
    return tex;
}

TEVector2 SkeletalAnimationEditorMode::ScreenToCanvas(const TEVector2 &screenPos, const TEVector2 &canvasOrigin,
                                                      const TEVector2 &canvasSize) const
{
    TEVector2 center = canvasOrigin + canvasSize * 0.5f;
    return (screenPos - center) / m_CanvasZoom - m_CanvasPan;
}

TEVector2 SkeletalAnimationEditorMode::CanvasToScreen(const TEVector2 &canvasPos, const TEVector2 &canvasOrigin,
                                                      const TEVector2 &canvasSize) const
{
    TEVector2 center = canvasOrigin + canvasSize * 0.5f;
    return center + (canvasPos + m_CanvasPan) * m_CanvasZoom;
}

int SkeletalAnimationEditorMode::PickBoneAtPosition(const BoneHierarchy &poseHierarchy, const TEVector2 &canvasPos,
                                                    float tolerance) const
{
    const auto &bones = poseHierarchy.GetBones();
    int bestIdx = -1;
    float bestDist = tolerance;
    for (int i = TECast<int>(bones.Num()) - 1; i >= 0; --i)
    {
        const auto &bone = bones[i];
        TEVector2 bStart = IKConstraintSolver::GetBoneWorldPos(bone);
        float angle = IKConstraintSolver::GetBoneWorldAngle(bone);
        TEVector2 bTip = bStart + TEVector2(Cos(angle), Sin(angle)) * bone.Length;

        float dist = SkeletalGizmoHelper::PointToSegmentDist(canvasPos, bStart, bTip);
        if (dist <= bestDist)
        {
            bestDist = dist;
            bestIdx = i;
        }
    }
    return bestIdx;
}

int SkeletalAnimationEditorMode::PickIKTargetAtPosition(const BoneHierarchy &poseHierarchy, const TEVector2 &canvasPos,
                                                        float tolerance) const
{
    if (!m_ActiveAsset)
        return -1;
    const auto &iks = m_ActiveAsset->GetIKConstraints();
    for (int i = 0; i < TECast<int>(iks.Num()); ++i)
    {
        TEVector2 tPos = IKConstraintSolver::GetTargetWorldPosition(poseHierarchy, iks[i]);
        if (Hypot(canvasPos.x - tPos.x, canvasPos.y - tPos.y) <= tolerance)
            return i;
    }
    return -1;
}

int SkeletalAnimationEditorMode::PickSocketAtPosition(const BoneHierarchy &poseHierarchy, const TEVector2 &canvasPos,
                                                      float tolerance) const
{
    if (!m_ActiveAsset)
        return -1;
    const auto &sockets = m_ActiveAsset->GetSockets();
    for (int i = 0; i < TECast<int>(sockets.Num()); ++i)
    {
        const BoneNode *bone = poseHierarchy.GetBone(sockets[i].BoneIndex);
        if (!bone)
            continue;
        TEVector4 wp = bone->WorldMatrix * TEVector4(sockets[i].LocalOffset.x, sockets[i].LocalOffset.y, 0.0f, 1.0f);
        if (Hypot(canvasPos.x - wp.x, canvasPos.y - wp.y) <= tolerance)
            return i;
    }
    return -1;
}

float SkeletalAnimationEditorMode::GetMinZoomForCanvas(const TEVector2 &canvasSize) const
{
    if (canvasSize.x <= 10.0f || canvasSize.y <= 10.0f)
        return 0.5f;
    float pad = 28.0f;
    float zx = Max(1.0f, canvasSize.x - pad) / m_StageSize.x;
    float zy = Max(1.0f, canvasSize.y - pad) / m_StageSize.y;
    return Clamp(Min(zx, zy), 0.1f, 4.0f);
}

void SkeletalAnimationEditorMode::ResetCamera()
{
    m_CanvasPan = TEVector2(0.0f, 0.0f);
    m_NeedsInitialFrame = true;
    m_CanvasZoom = GetMinZoomForCanvas(m_LastCanvasSize);
}

void SkeletalAnimationEditorMode::FrameStage()
{
    m_CanvasZoom = GetMinZoomForCanvas(m_LastCanvasSize);
    m_CanvasPan = TEVector2(0.0f, 0.0f);
    m_NeedsInitialFrame = false;
}

void SkeletalAnimationEditorMode::ClampCamera()
{
    float minZoom = GetMinZoomForCanvas(m_LastCanvasSize);
    m_CanvasZoom = Clamp(m_CanvasZoom, minZoom, 4.0f);

    // At full-stage zoom out, lock stage dead-center (0, 0).
    // As you zoom in past the stage edges, smoothly unlock panning inside the stage.
    float halfStageW = m_StageSize.x * 0.5f;
    float halfStageH = m_StageSize.y * 0.5f;
    float halfViewW = (m_LastCanvasSize.x * 0.5f) / m_CanvasZoom;
    float halfViewH = (m_LastCanvasSize.y * 0.5f) / m_CanvasZoom;

    float maxPanX = Max(0.0f, halfStageW - halfViewW + 16.0f / m_CanvasZoom);
    float maxPanY = Max(0.0f, halfStageH - halfViewH + 16.0f / m_CanvasZoom);
    m_CanvasPan.x = Clamp(m_CanvasPan.x, -maxPanX, maxPanX);
    m_CanvasPan.y = Clamp(m_CanvasPan.y, -maxPanY, maxPanY);
}

void SkeletalAnimationEditorMode::SyncTexturePickerForSelectedBone()
{
    if (m_SelectedBoneIndex == m_LastSyncedPickerBoneIndex)
        return;

    m_LastSyncedPickerBoneIndex = m_SelectedBoneIndex;
    m_PickerTexHandle = 0;
    m_PickerTexRef = nullptr;

    if (!m_ActiveAsset || m_SelectedBoneIndex < 0)
        return;

    const BoneNode *bone = m_ActiveAsset->GetHierarchy().GetBone(m_SelectedBoneIndex);
    if (!bone)
        return;

    TEString slotName = bone->Name + "_slot";
    auto hIt = m_SlotTextureHandles.find(slotName);
    if (hIt != m_SlotTextureHandles.end())
        m_PickerTexHandle = hIt->second;

    auto slotIt = m_ActiveAsset->GetDefaultSkin().Slots.find(slotName);
    if (slotIt != m_ActiveAsset->GetDefaultSkin().Slots.end())
    {
        auto attIt = slotIt->second.Attachments.find(slotIt->second.ActiveAttachmentName);
        if (attIt != slotIt->second.Attachments.end())
            m_PickerTexRef = attIt->second.Texture ? attIt->second.Texture : ResolveTextureCached(attIt->second.Path);
    }
}

void SkeletalAnimationEditorMode::RenderStage(TimeGUI::TimeGUIDrawList &dl, const TEVector2 &canvasOrigin,
                                              const TEVector2 &canvasSize)
{
    // Subtle dark slate backdrop filling the entire viewport (TIMEGUI_COL32 = R, G, B, A)
    dl.AddRectFilled(canvasOrigin, canvasOrigin + canvasSize, TIMEGUI_COL32(11, 17, 30, 255));

    // Bounded animation stage centered at world (0, 0)
    TEVector2 half = m_StageSize * 0.5f;
    TEVector2 stageMin = CanvasToScreen(TEVector2(-half.x, -half.y), canvasOrigin, canvasSize);
    TEVector2 stageMax = CanvasToScreen(TEVector2(half.x, half.y), canvasOrigin, canvasSize);

    // Stage interior fill
    dl.AddRectFilled(stageMin, stageMax, TIMEGUI_COL32(17, 24, 39, 255));

    // Clipped interior grid lines inside the stage only
    dl.PushClipRect(stageMin, stageMax, true);

    float minorStep = 32.0f;
    float majorStep = 128.0f;

    // Only draw minor grid if spaced comfortably on screen
    if (minorStep * m_CanvasZoom >= 10.0f)
    {
        for (float x = -half.x; x <= half.x; x += minorStep)
        {
            TEVector2 p0 = CanvasToScreen(TEVector2(x, -half.y), canvasOrigin, canvasSize);
            TEVector2 p1 = CanvasToScreen(TEVector2(x, half.y), canvasOrigin, canvasSize);
            dl.AddLine(p0, p1, TIMEGUI_COL32(255, 255, 255, 22), 1.0f);
        }
        for (float y = -half.y; y <= half.y; y += minorStep)
        {
            TEVector2 p0 = CanvasToScreen(TEVector2(-half.x, y), canvasOrigin, canvasSize);
            TEVector2 p1 = CanvasToScreen(TEVector2(half.x, y), canvasOrigin, canvasSize);
            dl.AddLine(p0, p1, TIMEGUI_COL32(255, 255, 255, 22), 1.0f);
        }
    }

    for (float x = -half.x; x <= half.x; x += majorStep)
    {
        TEVector2 p0 = CanvasToScreen(TEVector2(x, -half.y), canvasOrigin, canvasSize);
        TEVector2 p1 = CanvasToScreen(TEVector2(x, half.y), canvasOrigin, canvasSize);
        dl.AddLine(p0, p1, TIMEGUI_COL32(100, 116, 139, 70), 1.0f);
    }
    for (float y = -half.y; y <= half.y; y += majorStep)
    {
        TEVector2 p0 = CanvasToScreen(TEVector2(-half.x, y), canvasOrigin, canvasSize);
        TEVector2 p1 = CanvasToScreen(TEVector2(half.x, y), canvasOrigin, canvasSize);
        dl.AddLine(p0, p1, TIMEGUI_COL32(100, 116, 139, 70), 1.0f);
    }

    // Ground/origin axes (X red-tinted, Y green-tinted)
    TEVector2 originScreen = CanvasToScreen(TEVector2(0.0f, 0.0f), canvasOrigin, canvasSize);
    dl.AddLine(TEVector2(stageMin.x, originScreen.y), TEVector2(stageMax.x, originScreen.y),
               TIMEGUI_COL32(239, 68, 68, 150), 1.5f);
    dl.AddLine(TEVector2(originScreen.x, stageMin.y), TEVector2(originScreen.x, stageMax.y),
               TIMEGUI_COL32(34, 197, 94, 150), 1.5f);
    dl.AddCircle(originScreen, 5.0f, TIMEGUI_COL32(255, 255, 255, 180), 12, 1.2f);

    dl.PopClipRect();

    // Stage border & subtle dimension tag
    dl.AddRect(stageMin, stageMax, TIMEGUI_COL32(71, 85, 105, 255), 0.0f, 0, 1.5f);
    TEString dimLabel =
        "STAGE " + TEString::FromInt(TECast<int>(m_StageSize.x)) + "x" + TEString::FromInt(TECast<int>(m_StageSize.y));
    dl.AddText(TEVector2(stageMin.x + 6.0f, stageMin.y - 16.0f), TIMEGUI_COL32(148, 163, 184, 255), dimLabel.c_str());
}

void SkeletalAnimationEditorMode::OnTimeGUIRender()
{
    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(6, 6));
    TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameRounding, 5.0f);
    TimeGUI::PushStyleVar(TimeGUIStyleVar_ItemSpacing, TEVector2(6, 4));

    TimeGUI::SetNextWindowDockID(TimeGUI::GetID("MyDockSpace"), TimeGUICond_Always);
    TimeGUI::Begin(GetWorkspaceWindowName().c_str(), nullptr,
                   TimeGUIWindowFlags_NoCollapse | TimeGUIWindowFlags_NoMove | TimeGUIWindowFlags_NoScrollbar |
                       TimeGUIWindowFlags_NoScrollWithMouse);

    DrawTopHeader();
    TimeGUI::Separator();

    // Hard-constrain top studio area and bottom timeline dock inside explicit child windows
    // so the timeline is ALWAYS docked visibly below the canvas.
    float totalAvailHeight = TimeGUI::GetContentRegionAvail().y;
    float timelineHeight = Clamp(totalAvailHeight * 0.28f, 170.0f, 230.0f);
    float mainAreaHeight = Max(160.0f, totalAvailHeight - timelineHeight - 10.0f);

    TimeGUI::BeginChild("##StudioMainArea", TEVector2(0, mainAreaHeight), false,
                        TimeGUIWindowFlags_NoScrollbar | TimeGUIWindowFlags_NoScrollWithMouse);
    if (TimeGUI::BeginTable("##StudioLayout", 3, TimeGUITableFlags_Resizable | TimeGUITableFlags_BordersInnerV,
                            TEVector2(0, mainAreaHeight)))
    {
        TimeGUI::TableSetupColumn("Tools", TimeGUITableColumnFlags_WidthFixed, 165.0f);
        TimeGUI::TableSetupColumn("Canvas", TimeGUITableColumnFlags_WidthStretch, 0.65f);
        TimeGUI::TableSetupColumn("Outliner & Inspector", TimeGUITableColumnFlags_WidthFixed, 315.0f);

        TimeGUI::TableNextColumn();
        DrawToolSidebar();

        TimeGUI::TableNextColumn();
        DrawInteractiveCanvas();

        TimeGUI::TableNextColumn();
        DrawOutlinerAndInspector();

        TimeGUI::EndTable();
    }
    TimeGUI::EndChild();

    TimeGUI::Separator();
    DrawTimelineDock(timelineHeight);

    TimeGUI::End();
    TimeGUI::PopStyleVar(3);

    EditorUtils::DrawFileBrowserModal();
}

void SkeletalAnimationEditorMode::DrawTopHeader()
{
    TimeGUI::BeginChild("##TopHeader", TEVector2(0, 38), false, TimeGUIWindowFlags_NoScrollbar);

    // Setup / Animate Mode Toggle (Spine 2D style)
    if (SkeletalGizmoHelper::DrawHighlightIconButton("Setup##ModeSetup", TEVector2(82, 28),
                                                     m_WorkMode == SkeletalWorkMode::Setup, SkeletalIcons::SetupMode))
    {
        m_WorkMode = SkeletalWorkMode::Setup;
        m_IsPlaying = false;
        SyncEvaluatorFromAsset(true);
    }
    TimeGUI::SameLine();
    if (SkeletalGizmoHelper::DrawHighlightIconButton("Animate##ModeAnim", TEVector2(96, 28),
                                                     m_WorkMode == SkeletalWorkMode::Animate,
                                                     SkeletalIcons::AnimateMode))
    {
        m_WorkMode = SkeletalWorkMode::Animate;
        SyncEvaluatorFromAsset(true);
    }

    TimeGUI::SameLine();
    TimeGUI::Spacing();
    TimeGUI::SameLine();

    if (EditorUtils::ButtonWithIcon("New##TopNew", SkeletalIcons::NewRig, TEVector4(0, 0, 0, 0), TEVector2(70, 28)))
        NewRig();
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Open##TopOpen", SkeletalIcons::Open, TEVector2(76, 28)))
        OpenAssetDialog();
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save##TopSave", SkeletalIcons::Save, TEVector2(76, 28)))
        SaveAsset();
    TimeGUI::SameLine();
    if (EditorUtils::ButtonWithIcon("Export##TopExport", SkeletalIcons::Export, TEVector4(0, 0, 0, 0),
                                    TEVector2(86, 28)))
        SaveAssetAsDialog();

    TimeGUI::SameLine();
    TimeGUI::Spacing();
    TimeGUI::SameLine();

    if (EditorUtils::ButtonWithIcon("Undo##TopUndo", SkeletalIcons::Undo, TEVector4(0, 0, 0, 0), TEVector2(72, 28)))
        Undo();
    TimeGUI::SameLine();
    if (EditorUtils::ButtonWithIcon("Redo##TopRedo", SkeletalIcons::Redo, TEVector4(0, 0, 0, 0), TEVector2(72, 28)))
        Redo();

    TimeGUI::SameLine();
    if (TimeGUI::Button("Frame (F)##TopFrame", TEVector2(82, 28)))
        FrameStage();
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Center and fit the animation stage in view (F / Home)");

    // Editable Rig Name + Dirty Indicator
    if (m_ActiveAsset)
    {
        TimeGUI::SameLine();
        TimeGUI::Spacing();
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(150.0f);
        TEString nameBuf = m_ActiveAsset->GetName();
        if (TimeGUI::InputText("##RigNameTop", nameBuf))
        {
            m_ActiveAsset->SetName(nameBuf);
            MarkDirty();
        }
        if (m_IsDirty)
        {
            TimeGUI::SameLine();
            TimeGUI::TextColored(TEVector4(1.0f, 0.78f, 0.25f, 1.0f), "* Unsaved");
        }
    }

    TimeGUI::EndChild();
}

void SkeletalAnimationEditorMode::DrawToolSidebar()
{
    TimeGUI::BeginChild("##ToolSidebar", TEVector2(0, 0), true);
    EditorUtils::DrawSectionHeader("STUDIO TOOLS");

    auto ToolBtn = [&](const char *label, const char *tooltip, const char *iconKey, SkeletalEditorTool tool,
                       SkeletalGizmoMode gzMode = SkeletalGizmoMode::None)
    {
        bool active = (m_ActiveTool == tool);
        if (SkeletalGizmoHelper::DrawHighlightIconButton(label, TEVector2(-1, 30), active, iconKey))
        {
            m_ActiveTool = tool;
            m_GizmoState.Mode = gzMode;
        }
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip(tooltip);
    };

    ToolBtn("Select (Q)##ToolSel", "Select bones, IK targets, or sockets", SkeletalIcons::Select,
            SkeletalEditorTool::Select, SkeletalGizmoMode::None);
    ToolBtn("Create Bone (B)##ToolBone", "Click-drag on canvas to create parent-child bones", SkeletalIcons::CreateBone,
            SkeletalEditorTool::CreateBone, SkeletalGizmoMode::None);
    ToolBtn("Translate (W)##ToolMove", "Translate selected bone or IK target", SkeletalIcons::Translate,
            SkeletalEditorTool::Translate, SkeletalGizmoMode::Translate);
    ToolBtn("Rotate (E)##ToolRot", "Rotate selected bone (hold Shift to snap 15 deg)", SkeletalIcons::Rotate,
            SkeletalEditorTool::Rotate, SkeletalGizmoMode::Rotate);
    ToolBtn("Scale (R)##ToolScale", "Scale selected bone", SkeletalIcons::Scale, SkeletalEditorTool::Scale,
            SkeletalGizmoMode::Scale);

    TimeGUI::Separator();
    if (EditorUtils::ButtonWithIcon("Attach Texture##ToolTex", SkeletalIcons::Texture, TEVector4(0, 0, 0, 0),
                                    TEVector2(-1, 28)))
    {
        m_ActiveTool = SkeletalEditorTool::AttachTexture;
    }
    if (EditorUtils::ButtonWithIcon("Add Socket##ToolSock", SkeletalIcons::Socket, TEVector4(0, 0, 0, 0),
                                    TEVector2(-1, 28)))
    {
        CreateSocketOnSelectedBone();
    }
    if (EditorUtils::ButtonWithIcon("Add IK##ToolIK", SkeletalIcons::IKConstraint, TEVector4(0, 0, 0, 0),
                                    TEVector2(-1, 28)))
    {
        CreateIKFromSelectedBone(2);
    }

    // Keyboard tool shortcuts while hovered/active
    if (TimeGUI::IsKeyPressed(TimeGUIKey_Q))
    {
        m_ActiveTool = SkeletalEditorTool::Select;
        m_GizmoState.Mode = SkeletalGizmoMode::None;
    }
    else if (TimeGUI::IsKeyPressed(TimeGUIKey_B))
    {
        m_ActiveTool = SkeletalEditorTool::CreateBone;
        m_GizmoState.Mode = SkeletalGizmoMode::None;
    }
    else if (TimeGUI::IsKeyPressed(TimeGUIKey_W))
    {
        m_ActiveTool = SkeletalEditorTool::Translate;
        m_GizmoState.Mode = SkeletalGizmoMode::Translate;
    }
    else if (TimeGUI::IsKeyPressed(TimeGUIKey_E))
    {
        m_ActiveTool = SkeletalEditorTool::Rotate;
        m_GizmoState.Mode = SkeletalGizmoMode::Rotate;
    }
    else if (TimeGUI::IsKeyPressed(TimeGUIKey_R))
    {
        m_ActiveTool = SkeletalEditorTool::Scale;
        m_GizmoState.Mode = SkeletalGizmoMode::Scale;
    }

    TimeGUI::Spacing();
    TimeGUI::Separator();
    EditorUtils::DrawSectionHeader("QUICK STATS");
    if (m_ActiveAsset)
    {
        TimeGUI::Text("Bones: %d", TECast<int>(m_ActiveAsset->GetHierarchy().GetBoneCount()));
        TimeGUI::Text("IK Chains: %d", TECast<int>(m_ActiveAsset->GetIKConstraints().Num()));
        TimeGUI::Text("Sockets: %d", TECast<int>(m_ActiveAsset->GetSockets().Num()));
        TimeGUI::Text("Clips: %d", TECast<int>(m_ActiveAsset->GetAnimations().size()));
        const BoneNode *selBone = m_ActiveAsset->GetHierarchy().GetBone(m_SelectedBoneIndex);
        TimeGUI::Text("Bone: %s", selBone ? selBone->Name.c_str() : "None");
    }

    TimeGUI::EndChild();
}

void SkeletalAnimationEditorMode::RenderAttachments(TimeGUI::TimeGUIDrawList &dl, const BoneHierarchy &poseHierarchy,
                                                    const TEVector2 &canvasOrigin)
{
    if (!m_ActiveAsset)
        return;

    TEArray<const SkinSlot *> sortedSlots;
    SortSlotsByDrawOrder(m_ActiveAsset->GetDefaultSkin().Slots, sortedSlots);

    for (size_t i = 0; i < sortedSlots.Num(); ++i)
    {
        const SkinSlot *slot = sortedSlots[i];
        if (!slot || slot->ActiveAttachmentName.IsEmpty())
            continue;

        const BoneNode *bone = poseHierarchy.GetBone(slot->BoneIndex);
        if (!bone)
            continue;

        auto attIt = slot->Attachments.find(slot->ActiveAttachmentName);
        if (attIt == slot->Attachments.end())
            continue;
        const SkinAttachment &att = attIt->second;

        TERef<Texture> tex = att.Texture ? att.Texture : ResolveTextureCached(att.Path);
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
            TEVector2 rotP(localCorners[c].x * cosA - localCorners[c].y * sinA + att.Offset.x,
                           localCorners[c].x * sinA + localCorners[c].y * cosA + att.Offset.y);
            TEVector4 wp = bone->WorldMatrix * TEVector4(rotP.x, rotP.y, 0.0f, 1.0f);
            TEVector2 sp = CanvasToScreen(TEVector2(wp.x, wp.y), canvasOrigin, m_LastCanvasSize);
            if (sp.x < pMin.x)
                pMin.x = sp.x;
            if (sp.y < pMin.y)
                pMin.y = sp.y;
            if (sp.x > pMax.x)
                pMax.x = sp.x;
            if (sp.y > pMax.y)
                pMax.y = sp.y;
        }

        uintptr_t texID = static_cast<uintptr_t>(tex->GetRendererID());
        dl.AddImage(reinterpret_cast<void *>(texID), pMin, pMax, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f),
                    ColorToU32(att.Color));
    }
}

void SkeletalAnimationEditorMode::RenderBones(TimeGUI::TimeGUIDrawList &dl, const BoneHierarchy &poseHierarchy,
                                              const TEVector2 &canvasOrigin)
{
    const auto &bones = poseHierarchy.GetBones();
    for (size_t i = 0; i < bones.Num(); ++i)
    {
        const auto &bone = bones[i];
        bool isSelected = (TECast<int>(i) == m_SelectedBoneIndex);

        TEVector2 bStart = IKConstraintSolver::GetBoneWorldPos(bone);
        TEVector2 screenStart = CanvasToScreen(bStart, canvasOrigin, m_LastCanvasSize);

        float rad = IKConstraintSolver::GetBoneWorldAngle(bone);
        float cosR = Cos(rad);
        float sinR = Sin(rad);

        TEVector2 bTip = bStart + TEVector2(cosR * bone.Length, sinR * bone.Length);
        TEVector2 screenTip = CanvasToScreen(bTip, canvasOrigin, m_LastCanvasSize);

        float wingOffset = bone.Length * 0.22f;
        float wingWidth = Max(4.0f, bone.Length * 0.14f);
        TEVector2 bMid = bStart + TEVector2(cosR * wingOffset, sinR * wingOffset);
        TEVector2 normal(-sinR * wingWidth, cosR * wingWidth);

        TEVector2 sWing1 = CanvasToScreen(bMid + normal, canvasOrigin, m_LastCanvasSize);
        TEVector2 sWing2 = CanvasToScreen(bMid - normal, canvasOrigin, m_LastCanvasSize);

        TEVector2 boneQuad[4] = {screenStart, sWing1, screenTip, sWing2};

        unsigned int fillCol = isSelected ? 0x9938BDF8 : 0x55008985;
        unsigned int outlineCol = isSelected ? 0xFFF1C40F : 0xFF81ECEC;

        dl.AddConvexPolyFilled(boneQuad, 4, fillCol);
        dl.AddPolyline(boneQuad, 4, outlineCol, 1, isSelected ? 2.2f : 1.3f);

        dl.AddCircleFilled(screenStart, isSelected ? 5.5f : 4.0f, isSelected ? 0xFFF1C40F : 0xFF38BDF8);
        dl.AddCircle(screenStart, isSelected ? 5.5f : 4.0f, 0xFFFFFFFF, 12, 1.2f);
        dl.AddCircleFilled(screenTip, 3.2f, 0xFF55EFC4);
    }
}

void SkeletalAnimationEditorMode::RenderIKConstraints(TimeGUI::TimeGUIDrawList &dl, const BoneHierarchy &poseHierarchy,
                                                      const TEVector2 &canvasOrigin)
{
    if (!m_ActiveAsset)
        return;

    const auto &iks = m_ActiveAsset->GetIKConstraints();
    for (int i = 0; i < TECast<int>(iks.Num()); ++i)
    {
        const IKConstraint &ik = iks[i];
        bool isSelected = (i == m_SelectedIKIndex);

        TEVector2 targetWorld = IKConstraintSolver::GetTargetWorldPosition(poseHierarchy, ik);
        TEVector2 targetScreen = CanvasToScreen(targetWorld, canvasOrigin, m_LastCanvasSize);

        if (ik.ChainBoneIndices.Num() > 0)
        {
            const BoneNode *tipBone = poseHierarchy.GetBone(ik.ChainBoneIndices[ik.ChainBoneIndices.Num() - 1]);
            if (tipBone)
            {
                TEVector2 tipPos = IKConstraintSolver::GetBoneWorldPos(*tipBone);
                float angle = IKConstraintSolver::GetBoneWorldAngle(*tipBone);
                tipPos += TEVector2(Cos(angle), Sin(angle)) * tipBone->Length;
                TEVector2 tipScreen = CanvasToScreen(tipPos, canvasOrigin, m_LastCanvasSize);
                EditorUtils::DrawDottedLine(dl, tipScreen, targetScreen, isSelected ? 0xFFF472B6 : 0xAAEC4899,
                                            0xFF0F172A, 5.0f, 1.5f);
            }
        }

        float r = isSelected ? 9.0f : 7.0f;
        TEVector2 dia[4] = {
            TEVector2(targetScreen.x, targetScreen.y - r), TEVector2(targetScreen.x + r, targetScreen.y),
            TEVector2(targetScreen.x, targetScreen.y + r), TEVector2(targetScreen.x - r, targetScreen.y)};
        unsigned int col = ik.Enabled ? (isSelected ? 0xFFF472B6 : 0xFFEC4899) : 0xFF64748B;
        dl.AddConvexPolyFilled(dia, 4, (col & 0x00FFFFFF) | 0x66000000);
        dl.AddPolyline(dia, 4, col, 1, isSelected ? 2.2f : 1.5f);
        dl.AddText(TEVector2(targetScreen.x + 11.0f, targetScreen.y - 7.0f), col, ik.Name.c_str());
    }
}

void SkeletalAnimationEditorMode::RenderSockets(TimeGUI::TimeGUIDrawList &dl, const BoneHierarchy &poseHierarchy,
                                                const TEVector2 &canvasOrigin)
{
    if (!m_ActiveAsset)
        return;

    const auto &sockets = m_ActiveAsset->GetSockets();
    for (int i = 0; i < TECast<int>(sockets.Num()); ++i)
    {
        const BoneSocketDef &sk = sockets[i];
        const BoneNode *bone = poseHierarchy.GetBone(sk.BoneIndex);
        if (!bone)
            continue;

        bool isSelected = (i == m_SelectedSocketIndex);
        TEVector4 wp = bone->WorldMatrix * TEVector4(sk.LocalOffset.x, sk.LocalOffset.y, 0.0f, 1.0f);
        TEVector2 sPos = CanvasToScreen(TEVector2(wp.x, wp.y), canvasOrigin, m_LastCanvasSize);

        unsigned int col = isSelected ? 0xFFFBBF24 : 0xFFD97706;
        dl.AddCircle(sPos, isSelected ? 7.0f : 5.5f, col, 12, 1.8f);
        dl.AddLine(TEVector2(sPos.x - 9.0f, sPos.y), TEVector2(sPos.x + 9.0f, sPos.y), col, 1.2f);
        dl.AddLine(TEVector2(sPos.x, sPos.y - 9.0f), TEVector2(sPos.x, sPos.y + 9.0f), col, 1.2f);
        dl.AddText(TEVector2(sPos.x + 10.0f, sPos.y - 6.0f), col, sk.Name.c_str());
    }
}

void SkeletalAnimationEditorMode::HandleCanvasGizmo(TimeGUI::TimeGUIDrawList &dl, BoneHierarchy &poseHierarchy,
                                                    const TEVector2 &canvasOrigin, const TEVector2 &mousePos,
                                                    bool hovered)
{
    if (!m_ActiveAsset || m_GizmoState.Mode == SkeletalGizmoMode::None)
        return;

    bool hasIKTarget =
        (m_SelectedIKIndex >= 0 && m_SelectedIKIndex < TECast<int>(m_ActiveAsset->GetIKConstraints().Num()) &&
         m_ActiveAsset->GetIKConstraints()[m_SelectedIKIndex].TargetBoneIndex < 0 &&
         m_GizmoState.Mode == SkeletalGizmoMode::Translate);

    bool hasBone = (m_SelectedBoneIndex >= 0 && m_SelectedBoneIndex < TECast<int>(poseHierarchy.GetBoneCount()));
    if (!hasIKTarget && !hasBone)
        return;

    TEVector2 worldCenter(0.0f, 0.0f);
    if (hasIKTarget)
    {
        worldCenter = m_ActiveAsset->GetIKConstraints()[m_SelectedIKIndex].TargetPosition;
    }
    else
    {
        worldCenter = IKConstraintSolver::GetBoneWorldPos(*poseHierarchy.GetBone(m_SelectedBoneIndex));
    }

    TEVector2 screenCenter = CanvasToScreen(worldCenter, canvasOrigin, m_LastCanvasSize);
    bool leftClick = hovered && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left);
    bool leftDown = TimeGUI::IsMouseDown(TimeGUIMouseButton_Left);
    bool leftReleased = TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left);
    bool shiftSnap = TimeGUI::GetIO().KeyShift;

    TEVector2 deltaTranslateScreen;
    float deltaAngleDeg = 0.0f;
    TEVector2 scaleFactor(1.0f, 1.0f);
    bool dragEnded = false;

    bool active = SkeletalGizmoHelper::DrawAndHandleGizmo(dl, m_GizmoState, screenCenter, mousePos, leftClick, leftDown,
                                                          leftReleased, shiftSnap, deltaTranslateScreen, deltaAngleDeg,
                                                          scaleFactor, dragEnded);

    if (active)
    {
        TEVector2 deltaWorld = deltaTranslateScreen / m_CanvasZoom;

        if (hasIKTarget)
        {
            IKConstraint &ik = m_ActiveAsset->GetIKConstraints()[m_SelectedIKIndex];
            ik.TargetPosition += deltaWorld;
            MarkDirty();
            SyncEvaluatorFromAsset(true);
        }
        else if (hasBone)
        {
            BoneNode *restBone = m_ActiveAsset->GetHierarchy().GetBone(m_SelectedBoneIndex);
            BoneNode *evalBone = m_Evaluator.GetHierarchy().GetBone(m_SelectedBoneIndex);
            if (restBone && evalBone)
            {
                if (m_WorkMode == SkeletalWorkMode::Setup)
                {
                    if (m_GizmoState.Mode == SkeletalGizmoMode::Translate)
                    {
                        float pRot = 0.0f;
                        if (restBone->ParentIndex >= 0)
                        {
                            if (const BoneNode *p = m_ActiveAsset->GetHierarchy().GetBone(restBone->ParentIndex))
                                pRot = IKConstraintSolver::GetBoneWorldAngle(*p);
                        }
                        float cosP = Cos(-pRot);
                        float sinP = Sin(-pRot);
                        restBone->RestPose.Position += TEVector2(deltaWorld.x * cosP - deltaWorld.y * sinP,
                                                                 deltaWorld.x * sinP + deltaWorld.y * cosP);
                        restBone->LocalPose.Position = restBone->RestPose.Position;
                    }
                    else if (m_GizmoState.Mode == SkeletalGizmoMode::Rotate)
                    {
                        restBone->RestPose.Rotation += deltaAngleDeg * DEG2RAD;
                        restBone->LocalPose.Rotation = restBone->RestPose.Rotation;
                    }
                    else if (m_GizmoState.Mode == SkeletalGizmoMode::Scale)
                    {
                        restBone->RestPose.Scale.x = Clamp(restBone->RestPose.Scale.x * scaleFactor.x, 0.1f, 5.0f);
                        restBone->RestPose.Scale.y = Clamp(restBone->RestPose.Scale.y * scaleFactor.y, 0.1f, 5.0f);
                        restBone->LocalPose.Scale = restBone->RestPose.Scale;
                    }
                    MarkDirty();
                    SyncEvaluatorFromAsset(true);
                }
                else // Animate mode
                {
                    TERef<AnimationClip> clip = GetActiveClip();
                    if (m_GizmoState.Mode == SkeletalGizmoMode::Translate)
                    {
                        float pRot = 0.0f;
                        if (evalBone->ParentIndex >= 0)
                        {
                            if (const BoneNode *p = m_Evaluator.GetHierarchy().GetBone(evalBone->ParentIndex))
                                pRot = IKConstraintSolver::GetBoneWorldAngle(*p);
                        }
                        float cosP = Cos(-pRot);
                        float sinP = Sin(-pRot);
                        evalBone->LocalPose.Position += TEVector2(deltaWorld.x * cosP - deltaWorld.y * sinP,
                                                                  deltaWorld.x * sinP + deltaWorld.y * cosP);
                        if (m_AutoKey && clip)
                        {
                            BoneTimeline *tl = clip->FindOrCreateBoneTimeline(evalBone->Index, evalBone->Name);
                            BoneTimeline::SetOrInsertKey(tl->TranslationKeys, m_CurrentTime,
                                                         evalBone->LocalPose.Position);
                        }
                    }
                    else if (m_GizmoState.Mode == SkeletalGizmoMode::Rotate)
                    {
                        evalBone->LocalPose.Rotation += deltaAngleDeg * DEG2RAD;
                        if (m_AutoKey && clip)
                        {
                            BoneTimeline *tl = clip->FindOrCreateBoneTimeline(evalBone->Index, evalBone->Name);
                            BoneTimeline::SetOrInsertKey(tl->RotationKeys, m_CurrentTime, evalBone->LocalPose.Rotation);
                        }
                    }
                    else if (m_GizmoState.Mode == SkeletalGizmoMode::Scale)
                    {
                        evalBone->LocalPose.Scale.x = Clamp(evalBone->LocalPose.Scale.x * scaleFactor.x, 0.1f, 5.0f);
                        evalBone->LocalPose.Scale.y = Clamp(evalBone->LocalPose.Scale.y * scaleFactor.y, 0.1f, 5.0f);
                        if (m_AutoKey && clip)
                        {
                            BoneTimeline *tl = clip->FindOrCreateBoneTimeline(evalBone->Index, evalBone->Name);
                            BoneTimeline::SetOrInsertKey(tl->ScaleKeys, m_CurrentTime, evalBone->LocalPose.Scale);
                        }
                    }
                    MarkDirty();
                    m_Evaluator.GetHierarchy().UpdateWorldMatrices(TEMatrix4(1.0f));
                }
            }
        }

        if (dragEnded)
            SaveUndoState();
    }
}

void SkeletalAnimationEditorMode::DrawInteractiveCanvas()
{
    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(0, 0));
    TimeGUI::BeginChild("##InteractiveCanvasViewport", TEVector2(0, 0), true,
                        TimeGUIWindowFlags_NoScrollbar | TimeGUIWindowFlags_NoScrollWithMouse);

    TEVector2 canvasOrigin = TimeGUI::GetCursorScreenPos();
    TEVector2 canvasSize = TimeGUI::GetContentRegionAvail();
    m_LastCanvasSize = canvasSize;

    // Auto-frame stage cleanly once canvas dimensions are known
    if (m_NeedsInitialFrame && canvasSize.x > 20.0f && canvasSize.y > 20.0f)
        FrameStage();
    else
        ClampCamera();

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(canvasOrigin, canvasOrigin + canvasSize, true);

    TEVector2 mousePos = TimeGUI::GetMousePos();
    bool hovered = TimeGUI::IsWindowHovered(0);

    // Handle Pan & Zoom (cursor-centered zoom, max zoom-out = entire stage only)
    if (hovered)
    {
        float wheel = TimeGUI::GetIO().MouseWheel;
        if (wheel != 0.0f)
        {
            TEVector2 beforeCanvas = ScreenToCanvas(mousePos, canvasOrigin, canvasSize);
            float minZoom = GetMinZoomForCanvas(canvasSize);
            float zoomFactor = (wheel > 0.0f) ? 1.12f : (1.0f / 1.12f);
            m_CanvasZoom = Clamp(m_CanvasZoom * zoomFactor, minZoom, 4.0f);
            TEVector2 afterCanvas = ScreenToCanvas(mousePos, canvasOrigin, canvasSize);
            m_CanvasPan += (afterCanvas - beforeCanvas);
            ClampCamera();
        }

        if (TimeGUI::IsMouseDragging(TimeGUIMouseButton_Right) || TimeGUI::IsMouseDragging(TimeGUIMouseButton_Middle))
        {
            m_CanvasPan.x += TimeGUI::GetIO().MouseDelta.x / m_CanvasZoom;
            m_CanvasPan.y += TimeGUI::GetIO().MouseDelta.y / m_CanvasZoom;
            ClampCamera();
        }
    }

    if (TimeGUI::IsKeyPressed(TimeGUIKey_F) || TimeGUI::IsKeyPressed(TimeGUIKey_Home))
        FrameStage();

    // Bounded 2D Animation Stage (replaces infinite grid)
    RenderStage(dl, canvasOrigin, canvasSize);

    // Active pose hierarchy (Setup = rest pose, Animate = live evaluated FK+IK pose)
    BoneHierarchy &poseHierarchy = (m_WorkMode == SkeletalWorkMode::Animate && m_ActiveAsset)
                                       ? m_Evaluator.GetHierarchy()
                                       : (m_ActiveAsset ? m_ActiveAsset->GetHierarchy() : m_Evaluator.GetHierarchy());

    // Render Order: Texture2D Attachments -> Bones -> IK Chains/Targets -> Sockets
    RenderAttachments(dl, poseHierarchy, canvasOrigin);
    RenderBones(dl, poseHierarchy, canvasOrigin);
    RenderIKConstraints(dl, poseHierarchy, canvasOrigin);
    RenderSockets(dl, poseHierarchy, canvasOrigin);

    TEVector2 mouseCanvasPos = ScreenToCanvas(mousePos, canvasOrigin, canvasSize);

    // Gizmos from EditorUtils
    HandleCanvasGizmo(dl, poseHierarchy, canvasOrigin, mousePos, hovered);

    // Bone Creation & Picking (when not actively dragging a gizmo)
    if (!m_GizmoState.IsDragging && hovered)
    {
        if (m_ActiveTool == SkeletalEditorTool::CreateBone)
        {
            if (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                m_BoneDrag.IsDragging = true;
                m_BoneDrag.StartPos = mouseCanvasPos;
                m_BoneDrag.CurrentPos = mouseCanvasPos;
                m_BoneDrag.ParentCandidateIndex = PickBoneAtPosition(poseHierarchy, mouseCanvasPos, 20.0f);
            }
            else if (m_BoneDrag.IsDragging && TimeGUI::IsMouseDragging(TimeGUIMouseButton_Left))
            {
                m_BoneDrag.CurrentPos = mouseCanvasPos;
            }
            else if (m_BoneDrag.IsDragging && TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left))
            {
                m_BoneDrag.IsDragging = false;
                int count = TECast<int>(m_ActiveAsset ? m_ActiveAsset->GetHierarchy().GetBoneCount() : 0);
                TEString newName = "bone_" + TEString::FromInt(count);
                CreateBone(newName, m_BoneDrag.ParentCandidateIndex, m_BoneDrag.StartPos, m_BoneDrag.CurrentPos);
            }
        }
        else if (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left) &&
                 m_GizmoState.HoveredAxis == SkeletalGizmoAxis::None)
        {
            int pickedIK = PickIKTargetAtPosition(poseHierarchy, mouseCanvasPos, 16.0f);
            if (pickedIK >= 0)
            {
                m_SelectedIKIndex = pickedIK;
                m_SelectedSocketIndex = -1;
            }
            else
            {
                int pickedSock = PickSocketAtPosition(poseHierarchy, mouseCanvasPos, 14.0f);
                if (pickedSock >= 0)
                {
                    m_SelectedSocketIndex = pickedSock;
                    m_SelectedIKIndex = -1;
                }
                else
                {
                    m_SelectedBoneIndex = PickBoneAtPosition(poseHierarchy, mouseCanvasPos, 16.0f);
                    m_SelectedIKIndex = -1;
                    m_SelectedSocketIndex = -1;
                }
            }
        }
    }

    // Bone Creation Drag Preview
    if (m_BoneDrag.IsDragging)
    {
        TEVector2 sStart = CanvasToScreen(m_BoneDrag.StartPos, canvasOrigin, canvasSize);
        TEVector2 sEnd = CanvasToScreen(m_BoneDrag.CurrentPos, canvasOrigin, canvasSize);
        if (m_BoneDrag.ParentCandidateIndex >= 0)
        {
            if (const BoneNode *p = poseHierarchy.GetBone(m_BoneDrag.ParentCandidateIndex))
            {
                TEVector2 pScreen = CanvasToScreen(IKConstraintSolver::GetBoneWorldPos(*p), canvasOrigin, canvasSize);
                EditorUtils::DrawDottedLine(dl, pScreen, sStart, 0xFF38BDF8, 0xFF0F172A, 5.0f, 1.5f);
            }
        }
        dl.AddLine(sStart, sEnd, 0xFFF1C40F, 2.2f);
        dl.AddCircleFilled(sStart, 5.0f, 0xFF38BDF8);
        dl.AddCircleFilled(sEnd, 4.0f, 0xFFE74C3C);
    }

    // Mode badge in top-left corner of canvas
    TEString modeLabel =
        (m_WorkMode == SkeletalWorkMode::Setup) ? "SETUP MODE (Rest Pose)" : "ANIMATE MODE (Keyframes)";
    unsigned int modeCol =
        (m_WorkMode == SkeletalWorkMode::Setup) ? TIMEGUI_COL32(56, 189, 248, 255) : TIMEGUI_COL32(244, 114, 182, 255);
    dl.AddRectFilled(TEVector2(canvasOrigin.x + 8.0f, canvasOrigin.y + 8.0f),
                     TEVector2(canvasOrigin.x + 190.0f, canvasOrigin.y + 28.0f), TIMEGUI_COL32(15, 23, 42, 210), 4.0f);
    dl.AddText(TEVector2(canvasOrigin.x + 14.0f, canvasOrigin.y + 11.0f), modeCol, modeLabel.c_str());

    // Navigation HUD in bottom-left corner
    int zoomPct = TECast<int>(m_CanvasZoom * 100.0f + 0.5f);
    TEString hud = "Zoom: " + TEString::FromInt(zoomPct) + "%  |  Scroll: Zoom  |  RMB/MMB: Pan  |  F: Frame";
    dl.AddRectFilled(TEVector2(canvasOrigin.x + 8.0f, canvasOrigin.y + canvasSize.y - 26.0f),
                     TEVector2(canvasOrigin.x + 365.0f, canvasOrigin.y + canvasSize.y - 6.0f),
                     TIMEGUI_COL32(15, 23, 42, 195), 4.0f);
    dl.AddText(TEVector2(canvasOrigin.x + 14.0f, canvasOrigin.y + canvasSize.y - 23.0f),
               TIMEGUI_COL32(203, 213, 225, 255), hud.c_str());

    dl.PopClipRect();
    TimeGUI::EndChild();
    TimeGUI::PopStyleVar();
}

void SkeletalAnimationEditorMode::DrawBoneTreeRecursive(int boneIndex, int depth)
{
    if (!m_ActiveAsset)
        return;

    const auto &bones = m_ActiveAsset->GetHierarchy().GetBones();
    if (boneIndex < 0 || boneIndex >= TECast<int>(bones.Num()))
        return;

    const BoneNode &bone = bones[boneIndex];
    TEString indent;
    for (int d = 0; d < depth; ++d)
        indent += "  ";

    bool isSelected = (boneIndex == m_SelectedBoneIndex && m_SelectedIKIndex < 0 && m_SelectedSocketIndex < 0);
    TEString label = indent + (depth > 0 ? "|- " : "") + bone.Name + "##bone_" + TEString::FromInt(boneIndex);
    if (TimeGUI::Selectable(label.c_str(), isSelected))
    {
        m_SelectedBoneIndex = boneIndex;
        m_SelectedIKIndex = -1;
        m_SelectedSocketIndex = -1;
    }

    for (size_t i = 0; i < bones.Num(); ++i)
    {
        if (bones[i].ParentIndex == boneIndex)
            DrawBoneTreeRecursive(TECast<int>(i), depth + 1);
    }
}

void SkeletalAnimationEditorMode::DrawOutlinerAndInspector()
{
    TimeGUI::BeginChild("##OutlinerAndInspector", TEVector2(0, 0), true);

    if (!m_ActiveAsset)
    {
        TimeGUI::EndChild();
        return;
    }

    // 1. Indented Bone Hierarchy
    EditorUtils::DrawSectionHeader("BONE HIERARCHY");
    const auto &bones = m_ActiveAsset->GetHierarchy().GetBones();
    for (size_t i = 0; i < bones.Num(); ++i)
    {
        if (bones[i].ParentIndex < 0)
            DrawBoneTreeRecursive(TECast<int>(i), 0);
    }

    TimeGUI::Spacing();
    // 2. IK Constraints Outliner
    EditorUtils::DrawSectionHeader("IK CONSTRAINTS");
    auto &iks = m_ActiveAsset->GetIKConstraints();
    if (iks.Num() == 0)
        TimeGUI::TextDisabled("No IK constraints.");
    for (int i = 0; i < TECast<int>(iks.Num()); ++i)
    {
        TEString lbl = TEString(iks[i].Enabled ? "[ON] " : "[OFF] ") + iks[i].Name + "##iklist_" + TEString::FromInt(i);
        if (TimeGUI::Selectable(lbl.c_str(), m_SelectedIKIndex == i))
        {
            m_SelectedIKIndex = i;
            m_SelectedSocketIndex = -1;
        }
    }
    if (EditorUtils::SuccessIconButton("Add IK Chain##OutAddIK", SkeletalIcons::IKConstraint, TEVector2(-1, 24)))
        CreateIKFromSelectedBone(2);

    TimeGUI::Spacing();
    // 3. Sockets Outliner
    EditorUtils::DrawSectionHeader("BONE SOCKETS");
    auto &sockets = m_ActiveAsset->GetSockets();
    if (sockets.Num() == 0)
        TimeGUI::TextDisabled("No sockets.");
    for (int i = 0; i < TECast<int>(sockets.Num()); ++i)
    {
        TEString lbl = sockets[i].Name + "##socklist_" + TEString::FromInt(i);
        if (TimeGUI::Selectable(lbl.c_str(), m_SelectedSocketIndex == i))
        {
            m_SelectedSocketIndex = i;
            m_SelectedIKIndex = -1;
        }
    }
    if (EditorUtils::ButtonWithIcon("Add Socket##OutAddSock", SkeletalIcons::Socket, TEVector4(0, 0, 0, 0),
                                    TEVector2(-1, 24)))
        CreateSocketOnSelectedBone();

    TimeGUI::Spacing();
    TimeGUI::Separator();

    // 4. Context Inspector
    if (m_SelectedIKIndex >= 0 && m_SelectedIKIndex < TECast<int>(iks.Num()))
    {
        EditorUtils::DrawSectionHeader("IK CONSTRAINT INSPECTOR");
        IKConstraint &ik = iks[m_SelectedIKIndex];

        TEString nameBuf = ik.Name;
        if (TimeGUI::InputText("Name##IKName", nameBuf))
        {
            ik.Name = nameBuf;
            MarkDirty();
        }
        if (TimeGUI::Checkbox("Enabled##IKEnabled", &ik.Enabled))
        {
            MarkDirty();
            SyncEvaluatorFromAsset(true);
        }

        // FK/IK Mix Slider + Key button
        if (TimeGUI::SliderFloat("FK/IK Mix##IKMix", &ik.Mix, 0.0f, 1.0f, "%.2f"))
        {
            MarkDirty();
            SyncEvaluatorFromAsset(true);
            if (m_WorkMode == SkeletalWorkMode::Animate && m_AutoKey)
                InsertIKMixKey(m_SelectedIKIndex);
        }
        if (EditorUtils::ButtonWithIcon("Key Mix##IKKeyMix", SkeletalIcons::Keyframe, TEVector4(0, 0, 0, 0),
                                        TEVector2(-1, 24)))
            InsertIKMixKey(m_SelectedIKIndex);

        // Bend Direction
        int bend = ik.BendDirection;
        if (TimeGUI::Button((bend >= 0) ? "Bend: +1 (Flip)##IKBend" : "Bend: -1 (Flip)##IKBend", TEVector2(-1, 24)))
        {
            ik.BendDirection = (bend >= 0) ? -1 : 1;
            MarkDirty();
            SyncEvaluatorFromAsset(true);
            SaveUndoState();
        }

        // Target Bone Picker (or manual Target Position)
        TEString targetPreview = (ik.TargetBoneIndex >= 0 && m_ActiveAsset->GetHierarchy().GetBone(ik.TargetBoneIndex))
                                     ? m_ActiveAsset->GetHierarchy().GetBone(ik.TargetBoneIndex)->Name
                                     : "Free Handle (X/Y)";
        if (TimeGUI::BeginCombo("Target##IKTargetBone", targetPreview.c_str()))
        {
            if (TimeGUI::Selectable("Free Handle (X/Y)", ik.TargetBoneIndex < 0))
            {
                ik.TargetBoneIndex = -1;
                MarkDirty();
                SyncEvaluatorFromAsset(true);
            }
            for (int b = 0; b < TECast<int>(bones.Num()); ++b)
            {
                if (TimeGUI::Selectable(bones[b].Name.c_str(), ik.TargetBoneIndex == b))
                {
                    ik.TargetBoneIndex = b;
                    MarkDirty();
                    SyncEvaluatorFromAsset(true);
                }
            }
            TimeGUI::EndCombo();
        }

        if (ik.TargetBoneIndex < 0)
        {
            float tp[2] = {ik.TargetPosition.x, ik.TargetPosition.y};
            if (TimeGUI::DragFloat2("Target Pos##IKTP", tp, 1.0f))
            {
                ik.TargetPosition = {tp[0], tp[1]};
                MarkDirty();
                SyncEvaluatorFromAsset(true);
            }
        }

        TimeGUI::DragInt("Iterations##IKIter", &ik.MaxIterations, 1.0f, 1, 64);
        TimeGUI::Text("Chain Bones (%d):", TECast<int>(ik.ChainBoneIndices.Num()));
        for (int c = 0; c < TECast<int>(ik.ChainBoneIndices.Num()); ++c)
        {
            const BoneNode *cb = m_ActiveAsset->GetHierarchy().GetBone(ik.ChainBoneIndices[c]);
            TimeGUI::Text("  - %s", cb ? cb->Name.c_str() : "?");
        }

        if (m_SelectedBoneIndex >= 0)
        {
            if (TimeGUI::Button("+ Append Selected Bone to Chain##IKAppend", TEVector2(-1, 24)))
            {
                ik.ChainBoneIndices.Add(m_SelectedBoneIndex);
                MarkDirty();
                SyncEvaluatorFromAsset(true);
                SaveUndoState();
            }
        }

        if (EditorUtils::DangerIconButton("Delete IK##DelIK", SkeletalIcons::Delete, TEVector2(-1, 26)))
            DeleteIKConstraint(m_SelectedIKIndex);
    }
    else if (m_SelectedSocketIndex >= 0 && m_SelectedSocketIndex < TECast<int>(sockets.Num()))
    {
        EditorUtils::DrawSectionHeader("SOCKET INSPECTOR");
        BoneSocketDef &sk = sockets[m_SelectedSocketIndex];

        TEString nameBuf = sk.Name;
        if (TimeGUI::InputText("Name##SockName", nameBuf))
        {
            sk.Name = nameBuf;
            MarkDirty();
        }

        const BoneNode *attachedBone = m_ActiveAsset->GetHierarchy().GetBone(sk.BoneIndex);
        if (TimeGUI::BeginCombo("Bone##SockBone", attachedBone ? attachedBone->Name.c_str() : "None"))
        {
            for (int b = 0; b < TECast<int>(bones.Num()); ++b)
            {
                if (TimeGUI::Selectable(bones[b].Name.c_str(), sk.BoneIndex == b))
                {
                    sk.BoneIndex = b;
                    MarkDirty();
                }
            }
            TimeGUI::EndCombo();
        }

        float off[2] = {sk.LocalOffset.x, sk.LocalOffset.y};
        if (TimeGUI::DragFloat2("Offset##SockOff", off, 1.0f))
        {
            sk.LocalOffset = {off[0], off[1]};
            MarkDirty();
        }
        float rotDeg = sk.LocalRotation * RAD2DEG;
        if (TimeGUI::DragFloat("Rot (deg)##SockRot", &rotDeg, 1.0f, -360.0f, 360.0f, "%.1f deg"))
        {
            sk.LocalRotation = rotDeg * DEG2RAD;
            MarkDirty();
        }
        if (EditorUtils::DangerIconButton("Delete Socket##DelSock", SkeletalIcons::Delete, TEVector2(-1, 26)))
            DeleteSocket(m_SelectedSocketIndex);
    }
    else if (m_SelectedBoneIndex >= 0 && m_SelectedBoneIndex < TECast<int>(bones.Num()))
    {
        EditorUtils::DrawSectionHeader("BONE INSPECTOR");
        BoneNode *bone = m_ActiveAsset->GetHierarchy().GetBone(m_SelectedBoneIndex);
        if (bone)
        {
            TEString nameBuf = bone->Name;
            if (TimeGUI::InputText("Name##BoneName", nameBuf))
            {
                bone->Name = nameBuf;
                MarkDirty();
                SyncEvaluatorFromAsset(true);
            }

            // Reparent Combo
            TEString parentPreview =
                (bone->ParentIndex >= 0 && m_ActiveAsset->GetHierarchy().GetBone(bone->ParentIndex))
                    ? m_ActiveAsset->GetHierarchy().GetBone(bone->ParentIndex)->Name
                    : "None (Root)";
            if (TimeGUI::BeginCombo("Parent##BoneParent", parentPreview.c_str()))
            {
                if (TimeGUI::Selectable("None (Root)", bone->ParentIndex < 0))
                {
                    bone->ParentIndex = -1;
                    MarkDirty();
                    SyncEvaluatorFromAsset(true);
                    SaveUndoState();
                }
                for (int b = 0; b < TECast<int>(bones.Num()); ++b)
                {
                    if (b == m_SelectedBoneIndex ||
                        IsAncestorBone(m_ActiveAsset->GetHierarchy(), m_SelectedBoneIndex, b))
                        continue;
                    if (TimeGUI::Selectable(bones[b].Name.c_str(), bone->ParentIndex == b))
                    {
                        bone->ParentIndex = b;
                        MarkDirty();
                        SyncEvaluatorFromAsset(true);
                        SaveUndoState();
                    }
                }
                TimeGUI::EndCombo();
            }

            if (TimeGUI::DragFloat("Length##BoneLen", &bone->Length, 1.0f, 5.0f, 500.0f))
            {
                MarkDirty();
                SyncEvaluatorFromAsset(true);
            }

            BoneNode *editTarget =
                (m_WorkMode == SkeletalWorkMode::Animate && m_Evaluator.GetHierarchy().GetBone(m_SelectedBoneIndex))
                    ? m_Evaluator.GetHierarchy().GetBone(m_SelectedBoneIndex)
                    : bone;
            BoneTransform &tf = (m_WorkMode == SkeletalWorkMode::Animate) ? editTarget->LocalPose : bone->RestPose;

            float pos[2] = {tf.Position.x, tf.Position.y};
            if (TimeGUI::DragFloat2((m_WorkMode == SkeletalWorkMode::Animate) ? "Pos (Anim)##BPos" : "Pos (Rest)##BPos",
                                    pos, 1.0f))
            {
                tf.Position = {pos[0], pos[1]};
                MarkDirty();
                if (m_WorkMode == SkeletalWorkMode::Setup)
                {
                    bone->LocalPose.Position = tf.Position;
                    SyncEvaluatorFromAsset(true);
                }
                else if (m_AutoKey)
                    InsertBoneKey(m_SelectedBoneIndex, SelectedKeyChannel::Translation);
            }

            float rotDeg = tf.Rotation * RAD2DEG;
            if (TimeGUI::DragFloat((m_WorkMode == SkeletalWorkMode::Animate) ? "Rot (Anim)##BRot" : "Rot (Rest)##BRot",
                                   &rotDeg, 1.0f, -360.0f, 360.0f, "%.1f deg"))
            {
                tf.Rotation = rotDeg * DEG2RAD;
                MarkDirty();
                if (m_WorkMode == SkeletalWorkMode::Setup)
                {
                    bone->LocalPose.Rotation = tf.Rotation;
                    SyncEvaluatorFromAsset(true);
                }
                else if (m_AutoKey)
                    InsertBoneKey(m_SelectedBoneIndex, SelectedKeyChannel::Rotation);
            }

            float scl[2] = {tf.Scale.x, tf.Scale.y};
            if (TimeGUI::DragFloat2((m_WorkMode == SkeletalWorkMode::Animate) ? "Scale (Anim)##BScl"
                                                                              : "Scale (Rest)##BScl",
                                    scl, 0.05f, 0.1f, 5.0f))
            {
                tf.Scale = {scl[0], scl[1]};
                MarkDirty();
                if (m_WorkMode == SkeletalWorkMode::Setup)
                {
                    bone->LocalPose.Scale = tf.Scale;
                    SyncEvaluatorFromAsset(true);
                }
                else if (m_AutoKey)
                    InsertBoneKey(m_SelectedBoneIndex, SelectedKeyChannel::Scale);
            }

            TimeGUI::Spacing();
            EditorUtils::DrawSectionHeader("TEXTURE ATTACHMENT (.TEASSET)");
            SyncTexturePickerForSelectedBone();

            TEString slotName = bone->Name + "_slot";
            auto slotIt = m_ActiveAsset->GetDefaultSkin().Slots.find(slotName);
            if (slotIt != m_ActiveAsset->GetDefaultSkin().Slots.end())
            {
                auto attCheck = slotIt->second.Attachments.find(slotIt->second.ActiveAttachmentName);
                if (attCheck != slotIt->second.Attachments.end() && !attCheck->second.Path.IsEmpty())
                    TimeGUI::TextDisabled("Active: %s", attCheck->second.Path.GetFilename().c_str());
            }

            bool pickerDirty = false;
            if (EditorUtils::DrawAssetPicker("Texture", m_PickerTexHandle, "Texture", &pickerDirty))
            {
                m_PickerTexRef.Reset();
                if (m_PickerTexHandle != 0)
                {
                    m_SlotTextureHandles[slotName] = m_PickerTexHandle;
                    TEString texPath = AssetRegistry::GetPath(m_PickerTexHandle);
                    if (!texPath.IsEmpty())
                        AttachTextureToSelectedBone(texPath);
                }
            }

            // Edit active slot attachment transform & draw order if one exists
            slotIt = m_ActiveAsset->GetDefaultSkin().Slots.find(slotName);
            if (slotIt != m_ActiveAsset->GetDefaultSkin().Slots.end())
            {
                SkinSlot &slot = slotIt->second;
                if (TimeGUI::DragInt("Draw Order##SlotDO", &slot.DrawOrder, 1.0f, -100, 100))
                    MarkDirty();

                auto attIt = slot.Attachments.find(slot.ActiveAttachmentName);
                if (attIt != slot.Attachments.end())
                {
                    SkinAttachment &att = attIt->second;
                    float off[2] = {att.Offset.x, att.Offset.y};
                    if (TimeGUI::DragFloat2("Tex Offset##AttOff", off, 1.0f))
                    {
                        att.Offset = {off[0], off[1]};
                        MarkDirty();
                    }
                    float sz[2] = {att.Size.x, att.Size.y};
                    if (TimeGUI::DragFloat2("Tex Size##AttSz", sz, 1.0f, 4.0f, 2048.0f))
                    {
                        att.Size = {sz[0], sz[1]};
                        MarkDirty();
                    }
                    float aRot = att.Rotation * RAD2DEG;
                    if (TimeGUI::DragFloat("Tex Rot##AttRot", &aRot, 1.0f, -360.0f, 360.0f, "%.1f deg"))
                    {
                        att.Rotation = aRot * DEG2RAD;
                        MarkDirty();
                    }
                    float tint[4] = {att.Color.r, att.Color.g, att.Color.b, att.Color.a};
                    if (TimeGUI::ColorEdit4("Tint##AttTint", tint))
                    {
                        att.Color = TEColor(tint[0], tint[1], tint[2], tint[3]);
                        MarkDirty();
                    }
                    if (EditorUtils::DangerIconButton("Clear Texture##ClearTex", SkeletalIcons::Delete,
                                                      TEVector2(-1, 24)))
                    {
                        m_ActiveAsset->GetDefaultSkin().Slots.erase(slotIt);
                        MarkDirty();
                        SyncEvaluatorFromAsset(true);
                        SaveUndoState();
                    }
                }
            }

            TimeGUI::Spacing();
            if (EditorUtils::DangerIconButton("Delete Bone##DelBone", SkeletalIcons::Delete, TEVector2(-1, 26)))
                DeleteBone(m_SelectedBoneIndex);
        }
    }
    else
    {
        TimeGUI::TextDisabled("Select a bone, IK target, or socket.");
    }

    TimeGUI::EndChild();
}

void SkeletalAnimationEditorMode::DrawTimelineDock(float height)
{
    TimeGUI::BeginChild("##TimelineDock", TEVector2(0, height), true,
                        TimeGUIWindowFlags_NoScrollbar | TimeGUIWindowFlags_NoScrollWithMouse);

    TERef<AnimationClip> clip = GetActiveClip();
    float maxDuration = clip ? Max(0.1f, clip->Duration) : 1.0f;

    // Row 1: Transport Controls
    if (EditorUtils::ButtonWithIcon("##Rewind", SkeletalIcons::Rewind, TEVector4(0, 0, 0, 0), TEVector2(28, 24)))
    {
        m_CurrentTime = 0.0f;
        m_Evaluator.EvaluateAtTime(clip, m_CurrentTime, TEMatrix4(1.0f));
    }
    TimeGUI::SameLine();
    bool playClicked = m_IsPlaying
                           ? EditorUtils::WarningIconButton("Pause##TLPlay", SkeletalIcons::Pause, TEVector2(74, 24))
                           : EditorUtils::SuccessIconButton("Play##TLPlay", SkeletalIcons::Play, TEVector2(70, 24));
    if (playClicked)
    {
        m_IsPlaying = !m_IsPlaying;
        if (m_IsPlaying)
            m_WorkMode = SkeletalWorkMode::Animate;
    }
    TimeGUI::SameLine();
    if (EditorUtils::DangerIconButton("Stop##TLStop", SkeletalIcons::Stop, TEVector2(68, 24)))
    {
        m_IsPlaying = false;
        m_CurrentTime = 0.0f;
        m_Evaluator.EvaluateAtTime(clip, m_CurrentTime, TEMatrix4(1.0f));
    }
    TimeGUI::SameLine();
    if (SkeletalGizmoHelper::DrawHighlightIconButton("Loop##TLLoop", TEVector2(68, 24), m_Loop, SkeletalIcons::Loop))
        m_Loop = !m_Loop;
    TimeGUI::SameLine();
    if (SkeletalGizmoHelper::DrawHighlightIconButton("Auto-Key##TLAutoKey", TEVector2(92, 24), m_AutoKey,
                                                     SkeletalIcons::AutoKey, SkeletalGizmoHelper::AutoKeyActiveTint))
        m_AutoKey = !m_AutoKey;

    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(100.0f);
    TimeGUI::SliderFloat("##TLSpeed", &m_PlaybackSpeed, 0.1f, 3.0f, "%.1fx");

    TimeGUI::SameLine();
    TimeGUI::Text("%.2fs / %.2fs", m_CurrentTime, maxDuration);

    // Clip Selector & Quick Add
    if (m_ActiveAsset)
    {
        TimeGUI::SameLine();
        TimeGUI::Spacing();
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(130.0f);
        if (TimeGUI::BeginCombo("##TLClipCombo", m_SelectedAnimation.c_str()))
        {
            for (const auto &pair : m_ActiveAsset->GetAnimations())
            {
                if (TimeGUI::Selectable(pair.first.c_str(), m_SelectedAnimation == pair.first))
                {
                    m_SelectedAnimation = pair.first;
                    m_CurrentTime = 0.0f;
                    m_SelectedKey.Clear();
                    SyncEvaluatorFromAsset(true);
                }
            }
            TimeGUI::EndCombo();
        }
        TimeGUI::SameLine();
        if (EditorUtils::ButtonWithIcon("+ Clip##TLNewClip", SkeletalIcons::NewRig, TEVector4(0, 0, 0, 0),
                                        TEVector2(70, 24)))
        {
            TEString clipName = "clip_" + TEString::FromInt(TECast<int>(m_ActiveAsset->GetAnimations().size()));
            auto nc = CreateRef<AnimationClip>();
            nc->Name = clipName;
            nc->Duration = 1.0f;
            nc->IsLooping = true;
            m_ActiveAsset->AddAnimation(clipName, nc);
            m_SelectedAnimation = clipName;
            m_CurrentTime = 0.0f;
            MarkDirty();
            SaveUndoState();
        }
        if (clip)
        {
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(72.0f);
            if (TimeGUI::DragFloat("##TLDur", &clip->Duration, 0.05f, 0.1f, 60.0f, "%.2fs"))
            {
                if (m_CurrentTime > clip->Duration)
                    m_CurrentTime = clip->Duration;
                MarkDirty();
            }
            TimeGUI::SameLine();
            TimeGUI::TextDisabled("Dur");
        }
    }

    // Tabs for Dopesheet (scrollable) and Clips manager
    if (TimeGUI::BeginTabBar("##TimelineTabs"))
    {
        if (TimeGUI::BeginTabItem("Dopesheet"))
        {
            // Manual Key Buttons + Selected Keyframe Easing / Delete
            if (EditorUtils::ButtonWithIcon("+Pos##KeyP", SkeletalIcons::Keyframe, TEVector4(0, 0, 0, 0),
                                            TEVector2(66, 22)))
                InsertBoneKey(m_SelectedBoneIndex, SelectedKeyChannel::Translation);
            TimeGUI::SameLine();
            if (EditorUtils::ButtonWithIcon("+Rot##KeyR", SkeletalIcons::Keyframe, TEVector4(0, 0, 0, 0),
                                            TEVector2(66, 22)))
                InsertBoneKey(m_SelectedBoneIndex, SelectedKeyChannel::Rotation);
            TimeGUI::SameLine();
            if (EditorUtils::ButtonWithIcon("+Scl##KeyS", SkeletalIcons::Keyframe, TEVector4(0, 0, 0, 0),
                                            TEVector2(66, 22)))
                InsertBoneKey(m_SelectedBoneIndex, SelectedKeyChannel::Scale);
            if (m_SelectedIKIndex >= 0)
            {
                TimeGUI::SameLine();
                if (EditorUtils::ButtonWithIcon("+IK Mix##KeyIK", SkeletalIcons::Keyframe, TEVector4(0, 0, 0, 0),
                                                TEVector2(82, 22)))
                    InsertIKMixKey(m_SelectedIKIndex);
            }

            if (m_SelectedKey.IsValid() && clip)
            {
                EasingCurve *curvePtr = nullptr;
                if (m_SelectedKey.Channel == SelectedKeyChannel::IKMix)
                {
                    if (IKTimeline *tl = clip->FindIKTimeline(m_SelectedKey.OwnerName))
                        if (m_SelectedKey.KeyIndex < TECast<int>(tl->MixKeys.Num()))
                            curvePtr = &tl->MixKeys[m_SelectedKey.KeyIndex].Curve;
                }
                else if (BoneTimeline *tl = clip->FindBoneTimeline(m_SelectedKey.OwnerName))
                {
                    if (m_SelectedKey.Channel == SelectedKeyChannel::Translation &&
                        m_SelectedKey.KeyIndex < TECast<int>(tl->TranslationKeys.Num()))
                        curvePtr = &tl->TranslationKeys[m_SelectedKey.KeyIndex].Curve;
                    else if (m_SelectedKey.Channel == SelectedKeyChannel::Rotation &&
                             m_SelectedKey.KeyIndex < TECast<int>(tl->RotationKeys.Num()))
                        curvePtr = &tl->RotationKeys[m_SelectedKey.KeyIndex].Curve;
                    else if (m_SelectedKey.Channel == SelectedKeyChannel::Scale &&
                             m_SelectedKey.KeyIndex < TECast<int>(tl->ScaleKeys.Num()))
                        curvePtr = &tl->ScaleKeys[m_SelectedKey.KeyIndex].Curve;
                }

                if (curvePtr)
                {
                    TimeGUI::SameLine();
                    TimeGUI::SetNextItemWidth(100.0f);
                    if (TimeGUI::BeginCombo("Ease##KeyEase", CurveLabel(*curvePtr)))
                    {
                        EasingCurve options[5] = {EasingCurve::Linear, EasingCurve::EaseIn, EasingCurve::EaseOut,
                                                  EasingCurve::EaseInOut, EasingCurve::Stepped};
                        for (int i = 0; i < 5; ++i)
                        {
                            if (TimeGUI::Selectable(CurveLabel(options[i]), *curvePtr == options[i]))
                            {
                                *curvePtr = options[i];
                                MarkDirty();
                                SaveUndoState();
                            }
                        }
                        TimeGUI::EndCombo();
                    }
                    TimeGUI::SameLine();
                    if (EditorUtils::DangerIconButton("Del Key##DelKF", SkeletalIcons::Delete, TEVector2(80, 22)))
                        DeleteSelectedKeyframe();
                }
            }

            float availW = Max(200.0f, TimeGUI::GetContentRegionAvail().x);
            float availH = Max(50.0f, TimeGUI::GetContentRegionAvail().y);
            DrawDopesheetGrid(availW, availH);

            TimeGUI::EndTabItem();
        }

        if (TimeGUI::BeginTabItem("Clips"))
        {
            TimeGUI::BeginChild("##ClipsScroll", TEVector2(0, 0), false);
            if (m_ActiveAsset)
            {
                TEString clipToRemove;
                for (const auto &pair : m_ActiveAsset->GetAnimations())
                {
                    const TEString &cName = pair.first;
                    TERef<AnimationClip> cPtr = pair.second;
                    if (!cPtr)
                        continue;

                    bool selected = (m_SelectedAnimation == cName);
                    if (TimeGUI::Selectable((cName + "##clipTab_" + cName).c_str(), selected, 0, TEVector2(180, 22)))
                    {
                        m_SelectedAnimation = cName;
                        m_CurrentTime = 0.0f;
                        m_SelectedKey.Clear();
                        SyncEvaluatorFromAsset(true);
                    }
                    TimeGUI::SameLine();
                    TimeGUI::Text("Duration: %.2fs  |  Tracks: %d", cPtr->Duration,
                                  TECast<int>(cPtr->BoneTimelines.size()));
                    if (m_ActiveAsset->GetAnimations().size() > 1)
                    {
                        TimeGUI::SameLine();
                        if (EditorUtils::DangerIconButton(("Delete##delClip_" + cName).c_str(), SkeletalIcons::Delete,
                                                          TEVector2(74, 22)))
                            clipToRemove = cName;
                    }
                }
                if (!clipToRemove.IsEmpty())
                {
                    m_ActiveAsset->RemoveAnimation(clipToRemove);
                    m_SelectedAnimation = m_ActiveAsset->GetAnimations().begin()->first;
                    m_CurrentTime = 0.0f;
                    m_SelectedKey.Clear();
                    MarkDirty();
                    SyncEvaluatorFromAsset(true);
                    SaveUndoState();
                }
            }
            TimeGUI::EndChild();
            TimeGUI::EndTabItem();
        }

        TimeGUI::EndTabBar();
    }

    TimeGUI::EndChild();
}

void SkeletalAnimationEditorMode::DrawDopesheetGrid(float width, float height)
{
    TERef<AnimationClip> clip = GetActiveClip();
    if (!m_ActiveAsset || !clip)
        return;

    float duration = Max(0.1f, clip->Duration);
    float labelColW = 150.0f;
    float trackW = Max(120.0f, width - labelColW - 20.0f);
    float rowH = 20.0f;
    float rulerH = 20.0f;

    const auto &bones = m_ActiveAsset->GetHierarchy().GetBones();
    const auto &iks = m_ActiveAsset->GetIKConstraints();
    float totalContentH = rulerH + (bones.Num() + iks.Num()) * rowH + 6.0f;

    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(0, 0));
    TimeGUI::BeginChild("##DopesheetScroll", TEVector2(width, height), false);

    TEVector2 viewPos = TimeGUI::GetCursorScreenPos();
    float scrollY = TimeGUI::GetScrollY();
    TEVector2 clipMin(viewPos.x, viewPos.y + scrollY);
    TEVector2 clipMax(viewPos.x + width, viewPos.y + scrollY + height);

    TEVector2 origin = viewPos;
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(clipMin, clipMax, true);

    float rulerY = clipMin.y;
    TEVector2 rulerMin(origin.x + labelColW, rulerY);
    TEVector2 rulerMax(origin.x + labelColW + trackW, rulerY + rulerH);

    // Track rows (scrolled)
    float y = origin.y + rulerH;
    TEVector2 mouse = TimeGUI::GetMousePos();
    bool mouseInView = (mouse.x >= clipMin.x && mouse.x <= clipMax.x && mouse.y >= clipMin.y && mouse.y <= clipMax.y);

    auto DrawKeyDiamonds =
        [&](const TEString &owner, SelectedKeyChannel chan, float yCenter, unsigned int col, const auto &keys)
    {
        for (int k = 0; k < TECast<int>(keys.Num()); ++k)
        {
            float kx = rulerMin.x + Clamp(keys[k].Time / duration, 0.0f, 1.0f) * trackW;
            bool sel =
                (m_SelectedKey.Channel == chan && m_SelectedKey.OwnerName == owner && m_SelectedKey.KeyIndex == k);
            float r = sel ? 6.0f : 4.5f;
            TEVector2 dia[4] = {{kx, yCenter - r}, {kx + r, yCenter}, {kx, yCenter + r}, {kx - r, yCenter}};
            dl.AddConvexPolyFilled(dia, 4, sel ? 0xFFFFFFFF : col);
            dl.AddPolyline(dia, 4, sel ? col : 0xFF0F172A, 1, 1.2f);

            if (mouseInView && Hypot(mouse.x - kx, mouse.y - yCenter) <= 7.0f &&
                TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                m_SelectedKey.Channel = chan;
                m_SelectedKey.OwnerName = owner;
                m_SelectedKey.KeyIndex = k;
                m_IsDraggingKey = true;
            }
        }
    };

    for (size_t i = 0; i < bones.Num(); ++i)
    {
        const BoneNode &b = bones[i];
        dl.AddRectFilled(TEVector2(origin.x, y), TEVector2(origin.x + width, y + rowH),
                         (i % 2 == 0) ? 0xFF0F172A : 0xFF131C2E);
        dl.AddText(TEVector2(origin.x + 6.0f, y + 3.0f),
                   (TECast<int>(i) == m_SelectedBoneIndex) ? 0xFFF1C40F : 0xFFE2E8F0, b.Name.c_str());

        if (BoneTimeline *tl = clip->FindBoneTimeline(b.Name))
        {
            DrawKeyDiamonds(b.Name, SelectedKeyChannel::Translation, y + rowH * 0.5f, 0xFF38BDF8, tl->TranslationKeys);
            DrawKeyDiamonds(b.Name, SelectedKeyChannel::Rotation, y + rowH * 0.5f, 0xFFFBBF24, tl->RotationKeys);
            DrawKeyDiamonds(b.Name, SelectedKeyChannel::Scale, y + rowH * 0.5f, 0xFF34D399, tl->ScaleKeys);
        }
        y += rowH;
    }

    for (size_t i = 0; i < iks.Num(); ++i)
    {
        const IKConstraint &ik = iks[i];
        dl.AddRectFilled(TEVector2(origin.x, y), TEVector2(origin.x + width, y + rowH), 0xFF1F1630);
        dl.AddText(TEVector2(origin.x + 6.0f, y + 3.0f), 0xFFF472B6, ("IK: " + ik.Name).c_str());
        if (IKTimeline *tl = clip->FindIKTimeline(ik.Name))
            DrawKeyDiamonds(ik.Name, SelectedKeyChannel::IKMix, y + rowH * 0.5f, 0xFFF472B6, tl->MixKeys);
        y += rowH;
    }

    // Divider between labels and timeline track area
    dl.AddLine(TEVector2(origin.x + labelColW, clipMin.y), TEVector2(origin.x + labelColW, clipMax.y), 0xFF475569,
               1.0f);

    // Sticky Ruler drawn on top of scrolled rows
    dl.AddRectFilled(TEVector2(origin.x, rulerY), TEVector2(origin.x + width, rulerY + rulerH), 0xFF1E293B);
    dl.AddLine(TEVector2(origin.x, rulerY + rulerH), TEVector2(origin.x + width, rulerY + rulerH), 0xFF475569, 1.0f);

    int tickCount = 10;
    for (int i = 0; i <= tickCount; ++i)
    {
        float t = (duration * i) / tickCount;
        float x = rulerMin.x + (t / duration) * trackW;
        dl.AddLine(TEVector2(x, rulerY + 4.0f), TEVector2(x, rulerY + rulerH), 0xFF64748B, 1.0f);
        TEString lbl = TEString::FromFloat(t, 1) + "s";
        float labelX = (i == tickCount) ? (x - 28.0f) : (x + 2.0f);
        dl.AddText(TEVector2(labelX, rulerY + 2.0f), 0xFFCBD5E1, lbl.c_str());
    }

    bool inRuler = (mouseInView && mouse.x >= rulerMin.x && mouse.x <= rulerMax.x && mouse.y >= rulerY &&
                    mouse.y <= rulerY + rulerH);
    if (inRuler && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
        m_IsScrubbingRuler = true;
    if (m_IsScrubbingRuler)
    {
        if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
        {
            float ratio = Clamp((mouse.x - rulerMin.x) / trackW, 0.0f, 1.0f);
            m_CurrentTime = ratio * duration;
            m_WorkMode = SkeletalWorkMode::Animate;
            m_Evaluator.EvaluateAtTime(clip, m_CurrentTime, TEMatrix4(1.0f));
        }
        else
        {
            m_IsScrubbingRuler = false;
        }
    }

    // Handle dragging selected keyframe horizontally
    if (m_IsDraggingKey && m_SelectedKey.IsValid())
    {
        if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
        {
            float newTime = Clamp((mouse.x - rulerMin.x) / trackW, 0.0f, 1.0f) * duration;
            if (m_SelectedKey.Channel == SelectedKeyChannel::IKMix)
            {
                if (IKTimeline *tl = clip->FindIKTimeline(m_SelectedKey.OwnerName))
                    if (m_SelectedKey.KeyIndex < TECast<int>(tl->MixKeys.Num()))
                        tl->MixKeys[m_SelectedKey.KeyIndex].Time = newTime;
            }
            else if (BoneTimeline *tl = clip->FindBoneTimeline(m_SelectedKey.OwnerName))
            {
                if (m_SelectedKey.Channel == SelectedKeyChannel::Translation &&
                    m_SelectedKey.KeyIndex < TECast<int>(tl->TranslationKeys.Num()))
                    tl->TranslationKeys[m_SelectedKey.KeyIndex].Time = newTime;
                else if (m_SelectedKey.Channel == SelectedKeyChannel::Rotation &&
                         m_SelectedKey.KeyIndex < TECast<int>(tl->RotationKeys.Num()))
                    tl->RotationKeys[m_SelectedKey.KeyIndex].Time = newTime;
                else if (m_SelectedKey.Channel == SelectedKeyChannel::Scale &&
                         m_SelectedKey.KeyIndex < TECast<int>(tl->ScaleKeys.Num()))
                    tl->ScaleKeys[m_SelectedKey.KeyIndex].Time = newTime;
            }
            MarkDirty();
        }
        else
        {
            m_IsDraggingKey = false;
            SaveUndoState();
        }
    }

    // Playhead vertical line clipped strictly inside dopesheet view
    float playheadX = rulerMin.x + Clamp(m_CurrentTime / duration, 0.0f, 1.0f) * trackW;
    dl.AddLine(TEVector2(playheadX, clipMin.y), TEVector2(playheadX, clipMax.y), 0xFFF43F5E, 2.0f);

    dl.PopClipRect();

    // Inform TimeGUI of true content height so vertical scrolling works for many tracks
    TimeGUI::Dummy(TEVector2(width - 4.0f, totalContentH));

    TimeGUI::EndChild();
    TimeGUI::PopStyleVar();
}

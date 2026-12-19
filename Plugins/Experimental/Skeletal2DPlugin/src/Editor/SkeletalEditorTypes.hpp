#pragma once

#include "../Core/AnimationTrack.hpp"
#include "../Core/BoneHierarchy.hpp"
#include "../Core/IKConstraint.hpp"
#include "../Core/SkinTable.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"
#include "PreRequisites.h"

enum class SkeletalWorkMode
{
    Setup,
    Animate
};

enum class SkeletalEditorTool
{
    Select,
    CreateBone,
    Translate,
    Rotate,
    Scale,
    AttachTexture,
    AddSocket,
    AddIK
};

enum class SkeletalGizmoMode
{
    None = 0,
    Translate = 1,
    Rotate = 2,
    Scale = 3
};

enum class SkeletalGizmoAxis
{
    None = 0,
    X = 1,
    Y = 2,
    XY = 3,
    Ring = 4,
    ScaleX = 5,
    ScaleY = 6,
    ScaleXY = 7
};

struct SkeletalGizmoState
{
    SkeletalGizmoMode Mode = SkeletalGizmoMode::None;
    SkeletalGizmoAxis HoveredAxis = SkeletalGizmoAxis::None;
    SkeletalGizmoAxis ActiveAxis = SkeletalGizmoAxis::None;
    bool IsDragging = false;
    TEVector2 DragStartMouse = TEVector2(0.0f, 0.0f);
    TEVector2 LastMouse = TEVector2(0.0f, 0.0f);
    TEVector2 PivotScreen = TEVector2(0.0f, 0.0f);
    float StartAngleDeg = 0.0f;
    float CurrentAngleDeg = 0.0f;
    float LastAngleDeg = 0.0f;
    TEVector2 AccumulatedScale = TEVector2(1.0f, 1.0f);
};

enum class SelectedKeyChannel
{
    None = 0,
    Translation,
    Rotation,
    Scale,
    IKMix
};

struct SelectedKeyframeRef
{
    SelectedKeyChannel Channel = SelectedKeyChannel::None;
    TEString OwnerName; // Bone name or IK constraint name
    int KeyIndex = -1;

    bool IsValid() const { return Channel != SelectedKeyChannel::None && KeyIndex >= 0 && !OwnerName.IsEmpty(); }
    void Clear()
    {
        Channel = SelectedKeyChannel::None;
        OwnerName.Clear();
        KeyIndex = -1;
    }
};

struct SkeletalModeState
{
    BoneHierarchy Hierarchy;
    SkinData ActiveSkin;
    TEArray<IKConstraint> IKConstraints;
    TEArray<BoneSocketDef> Sockets;
    TEMap<TEString, TERef<AnimationClip>> Animations;
    TEString SelectedAnimation;
    int SelectedBoneIndex = -1;
    int SelectedIKIndex = -1;
    int SelectedSocketIndex = -1;
    float CurrentTime = 0.0f;
};

struct BoneCreationDrag
{
    bool IsDragging = false;
    TEVector2 StartPos = TEVector2(0.0f, 0.0f);
    TEVector2 CurrentPos = TEVector2(0.0f, 0.0f);
    int ParentCandidateIndex = -1;
};

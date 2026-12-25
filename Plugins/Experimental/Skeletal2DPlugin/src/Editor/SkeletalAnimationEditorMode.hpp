#pragma once

#include "../Assets/SkeletalDataAsset.hpp"
#include "../Core/SkeletalPoseEvaluator.hpp"
#include "EditorMode.hpp"
#include "PreRequisites.h"
#include "SkeletalEditorTypes.hpp"
#include "SkeletalGizmoHelper.hpp"
#include "TimeGUI.hpp"

class SkeletalAnimationEditorMode : public EditorMode
{
public:
    SkeletalAnimationEditorMode();
    virtual ~SkeletalAnimationEditorMode() override = default;

    virtual void OnEnter() override;
    virtual void OnUpdate(float dt) override;
    virtual void OnTimeGUIRender() override;
    virtual void OnExit() override;
    virtual bool OnShortcut(const TEString &shortcutId) override;

    virtual bool ShouldHideStandardPanels() const override { return true; }
    virtual bool WantsFullscreenWorkspace() const override { return true; }

    virtual TEString GetName() const override { return "Skeletal Rig"; }
    virtual TEString GetWorkspaceWindowName() const override { return "Skeletal Rig Studio"; }
    virtual TEString GetIcon() const override
    {
        return "Plugins/Experimental/Skeletal2DPlugin/Resources/Icons/PluginIcon.png";
    }

    // Asset Management
    void SetActiveAsset(TERef<SkeletalDataAsset> asset);
    TERef<SkeletalDataAsset> GetActiveAsset() const { return m_ActiveAsset; }
    bool LoadAssetFromPath(const TEString &path);
    void NewRig();
    void OpenAssetDialog();
    void SaveAsset();
    void SaveAssetAsDialog();
    void RefreshTextureAssets();

    // Undo / Redo
    void SaveUndoState();
    void Undo();
    void Redo();

    // Bone / Attachment / IK / Socket Operations
    void CreateBone(const TEString &name, int parentIndex, const TEVector2 &startPos, const TEVector2 &endPos);
    void DeleteBone(int boneIndex);
    void AttachTextureToSelectedBone(const TEString &texturePath);
    int CreateIKFromSelectedBone(int chainLength = 2);
    void DeleteIKConstraint(int ikIndex);
    int CreateSocketOnSelectedBone();
    void DeleteSocket(int socketIndex);

    // Keyframe Operations
    void InsertBoneKey(int boneIndex, SelectedKeyChannel channel);
    void InsertIKMixKey(int ikIndex);
    void DeleteSelectedKeyframe();
    TERef<AnimationClip> GetActiveClip() const;

    // Static handoff helper so SkeletalAssetEditor can open a SkeletalData (.teasset) directly in this studio mode
    static void QueueOpenAssetPath(const TEString &path);

private:
    // Drawing UI Panels
    void DrawTopHeader();
    void DrawToolSidebar();
    void DrawInteractiveCanvas();
    void DrawOutlinerAndInspector();
    void DrawBoneTreeRecursive(int boneIndex, int depth);
    void DrawTimelineDock(float height);
    void DrawDopesheetGrid(float width, float height);

    // Camera / Stage Navigation
    void ResetCamera();
    void FrameStage();
    void ClampCamera();
    float GetMinZoomForCanvas(const TEVector2 &canvasSize) const;

    // Canvas Rendering Helpers
    void RenderStage(TimeGUI::TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &canvasSize);
    void RenderAttachments(TimeGUI::TimeGUIDrawList &dl, const BoneHierarchy &poseHierarchy,
                           const TEVector2 &canvasOrigin);
    void RenderBones(TimeGUI::TimeGUIDrawList &dl, const BoneHierarchy &poseHierarchy, const TEVector2 &canvasOrigin);
    void RenderIKConstraints(TimeGUI::TimeGUIDrawList &dl, const BoneHierarchy &poseHierarchy,
                             const TEVector2 &canvasOrigin);
    void RenderSockets(TimeGUI::TimeGUIDrawList &dl, const BoneHierarchy &poseHierarchy, const TEVector2 &canvasOrigin);
    void HandleCanvasGizmo(TimeGUI::TimeGUIDrawList &dl, BoneHierarchy &poseHierarchy, const TEVector2 &canvasOrigin,
                           const TEVector2 &mousePos, bool hovered);

    // Coordinate Conversion & Picking
    TEVector2 ScreenToCanvas(const TEVector2 &screenPos, const TEVector2 &canvasOrigin,
                             const TEVector2 &canvasSize) const;
    TEVector2 CanvasToScreen(const TEVector2 &canvasPos, const TEVector2 &canvasOrigin,
                             const TEVector2 &canvasSize) const;
    int PickBoneAtPosition(const BoneHierarchy &poseHierarchy, const TEVector2 &canvasPos,
                           float tolerance = 14.0f) const;
    int PickIKTargetAtPosition(const BoneHierarchy &poseHierarchy, const TEVector2 &canvasPos,
                               float tolerance = 16.0f) const;
    int PickSocketAtPosition(const BoneHierarchy &poseHierarchy, const TEVector2 &canvasPos,
                             float tolerance = 14.0f) const;

    void SyncEvaluatorFromAsset(bool reevaluate = true);
    void SyncTexturePickerForSelectedBone();
    void MarkDirty() { m_IsDirty = true; }
    TERef<Texture> ResolveTextureCached(const TEString &path, AssetHandle handle = 0);

private:
    TERef<SkeletalDataAsset> m_ActiveAsset = nullptr;
    SkeletalPoseEvaluator m_Evaluator;

    // Work Mode & Active Tool
    SkeletalWorkMode m_WorkMode = SkeletalWorkMode::Setup;
    SkeletalEditorTool m_ActiveTool = SkeletalEditorTool::Select;
    SkeletalGizmoState m_GizmoState;

    // Selection
    int m_SelectedBoneIndex = -1;
    int m_SelectedIKIndex = -1;
    int m_SelectedSocketIndex = -1;
    TEString m_SelectedSlotName;
    TEString m_SelectedAnimation = "idle";
    SelectedKeyframeRef m_SelectedKey;
    bool m_IsDraggingKey = false;
    bool m_IsScrubbingRuler = false;

    // Asset State
    TEString m_ActiveAssetPath;
    bool m_IsDirty = false;
    TEString m_NewClipName = "new_clip";

    // Playback
    float m_CurrentTime = 0.0f;
    bool m_IsPlaying = false;
    float m_PlaybackSpeed = 1.0f;
    bool m_Loop = true;
    bool m_AutoKey = true;

    // Viewport Navigation (Bounded Animation Stage)
    TEVector2 m_CanvasPan = TEVector2(0.0f, 0.0f);
    float m_CanvasZoom = 1.0f;
    TEVector2 m_LastCanvasSize = TEVector2(800.0f, 500.0f);
    TEVector2 m_StageSize = TEVector2(1024.0f, 1024.0f);
    bool m_NeedsInitialFrame = true;

    // Bone Creation Dragging State
    BoneCreationDrag m_BoneDrag;

    // Texture Cache for Live Canvas Rendering (Texture2D .teasset assets only)
    TEMap<TEString, TERef<Texture>> m_TextureCache;
    TEMap<TEString, AssetHandle> m_SlotTextureHandles;
    AssetHandle m_PickerTexHandle = 0;
    TERef<Texture> m_PickerTexRef = nullptr;
    int m_LastSyncedPickerBoneIndex = -2;

    // Undo / Redo
    TEArray<SkeletalModeState> m_UndoStack;
    TEArray<SkeletalModeState> m_RedoStack;
    bool m_IsUndoingRedoing = false;

    // Pending asset handoff path from AssetEditor
    static TEString s_PendingOpenAssetPath;
};

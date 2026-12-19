#pragma once

#include "../Assets/SkeletalDataAsset.hpp"
#include "../Core/SkeletalPoseEvaluator.hpp"
#include "AssetEditor.hpp"
#include "TimeGUI.hpp"

class SkeletalAssetEditor : public AssetEditor
{
public:
    SkeletalAssetEditor();
    virtual ~SkeletalAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "Skeletal2D"; }
    virtual TEString GetAssetExtension() const override { return ".teskeleton"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".teskeleton", ".tespine"}; }
    virtual TEString GetAssetCategory() const override { return "Animation"; }
    virtual TEString GetAssetDescription() const override { return "2D Skeletal Mesh & Bone Rig Asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    void DrawPreviewViewport(float width, float height);
    void DrawBoneTreeRecursive(int boneIndex, int depth, bool isLastChild);
    void DrawSelectedBoneDetails();

    TERef<SkeletalDataAsset> m_ActiveAsset = nullptr;
    SkeletalPoseEvaluator m_Evaluator;
    int m_SelectedBoneIndex = -1;
    float m_CurrentTime = 0.0f;
    bool m_IsPlaying = false;
    TEString m_SelectedAnimation = "idle";

    // Preview viewport camera
    TEVector2 m_PreviewPan = TEVector2(0.0f, 0.0f);
    float m_PreviewZoom = 1.0f;
    TEMap<TEString, TERef<Texture>> m_TextureCache;
};

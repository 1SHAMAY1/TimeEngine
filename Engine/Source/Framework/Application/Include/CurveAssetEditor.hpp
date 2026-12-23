#pragma once

#include "AssetEditor.hpp"
#include "CurveColorAsset.hpp"
#include "CurveFloatAsset.hpp"
#include "CurveVectorAsset.hpp"
#include "EngineTypes/TEMap.hpp"

struct CurveChannelDesc
{
    TEString Name;
    TEColor Color;
    TECurveFloat *Curve = nullptr;
};

struct CurveEditorTabState
{
    int32 SelectedChannel = 0;
    int32 SelectedKey = 0;
    int32 DraggingChannel = -1;
    int32 DraggingKey = -1;
    int32 DraggingTangent = 0; // 0 = none, 1 = arrive, 2 = leave
    bool ChannelVisible[4] = {true, true, true, true};
    bool ViewInitialized = false;
    float32 ViewMinT = 0.0f;
    float32 ViewMaxT = 1.0f;
    float32 ViewMinV = -0.1f;
    float32 ViewMaxV = 1.1f;
};

class TE_API CurveAssetEditorBase : public AssetEditor
{
public:
    virtual ~CurveAssetEditorBase() override = default;

protected:
    CurveEditorTabState &GetTabState(const TEString &assetPath);
    bool DrawCurveWorkspace(EditorTab &tab, const TEString &title, TEArray<CurveChannelDesc> &channels,
                            const TECurveColor *colorGradientPreview = nullptr);

private:
    TEMap<TEString, CurveEditorTabState> m_TabStates;
};

class TE_API CurveFloatAssetEditor : public CurveAssetEditorBase
{
public:
    virtual ~CurveFloatAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "CurveFloat"; }
    virtual TEString GetAssetCategory() const override { return "Math"; }
    virtual TEString GetAssetDescription() const override { return "Standalone float curve asset (.teasset)"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
};

class TE_API CurveVectorAssetEditor : public CurveAssetEditorBase
{
public:
    virtual ~CurveVectorAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "CurveVector"; }
    virtual TEString GetAssetCategory() const override { return "Math"; }
    virtual TEString GetAssetDescription() const override { return "Standalone 3D vector curve asset (.teasset)"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
};

class TE_API CurveColorAssetEditor : public CurveAssetEditorBase
{
public:
    virtual ~CurveColorAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "CurveColor"; }
    virtual TEString GetAssetCategory() const override { return "Math"; }
    virtual TEString GetAssetDescription() const override { return "Standalone RGBA color gradient curve (.teasset)"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
};

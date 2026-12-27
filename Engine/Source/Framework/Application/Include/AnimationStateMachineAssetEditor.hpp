#pragma once

#include "AnimationStateMachine.hpp"
#include "DualViewAssetEditor.hpp"
#include "EngineTypes/TEMap.hpp"
#include "FlipBookAnimation.hpp"
#include "TScriptInstance.hpp"
#include "Texture.hpp"

struct AnimSMTabData
{
    TERef<AnimationStateMachine> FSM;
    TERef<TScriptInstance> PreviewScript;
    TEString CompiledPreviewSource;
    TEMap<TEString, TERef<FlipBookAnimation>> FlipBookCache;
    TEMap<TEString, TERef<Texture2D>> TextureCache;
    TEString CurrentPreviewState = "Idle";
    TEString SelectedState = "Idle";
    TEString NewStateName = "Attack";
    TEString RenameStateBuf;
    float32 PreviewTime = 0.0f;
    float32 PreviewSpeed = 1.0f;
    bool IsPlaying = true;
    bool ShowAddState = false;
    bool ShowEditState = false;
};

class TE_API AnimationStateMachineAssetEditor : public DualViewAssetEditor
{
public:
    virtual ~AnimationStateMachineAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "AnimationStateMachine"; }
    virtual TEString GetAssetCategory() const override { return "Animation"; }
    virtual TEString GetAssetDescription() const override { return "FSM-backed TScript animation state machine asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "// AnimationStateMachine - " + name +
               "\n// Parameters are declared in the Variable Container (Left).\n"
               "// States & FlipBooks are managed in the State Manager (Bottom-Right).\n\n"
               "on_ready() {\n"
               "    SetState(\"Idle\");\n"
               "}\n\n"
               "on_update(dt) {\n"
               "    if (Jump) {\n"
               "        SetState(\"Jump\");\n"
               "        Jump = false;\n"
               "    } else if (IsGrounded == false) {\n"
               "        SetState(\"Jump\");\n"
               "    } else if (Speed > 0.1) {\n"
               "        SetState(\"Run\");\n"
               "    } else {\n"
               "        SetState(\"Idle\");\n"
               "    }\n"
               "}\n";
    }
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual TEString GetReflectedClassName() const override { return "AnimationStateMachine"; }
    virtual TEString GetDefaultParentClassName() const override { return "AnimationStateMachine"; }
    virtual bool HasPreview() const override { return true; }
    virtual bool UsesMultiPaneLayout() const override { return true; }
    virtual bool UsesECSTree() const override { return false; }
    virtual bool AllowClassDeclInCode() const override { return false; }
    virtual bool AllowTopLevelVarInCode() const override { return false; }

    virtual bool SaveSource(EditorTab &tab, const TEString &source) override;
    virtual void OnInitVariables(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnVariablesChanged(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawPreview(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    AnimSMTabData &GetOrCreateAnimData(EditorTab &tab);
    void SyncVariablesToFSM(DualViewTabState &state, AnimSMTabData &animData);
    TEString EvaluatePreviewStateFromScript(DualViewTabState &state, AnimSMTabData &animData, float32 dt);
    TERef<FlipBookAnimation> GetOrLoadFlipBook(AnimSMTabData &animData, const TEString &path);
    TERef<Texture2D> GetOrLoadTexture(AnimSMTabData &animData, const TEString &path);

    TEMap<TEString, TERef<AnimSMTabData>> m_AnimTabs;
};

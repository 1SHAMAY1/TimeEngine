#pragma once

#include "DualViewAssetEditor.hpp"
#include "AnimationStateMachine2D.hpp"
#include "FlipBookAnimation.hpp"

struct EditorAnimVariable
{
    TEString Name;
    AnimParamType Type = AnimParamType::Float;
    int IntVal = 0;
    float FloatVal = 0.0f;
    bool BoolVal = false;
    TEString StringVal;
};

struct EditorAnimStateInfo
{
    TEString Name = "Idle";
    bool Loop = true;
    float Speed = 1.0f;
    TEString Shape = "box"; // "box", "circle", "triangle"
    TEString ClipPath;
};

class TE_API AnimationStateMachineAssetEditor : public DualViewAssetEditor
{
public:
    AnimationStateMachineAssetEditor();
    virtual ~AnimationStateMachineAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "AnimationStateMachine"; }
    virtual TEString GetAssetExtension() const override { return ".teanimstate"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".teanimstate", ".teanimstate2d"}; }
    virtual TEString GetAssetCategory() const override { return "2D Animation"; }
    virtual TEString GetAssetDescription() const override { return "2D/3D Animation State Machine Editor"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "---BeginTScript---\n"
               "class " + name + "\n\n"
               "    on_ready() {\n"
               "        // States (Idle, Run, Jump) & variables are configured in the Inspector.\n"
               "        Anim.SetState(\"Idle\");\n"
               "        Anim.SetProcedural(\"bob\", 10.0, 2.0);\n"
               "    }\n\n"
               "    on_update(float dt) {\n"
               "        string cur = Anim.GetState();\n"
               "        float spd = Anim.GetFloat(\"speed\");\n"
               "        bool grounded = Anim.GetBool(\"isGrounded\");\n\n"
               "        if (!grounded) {\n"
               "            Anim.SetState(\"Jump\");\n"
               "            Anim.SetProcedural(\"pulse\", 14.0, 3.0);\n"
               "        } else if (spd > 1.0) {\n"
               "            Anim.SetState(\"Run\");\n"
               "            Anim.SetProcedural(\"bob\", 12.0, 4.0);\n"
               "        } else {\n"
               "            Anim.SetState(\"Idle\");\n"
               "            Anim.SetProcedural(\"bob\", 6.0, 1.5);\n"
               "        }\n"
               "    }\n"
               "---EndTScript---\n\n"
               "---BeginMetadata---\n"
               "AssetType: AnimationStateMachine\n"
               "AnimState: Idle|true|1.0|box|\n"
               "AnimState: Run|true|1.5|circle|\n"
               "AnimState: Jump|false|1.2|triangle|\n"
               "AnimVar: float|speed|0.0\n"
               "AnimVar: bool|isGrounded|true\n"
               "---EndMetadata---\n";
    }

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnDrawViewport(EditorTab &tab, const TEVector2 &size) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual bool OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph) override;
    virtual bool OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph) override;

private:
    int FindSelectedStateIndex() const;

    float m_PreviewTime = 1.0f;
    float m_AnimPhase = 0.0f;
    bool m_IsPlaying = true;
    int m_SelectedStateIndex = 0;

    // Script-driven runtime preview overrides (only active when code calls Anim.SetProcedural / etc.)
    TEString m_ScriptProceduralMode = "none";
    float m_ScriptProceduralAmplitude = 10.0f;
    float m_ScriptProceduralSpeed = 1.0f;
    bool m_ScriptHasAnimLogic = false;
    TEString m_LastScript;
    TEArray<EditorAnimVariable> m_Variables;
    TEArray<EditorAnimStateInfo> m_States;

    TEString m_RenameStateBuf;
    int m_LastRenameSyncStateIndex = -1;
    TEString m_NewVarName;
    int m_NewVarTypeIdx = 0; // 0=Float, 1=Int, 2=Bool, 3=String

    TEString m_CachedFlipBookPath;
    TERef<FlipBookAnimation> m_CachedFlipBook;
    TEString m_CachedClipTexPath;
    TERef<class Texture> m_CachedClipTex;
};

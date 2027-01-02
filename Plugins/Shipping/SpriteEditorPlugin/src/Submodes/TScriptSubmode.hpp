#pragma once

#include "../SpriteEditorTypes.hpp"
#include "../SpriteEditorUtils.hpp"
#include "ISubmode.hpp"
#include "SpriteTScriptHost.hpp"
#include "Widgets/UICodeEdit.hpp"

class TScriptSubmode : public ISubmode
{
public:
    TScriptSubmode();
    virtual ~TScriptSubmode() = default;

    virtual void OnEnter(SpriteMode *mode) override;
    virtual void OnUpdate(float dt, SpriteMode *mode) override;
    virtual void OnTimeGUIRender(SpriteEditorLayer *layer, SpriteMode *mode) override;
    virtual void OnExit(SpriteMode *mode) override;
    virtual bool OnShortcut(const TEString &shortcutId, SpriteMode *mode) override;

    virtual TEString GetName() const override { return "TScript"; }
    virtual TEString GetIcon() const override { return "T"; }

    SpriteTScriptHost &GetHost() { return m_Host; }
    const SpriteTScriptHost &GetHost() const { return m_Host; }
    int32 GetCurrentFrame() const { return m_CurrentFrame; }

    bool CompileAndEvaluate();

private:
    void PopulateReflectedCompletions();
    void RefreshTemplates();
    void LoadTemplateByIndex(int32 idx);

    void DrawToolbar();
    void DrawDiagnosticsPane(float height);
    void DrawPreviewPane();
    void DrawTimelineStrip();
    void DrawVariablesPane();

    SpriteTScriptHost m_Host;
    UICodeEdit m_CodeEditor{"##SpriteTScriptEditor"};
    TEArray<SpriteTScriptTemplateEntry> m_Templates;
    int32 m_ActiveTemplateIdx = -1;

    bool m_Playing = true;
    bool m_Loop = true;
    bool m_ShowNineSlice = true;
    bool m_ShowFullSheet = false;
    bool m_ShowDiagnostics = true;
    bool m_Dirty = true;

    int32 m_CurrentFrame = 0;
    float m_AnimTime = 0.0f;

    TEString m_NewVarName = "CustomParam";
    int32 m_NewVarTypeIdx = 0;
    int32 m_NewVarContIdx = 0;
};

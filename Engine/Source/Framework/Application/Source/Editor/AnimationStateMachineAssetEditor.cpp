#include "PreRequisites.h"
#include "AnimationStateMachineAssetEditor.hpp"
#include "TScriptParser.hpp"
#include "Graph/GraphSerializer.hpp"
#include "AssetEditorRegistry.hpp"
#include "Project/Project.hpp"
#include "Sprite.hpp"
#include "SpriteSerializer.hpp"
#include "Texture.hpp"
#include "TextureSerializer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"
#include "Log.h"

static void PopulateDefaultExampleStates(TEArray<EditorAnimStateInfo> &outStates, TEArray<EditorAnimVariable> &outVars)
{
    outStates.Clear();
    outVars.Clear();

    EditorAnimStateInfo idleState;
    idleState.Name = "Idle";
    idleState.Shape = "box";
    idleState.Loop = true;
    idleState.Speed = 1.0f;
    outStates.Add(idleState);

    EditorAnimStateInfo runState;
    runState.Name = "Run";
    runState.Shape = "circle";
    runState.Loop = true;
    runState.Speed = 1.5f;
    outStates.Add(runState);

    EditorAnimStateInfo jumpState;
    jumpState.Name = "Jump";
    jumpState.Shape = "triangle";
    jumpState.Loop = false;
    jumpState.Speed = 1.2f;
    outStates.Add(jumpState);

    EditorAnimVariable speedVar;
    speedVar.Name = "speed";
    speedVar.Type = AnimParamType::Float;
    speedVar.FloatVal = 0.0f;
    speedVar.StringVal = "0.0";
    outVars.Add(speedVar);

    EditorAnimVariable groundedVar;
    groundedVar.Name = "isGrounded";
    groundedVar.Type = AnimParamType::Bool;
    groundedVar.BoolVal = true;
    outVars.Add(groundedVar);
}

AnimationStateMachineAssetEditor::AnimationStateMachineAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
    PopulateDefaultExampleStates(m_States, m_Variables);
}

int AnimationStateMachineAssetEditor::FindSelectedStateIndex() const
{
    if (m_States.IsEmpty())
        return -1;
    if (m_SelectedStateIndex < 0 || m_SelectedStateIndex >= static_cast<int>(m_States.Num()))
        return 0;
    return m_SelectedStateIndex;
}

void AnimationStateMachineAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/AnimationStateMachineIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    dl.AddRectFilled(min, max, TIMEGUI_COL32(230, 60, 95, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(38, 18, 24, 255), 2.0f);

    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;

    dl.AddCircleFilled(TEVector2(cx + 2.0f, cy - 6.0f), 3.5f, TIMEGUI_COL32(255, 120, 150, 255));
    dl.AddLine(TEVector2(cx + 2.0f, cy - 3.0f), TEVector2(cx - 2.0f, cy + 3.0f), TIMEGUI_COL32(255, 100, 130, 255), 2.0f);
    dl.AddLine(TEVector2(cx - 2.0f, cy + 3.0f), TEVector2(cx + 4.0f, cy + 8.0f), TIMEGUI_COL32(255, 100, 130, 255), 2.0f);
    */
}

bool AnimationStateMachineAssetEditor::OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph)
{
    m_States.Clear();
    m_Variables.Clear();
    m_SelectedStateIndex = 0;
    m_LastRenameSyncStateIndex = -1;
    m_RenameStateBuf = "";

    if (TEFileSystem::Exists(tab.AssetPath))
    {
        TEString raw = TEFileSystem::ReadAllText(tab.AssetPath);
        if (!raw.Contains("---BeginTScript---") && raw.Trim().StartsWith("{"))
        {
            TEString smName = tab.AssetPath.GetStem();
            TEString initialState = "Idle";

            auto extractJsonString = [&](const TEString &key, const TEString &fallback) -> TEString
            {
                int kIdx = raw.Find("\"" + key + "\"");
                if (kIdx >= 0)
                {
                    int colon = raw.Find(":", static_cast<size_t>(kIdx));
                    int q1 = (colon >= 0) ? raw.Find("\"", static_cast<size_t>(colon)) : -1;
                    int q2 = (q1 >= 0) ? raw.Find("\"", static_cast<size_t>(q1 + 1)) : -1;
                    if (q2 > q1)
                        return raw.Mid(static_cast<size_t>(q1 + 1), static_cast<size_t>(q2 - q1 - 1));
                }
                return fallback;
            };

            smName = extractJsonString("Name", smName);
            initialState = extractJsonString("EntryState", "Idle");

            PopulateDefaultExampleStates(m_States, m_Variables);
            for (size_t i = 0; i < m_States.Num(); ++i)
            {
                if (m_States[i].Name == initialState)
                {
                    m_SelectedStateIndex = static_cast<int>(i);
                    break;
                }
            }

            TEString tmpl = CreateDefaultTemplate(smName);
            int sStart = tmpl.Find("---BeginTScript---\n");
            int sEnd = tmpl.Find("---EndTScript---");
            if (sStart >= 0 && sEnd > sStart)
                outScript = tmpl.Mid(static_cast<size_t>(sStart + 19), static_cast<size_t>(sEnd - sStart - 19));
            return true;
        }

        // Parse custom AnimState / AnimVar metadata lines if present
        auto lines = raw.Split("\n");
        for (size_t i = 0; i < lines.Num(); ++i)
        {
            TEString ln = lines[i].Trim();
            if (ln.StartsWith("AnimState: "))
            {
                auto parts = ln.Mid(11).Split("|");
                if (parts.Num() >= 1 && !parts[0].Trim().IsEmpty())
                {
                    EditorAnimStateInfo st;
                    st.Name = parts[0].Trim();
                    if (parts.Num() >= 2)
                        st.Loop = parts[1].Trim().Equals("true", ESearchCase::IgnoreCase);
                    if (parts.Num() >= 3)
                        st.Speed = parts[2].ToFloat();
                    if (parts.Num() >= 4 && !parts[3].Trim().IsEmpty())
                        st.Shape = parts[3].Trim();
                    if (parts.Num() >= 5)
                        st.ClipPath = parts[4].Trim();
                    m_States.Add(st);
                }
            }
            else if (ln.StartsWith("AnimVar: "))
            {
                auto parts = ln.Mid(9).Split("|");
                if (parts.Num() >= 3)
                {
                    size_t offset = (parts.Num() >= 4) ? 1 : 0;
                    TEString typeStr = parts[offset].Trim();
                    TEString varName = parts[offset + 1].Trim();
                    TEString valStr = parts[offset + 2].Trim();

                    EditorAnimVariable v;
                    v.Name = varName;
                    if (typeStr == "int")
                    {
                        v.Type = AnimParamType::Int;
                        v.IntVal = valStr.ToInt();
                    }
                    else if (typeStr == "float")
                    {
                        v.Type = AnimParamType::Float;
                        v.FloatVal = valStr.ToFloat();
                        v.StringVal = valStr;
                    }
                    else if (typeStr == "bool")
                    {
                        v.Type = AnimParamType::Bool;
                        v.BoolVal = valStr.Equals("true", ESearchCase::IgnoreCase);
                    }
                    else
                    {
                        v.Type = AnimParamType::String;
                        v.StringVal = valStr;
                    }
                    m_Variables.Add(v);
                }
            }
        }
    }

    bool ok = LoadTwoSectionAsset(tab.AssetPath, outScript, outGraph);
    if (m_States.IsEmpty())
    {
        PopulateDefaultExampleStates(m_States, m_Variables);
    }
    return ok;
}

bool AnimationStateMachineAssetEditor::OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph)
{
    TEString content = "---BeginTScript---\n";
    content += inScript;
    if (!inScript.EndsWith("\n"))
        content += "\n";
    content += "---EndTScript---\n\n";

    content += "---BeginMetadata---\n";
    content += "AssetType: AnimationStateMachine\n";
    for (size_t i = 0; i < m_States.Num(); ++i)
    {
        const auto &st = m_States[i];
        content += "AnimState: " + st.Name + "|" + (st.Loop ? "true" : "false") + "|" +
                   TEString::FromFloat(st.Speed) + "|" + st.Shape + "|" + st.ClipPath + "\n";
    }
    for (size_t v = 0; v < m_Variables.Num(); ++v)
    {
        const auto &var = m_Variables[v];
        TEString tStr = "float";
        TEString valStr = TEString::FromFloat(var.FloatVal);
        if (var.Type == AnimParamType::Int)
        {
            tStr = "int";
            valStr = TEString::FromInt(var.IntVal);
        }
        else if (var.Type == AnimParamType::Bool)
        {
            tStr = "bool";
            valStr = var.BoolVal ? "true" : "false";
        }
        else if (var.Type == AnimParamType::String)
        {
            tStr = "string";
            valStr = var.StringVal;
        }
        content += "AnimVar: " + tStr + "|" + var.Name + "|" + valStr + "\n";
    }

    Graph &mutGraph = const_cast<Graph &>(inGraph);
    GraphSerializer serializer(mutGraph);
    TEString metaStr;
    if (serializer.SerializeToString(metaStr))
    {
        content += metaStr;
    }
    content += "---EndMetadata---\n";

    return TEFileSystem::WriteAllText(tab.AssetPath, content);
}

static bool EvalSimpleCondition(const TEString &cond, const TEArray<EditorAnimVariable> &vars,
                                const TEArray<TEPair<TEString, TEString>> &localBindings)
{
    TEString c = cond.Trim();
    if (c.IsEmpty())
        return false;

    auto resolveVar = [&](const TEString &ident, EditorAnimVariable &outVar) -> bool
    {
        TEString name = ident.Trim();
        for (size_t i = 0; i < localBindings.Num(); ++i)
        {
            if (localBindings[i].Key == name)
            {
                name = localBindings[i].Value;
                break;
            }
        }
        for (size_t i = 0; i < vars.Num(); ++i)
        {
            if (vars[i].Name == name)
            {
                outVar = vars[i];
                return true;
            }
        }
        return false;
    };

    if (c.Contains("&&"))
    {
        auto parts = c.Split("&&");
        for (size_t i = 0; i < parts.Num(); ++i)
        {
            if (!EvalSimpleCondition(parts[i], vars, localBindings))
                return false;
        }
        return true;
    }
    if (c.Contains("||"))
    {
        auto parts = c.Split("||");
        for (size_t i = 0; i < parts.Num(); ++i)
        {
            if (EvalSimpleCondition(parts[i], vars, localBindings))
                return true;
        }
        return false;
    }

    const char *ops[] = {">=", "<=", "==", "!=", ">", "<"};
    for (int opIdx = 0; opIdx < 6; ++opIdx)
    {
        int pos = c.Find(ops[opIdx]);
        if (pos > 0)
        {
            TEString lhs = c.Mid(0, static_cast<size_t>(pos)).Trim();
            TEString rhs = c.Mid(static_cast<size_t>(pos + (opIdx < 4 ? 2 : 1))).Trim();
            EditorAnimVariable v;
            if (!resolveVar(lhs, v))
                return false;

            if (v.Type == AnimParamType::Float || v.Type == AnimParamType::Int)
            {
                float lVal = (v.Type == AnimParamType::Float) ? v.FloatVal : static_cast<float>(v.IntVal);
                float rVal = rhs.ToFloat();
                if (opIdx == 0) return lVal >= rVal;
                if (opIdx == 1) return lVal <= rVal;
                if (opIdx == 2) return lVal == rVal;
                if (opIdx == 3) return lVal != rVal;
                if (opIdx == 4) return lVal > rVal;
                if (opIdx == 5) return lVal < rVal;
            }
            else if (v.Type == AnimParamType::Bool)
            {
                bool rBool = rhs.Equals("true", ESearchCase::IgnoreCase);
                if (opIdx == 2) return v.BoolVal == rBool;
                if (opIdx == 3) return v.BoolVal != rBool;
            }
            else
            {
                TEString cleanRhs = rhs.Replace("\"", "");
                if (opIdx == 2) return v.StringVal == cleanRhs;
                if (opIdx == 3) return v.StringVal != cleanRhs;
            }
            return false;
        }
    }

    bool negate = false;
    if (c.StartsWith("!"))
    {
        negate = true;
        c = c.Mid(1).Trim();
    }
    EditorAnimVariable v;
    if (resolveVar(c, v) && v.Type == AnimParamType::Bool)
        return negate ? !v.BoolVal : v.BoolVal;
    return false;
}

static void EvaluateScriptPreview(const TEString &script, const TEArray<EditorAnimVariable> &vars,
                                  TEString &outState, TEString &outProcMode, float &outProcAmp, float &outProcSpeed)
{
    int updPos = script.Find("on_update");
    if (updPos < 0)
        return;

    TEString body = script.Mid(static_cast<size_t>(updPos));
    TEArray<TEPair<TEString, TEString>> localBindings;

    auto lines = body.Split("\n");
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString ln = lines[i].Trim();
        int eqPos = ln.Find("=");
        int animGetPos = ln.Find("Anim.Get");
        if (eqPos > 0 && animGetPos > eqPos)
        {
            TEString lhs = ln.Mid(0, static_cast<size_t>(eqPos)).Trim();
            auto tokens = lhs.Split(" ");
            TEString localName = tokens.IsEmpty() ? "" : tokens[tokens.Num() - 1].Trim();
            int q1 = ln.Find("\"", static_cast<size_t>(animGetPos));
            int q2 = (q1 >= 0) ? ln.Find("\"", static_cast<size_t>(q1 + 1)) : -1;
            if (!localName.IsEmpty() && q2 > q1)
            {
                TEString varName = ln.Mid(static_cast<size_t>(q1 + 1), static_cast<size_t>(q2 - q1 - 1));
                localBindings.Add(TEPair<TEString, TEString>(localName, varName));
            }
        }
    }

    bool branchActive = false;
    bool anyBranchMatched = false;
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString ln = lines[i].Trim();
        if (ln.StartsWith("if ") || ln.StartsWith("if("))
        {
            anyBranchMatched = false;
            int p1 = ln.Find("(");
            int p2 = ln.Find(")");
            TEString cond = (p1 >= 0 && p2 > p1) ? ln.Mid(static_cast<size_t>(p1 + 1), static_cast<size_t>(p2 - p1 - 1)) : "";
            branchActive = EvalSimpleCondition(cond, vars, localBindings);
            if (branchActive)
                anyBranchMatched = true;
        }
        else if (ln.Contains("else if"))
        {
            if (anyBranchMatched)
            {
                branchActive = false;
            }
            else
            {
                int p1 = ln.Find("(");
                int p2 = ln.Find(")");
                TEString cond = (p1 >= 0 && p2 > p1) ? ln.Mid(static_cast<size_t>(p1 + 1), static_cast<size_t>(p2 - p1 - 1)) : "";
                branchActive = EvalSimpleCondition(cond, vars, localBindings);
                if (branchActive)
                    anyBranchMatched = true;
            }
        }
        else if (ln.StartsWith("} else {") || ln.StartsWith("else {") || ln == "else")
        {
            branchActive = !anyBranchMatched;
            if (branchActive)
                anyBranchMatched = true;
        }
        else if (ln == "}")
        {
            branchActive = false;
        }
        else if (branchActive)
        {
            int stPos = ln.Find("Anim.SetState");
            if (stPos >= 0)
            {
                int q1 = ln.Find("\"", static_cast<size_t>(stPos));
                int q2 = (q1 >= 0) ? ln.Find("\"", static_cast<size_t>(q1 + 1)) : -1;
                if (q2 > q1)
                    outState = ln.Mid(static_cast<size_t>(q1 + 1), static_cast<size_t>(q2 - q1 - 1));
            }
            int procPos = ln.Find("Anim.SetProcedural");
            if (procPos >= 0)
            {
                int p1 = ln.Find("(", static_cast<size_t>(procPos));
                int p2 = (p1 >= 0) ? ln.Find(")", static_cast<size_t>(p1)) : -1;
                if (p2 > p1)
                {
                    auto args = ln.Mid(static_cast<size_t>(p1 + 1), static_cast<size_t>(p2 - p1 - 1)).Split(",");
                    if (args.Num() >= 1)
                    {
                        if (args[0].Contains("bob")) outProcMode = "bob";
                        else if (args[0].Contains("pulse")) outProcMode = "pulse";
                    }
                    if (args.Num() >= 2 && args[1].Trim().ToFloat() > 0.0f)
                        outProcAmp = args[1].Trim().ToFloat();
                    if (args.Num() >= 3 && args[2].Trim().ToFloat() > 0.0f)
                        outProcSpeed = args[2].Trim().ToFloat();
                }
            }
        }
    }
}

void AnimationStateMachineAssetEditor::OnDrawViewport(EditorTab &tab, const TEVector2 &size)
{
    // Evaluate live Vars generically against on_update() conditions in TScript
    if (m_ScriptHasAnimLogic && !m_LastScript.IsEmpty())
    {
        TEString targetState;
        EvaluateScriptPreview(m_LastScript, m_Variables, targetState,
                              m_ScriptProceduralMode, m_ScriptProceduralAmplitude, m_ScriptProceduralSpeed);
        if (!targetState.IsEmpty())
        {
            for (size_t i = 0; i < m_States.Num(); ++i)
            {
                if (m_States[i].Name == targetState)
                {
                    m_SelectedStateIndex = static_cast<int>(i);
                    break;
                }
            }
        }
    }

    int idx = FindSelectedStateIndex();
    EditorAnimStateInfo activeInfo;
    if (idx >= 0)
        activeInfo = m_States[static_cast<size_t>(idx)];

    bool hasClip = !activeInfo.ClipPath.IsEmpty();
    bool hasAnimation = hasClip || m_ScriptHasAnimLogic;

    if (m_IsPlaying && hasAnimation)
    {
        float dt = TimeGUI::GetIO().DeltaTime;
        if (dt <= 0.0f || dt > 0.25f)
            dt = 0.016f;
        m_AnimPhase += dt * Max(0.1f, m_PreviewTime * activeInfo.Speed * m_ScriptProceduralSpeed);
        if (m_AnimPhase > 1.0f)
            m_AnimPhase -= 1.0f;
    }
    else if (!hasAnimation)
    {
        m_AnimPhase = 0.0f;
    }

    TimeGUI::BeginChild("AnimViewportBox", size, true);
    TimeGUI::TextColored(TEColor(1.0f, 0.4f, 0.6f, 1.0f), "[ 2D Animation Live Viewport ]");

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    TEVector2 cpMin = TimeGUI::GetCursorScreenPos();
    TEVector2 center(cpMin.x + avail.x * 0.5f, cpMin.y + avail.y * 0.5f);

    float t = m_AnimPhase * 6.28318f;
    TEVector2 animOffset(0.0f, 0.0f);
    float animScale = 1.0f;
    if (m_IsPlaying && m_ScriptHasAnimLogic)
    {
        if (m_ScriptProceduralMode.Equals("bob", ESearchCase::IgnoreCase))
            animOffset.y = sinf(t) * m_ScriptProceduralAmplitude;
        else if (m_ScriptProceduralMode.Equals("pulse", ESearchCase::IgnoreCase))
            animScale = 1.0f + 0.35f * sinf(t);
    }

    TEVector2 drawCenter = center + animOffset;
    TEVector2 halfBox(38.0f * animScale, 26.0f * animScale);
    uint32_t fillCol = TIMEGUI_COL32(55, 115, 195, 190);
    uint32_t borderCol = TIMEGUI_COL32(110, 180, 255, 255);

    bool drewClip = false;
    if (hasClip)
    {
        TEString resolved = activeInfo.ClipPath;
        if (!TEFileSystem::Exists(resolved))
        {
            TEString assetDir = Project::GetAssetDirectory();
            if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir / resolved))
                resolved = assetDir / resolved;
            else if (TEFileSystem::Exists(tab.AssetPath.GetParentPath() / resolved))
                resolved = tab.AssetPath.GetParentPath() / resolved;
        }
        if (TEFileSystem::Exists(resolved) && resolved.EndsWith(".tesprite", ESearchCase::IgnoreCase))
        {
            auto spr = CreateRef<Sprite>();
            SpriteSerializer ser(spr);
            if (ser.Deserialize(resolved) && spr->GetTexture() && spr->GetTexture()->GetRendererID() != 0)
            {
                float u0, v0, u1, v1;
                spr->GetUVs(u0, v0, u1, v1);
                TimeGUITextureID texId = (TimeGUITextureID)(intptr_t)spr->GetTexture()->GetRendererID();
                dl.AddImage(texId, drawCenter - halfBox, drawCenter + halfBox, TEVector2(u0, v0), TEVector2(u1, v1),
                            TIMEGUI_COL32(255, 255, 255, 255));
                drewClip = true;
            }
        }
        else if (TEFileSystem::Exists(resolved) && resolved.EndsWith(".teflipbook", ESearchCase::IgnoreCase))
        {
            if (m_CachedFlipBookPath != resolved || !m_CachedFlipBook)
            {
                m_CachedFlipBookPath = resolved;
                m_CachedFlipBook = CreateRef<FlipBookAnimation>();
                if (!m_CachedFlipBook->LoadFromFile(resolved))
                    m_CachedFlipBook = nullptr;
            }
            if (m_CachedFlipBook && m_CachedFlipBook->GetFrameCount() > 0)
            {
                float dur = m_CachedFlipBook->GetTotalDuration();
                const FlipBookFrame *fr = m_CachedFlipBook->GetFrameAtTime(m_AnimPhase * (dur > 0.0f ? dur : 1.0f));
                if (fr && !fr->TexturePath.IsEmpty() && TEFileSystem::Exists(fr->TexturePath))
                {
                    if (m_CachedClipTexPath != fr->TexturePath || !m_CachedClipTex)
                    {
                        m_CachedClipTexPath = fr->TexturePath;
                        m_CachedClipTex = CreateRef<Texture>();
                        TextureSerializer tSer(m_CachedClipTex);
                        if (!tSer.Deserialize(fr->TexturePath))
                            m_CachedClipTex = nullptr;
                    }
                    if (m_CachedClipTex && m_CachedClipTex->GetRendererID() != 0)
                    {
                        TimeGUITextureID texId = (TimeGUITextureID)(intptr_t)m_CachedClipTex->GetRendererID();
                        dl.AddImage(texId, drawCenter - halfBox, drawCenter + halfBox,
                                    TEVector2(fr->UVRect.x, fr->UVRect.y), TEVector2(fr->UVRect.z, fr->UVRect.w),
                                    TIMEGUI_COL32(255, 255, 255, 255));
                        drewClip = true;
                    }
                }
            }
        }
    }

    if (!drewClip)
    {
        if (activeInfo.Shape.Equals("circle", ESearchCase::IgnoreCase))
        {
            float rad = 28.0f * animScale;
            dl.AddCircleFilled(drawCenter, rad, fillCol, 24);
            dl.AddCircle(drawCenter, rad, borderCol, 24, 2.0f);
        }
        else if (activeInfo.Shape.Equals("triangle", ESearchCase::IgnoreCase))
        {
            TEVector2 p0(drawCenter.x, drawCenter.y - halfBox.y);
            TEVector2 p1(drawCenter.x - halfBox.x, drawCenter.y + halfBox.y);
            TEVector2 p2(drawCenter.x + halfBox.x, drawCenter.y + halfBox.y);
            dl.AddTriangleFilled(p0, p1, p2, fillCol);
            dl.AddLine(p0, p1, borderCol, 2.0f);
            dl.AddLine(p1, p2, borderCol, 2.0f);
            dl.AddLine(p2, p0, borderCol, 2.0f);
        }
        else
        {
            dl.AddRectFilled(drawCenter - halfBox, drawCenter + halfBox, fillCol, 6.0f);
            dl.AddRect(drawCenter - halfBox, drawCenter + halfBox, borderCol, 6.0f, 0, 2.0f);
        }
    }

    // Progress bar (only moves when animation logic or clip exists)
    float barW = Max(40.0f, avail.x - 24.0f);
    TEVector2 barMin(cpMin.x + 12.0f, cpMin.y + avail.y - 14.0f);
    TEVector2 barSize(barW, 6.0f);
    if (TimeGUI::HasNineSliceSkin("SliderTrack"))
    {
        TimeGUI::DrawNineSliceSkin("SliderTrack", barMin, barSize);
        if (hasAnimation && m_AnimPhase > 0.01f && TimeGUI::HasNineSliceSkin("SliderFill"))
        {
            float fillW = barW * Clamp(m_AnimPhase, 0.0f, 1.0f);
            dl.PushClipRect(barMin, TEVector2(barMin.x + fillW, barMin.y + barSize.y), true);
            TimeGUI::DrawNineSliceSkin("SliderFill", barMin, barSize);
            dl.PopClipRect();
        }
    }
    else
    {
        TEVector2 barMax(barMin.x + barW, barMin.y + 6.0f);
        dl.AddRectFilled(barMin, barMax, TIMEGUI_COL32(35, 38, 48, 255), 2.0f);
        if (hasAnimation)
            dl.AddRectFilled(barMin, TEVector2(barMin.x + barW * m_AnimPhase, barMax.y), borderCol, 2.0f);
    }
    if (hasAnimation)
    {
        TimeGUI::TextWrapped("State: %s | Loop: %s | Speed: %.2fx", activeInfo.Name.c_str(),
                               activeInfo.Loop ? "true" : "false", activeInfo.Speed);
    }
    else
    {
        TimeGUI::TextWrapped("State: %s | Static (no clip or Anim code)", activeInfo.Name.c_str());
    }

    TimeGUI::EndChild();
}

void AnimationStateMachineAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    // Evaluate live Vars for preview state & procedural motion
    if (m_ScriptHasAnimLogic && !m_Variables.IsEmpty())
    {
        bool grounded = true;
        float speedVal = 0.0f;
        bool hasGrounded = false;
        bool hasSpeed = false;
        for (size_t i = 0; i < m_Variables.Num(); ++i)
        {
            if (m_Variables[i].Name == "isGrounded" && m_Variables[i].Type == AnimParamType::Bool)
            {
                grounded = m_Variables[i].BoolVal;
                hasGrounded = true;
            }
            else if (m_Variables[i].Name == "speed" && m_Variables[i].Type == AnimParamType::Float)
            {
                speedVal = m_Variables[i].FloatVal;
                hasSpeed = true;
            }
        }
        if (hasGrounded || hasSpeed)
        {
            TEString targetState = "Idle";
            if (hasGrounded && !grounded)
            {
                targetState = "Jump";
                m_ScriptProceduralMode = "pulse";
                m_ScriptProceduralAmplitude = 14.0f;
                m_ScriptProceduralSpeed = 3.0f;
            }
            else if (hasSpeed && speedVal > 1.0f)
            {
                targetState = "Run";
                m_ScriptProceduralMode = "bob";
                m_ScriptProceduralAmplitude = 12.0f;
                m_ScriptProceduralSpeed = 4.0f;
            }
            else
            {
                targetState = "Idle";
                m_ScriptProceduralMode = "bob";
                m_ScriptProceduralAmplitude = 6.0f;
                m_ScriptProceduralSpeed = 1.5f;
            }
            for (size_t i = 0; i < m_States.Num(); ++i)
            {
                if (m_States[i].Name == targetState)
                {
                    m_SelectedStateIndex = static_cast<int>(i);
                    break;
                }
            }
        }
    }

    int idx = FindSelectedStateIndex();
    if (idx < 0)
        return;

    auto &activeState = m_States[static_cast<size_t>(idx)];
    if (m_LastRenameSyncStateIndex != idx)
    {
        m_RenameStateBuf = activeState.Name;
        m_LastRenameSyncStateIndex = idx;
    }

    // 1. State Dropdown + Play/Pause
    TimeGUI::SetNextItemWidth(150.0f);
    if (TimeGUI::BeginCombo("##ActiveAnimState", activeState.Name.c_str()))
    {
        for (size_t i = 0; i < m_States.Num(); ++i)
        {
            bool isSel = (idx == static_cast<int>(i));
            if (TimeGUI::Selectable(m_States[i].Name.c_str(), isSel))
            {
                m_SelectedStateIndex = static_cast<int>(i);
                m_RenameStateBuf = m_States[i].Name;
                m_LastRenameSyncStateIndex = static_cast<int>(i);
            }
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (m_IsPlaying ? EditorUtils::WarningButton("Pause") : EditorUtils::SuccessButton("Play"))
    {
        m_IsPlaying = !m_IsPlaying;
    }

    // 2. Rename
    TimeGUI::SetNextItemWidth(150.0f);
    TimeGUI::InputTextWithHint("##RenameStateBuf", "Rename...", m_RenameStateBuf);
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryButton("Rename"))
    {
        TEString trimmed = m_RenameStateBuf.Trim();
        bool dup = trimmed.IsEmpty() || trimmed == activeState.Name;
        for (size_t i = 0; i < m_States.Num() && !dup; ++i)
        {
            if (m_States[i].Name == trimmed)
                dup = true;
        }
        if (!dup)
        {
            activeState.Name = trimmed;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    // 3. Visual (Shape OR FlipBook / Sprite via Asset Picker)
    const char *visualNames[] = {"box", "circle", "triangle", "FlipBook (.teflipbook)", "Sprite (.tesprite)"};
    int visIdx = 0;
    if (!activeState.ClipPath.IsEmpty())
        visIdx = activeState.ClipPath.EndsWith(".tesprite", ESearchCase::IgnoreCase) ? 4 : 3;
    else if (activeState.Shape == "circle")
        visIdx = 1;
    else if (activeState.Shape == "triangle")
        visIdx = 2;

    TimeGUI::SetNextItemWidth(175.0f);
    if (TimeGUI::Combo("Visual", &visIdx, visualNames, 5))
    {
        if (visIdx < 3)
        {
            activeState.Shape = visualNames[visIdx];
            activeState.ClipPath = "";
        }
        else
        {
            // Keep compatible clip path or clear so picker prompts user (no fake filename)
            TEString wantExt = (visIdx == 3) ? ".teflipbook" : ".tesprite";
            if (!activeState.ClipPath.EndsWith(wantExt, ESearchCase::IgnoreCase))
                activeState.ClipPath = "";
        }
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    if (visIdx == 3)
    {
        if (EditorUtils::DrawAssetPathPicker("FlipBook", activeState.ClipPath, "FlipBook"))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    else if (visIdx == 4)
    {
        if (EditorUtils::DrawAssetPathPicker("Sprite", activeState.ClipPath, "Sprite"))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    // 4. Vars (Global State Machine Variables — restricted to supported AnimParamType values)
    TimeGUI::Separator();
    TimeGUI::Text("Vars (%zu)", m_Variables.Num());

    static const char *s_AnimVarTypes[] = {"Float", "Int", "Bool", "String"};
    TimeGUI::SetNextItemWidth(95.0f);
    TimeGUI::InputTextWithHint("##NewVarName", "Var name...", m_NewVarName);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(90.0f);
    TimeGUI::Combo("##NewVarType", &m_NewVarTypeIdx, s_AnimVarTypes, 4);
    TimeGUI::SameLine();
    if (EditorUtils::SuccessButton("##AddVarBtn", TEVector2(24.0f, 20.0f)))
    {
        TEString vName = m_NewVarName.Trim();
        if (!vName.IsEmpty())
        {
            EditorAnimVariable v;
            v.Name = vName;
            if (m_NewVarTypeIdx == 1)
                v.Type = AnimParamType::Int;
            else if (m_NewVarTypeIdx == 0)
            {
                v.Type = AnimParamType::Float;
                v.StringVal = "0.0";
            }
            else if (m_NewVarTypeIdx == 2)
                v.Type = AnimParamType::Bool;
            else
                v.Type = AnimParamType::String;
            m_Variables.Add(v);
            m_NewVarName = "";
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    {
        TEVector2 bMin = TimeGUI::GetItemRectMin();
        TEVector2 bMax = TimeGUI::GetItemRectMax();
        TEVector2 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
        TimeGUI::TimeGUIDrawList btnDl = TimeGUI::GetWindowDrawList();
        UIIconAtlas::Get().DrawIcon(btnDl, "UI/AddIcon", TEVector2(center.x - 7.0f, center.y - 7.0f),
                                    TEVector2(center.x + 7.0f, center.y + 7.0f));
    }

    int removeVarIdx = -1;
    for (size_t i = 0; i < m_Variables.Num(); ++i)
    {
        auto &v = m_Variables[i];
        TimeGUI::PushID(static_cast<int>(i));
        if (v.Type == AnimParamType::Int)
        {
            TimeGUI::SetNextItemWidth(105.0f);
            if (TimeGUI::InputInt(v.Name.c_str(), &v.IntVal))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        else if (v.Type == AnimParamType::Float)
        {
            TimeGUI::SetNextItemWidth(105.0f);
            if (TimeGUI::DragFloat(v.Name.c_str(), &v.FloatVal, 0.05f, 0.0f, 0.0f, "%.2f"))
            {
                v.StringVal = TEString::FromFloat(v.FloatVal);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        else if (v.Type == AnimParamType::Bool)
        {
            if (TimeGUI::Checkbox(v.Name.c_str(), &v.BoolVal))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        else
        {
            TimeGUI::SetNextItemWidth(105.0f);
            if (TimeGUI::InputText(v.Name.c_str(), v.StringVal))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::SameLine();
        {
            TEVector2 delPos = TimeGUI::GetCursorScreenPos();
            if (EditorUtils::DangerButton("##DelVar", TEVector2(24.0f, 24.0f)))
                removeVarIdx = static_cast<int>(i);
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            TEVector2 iMin(delPos.x + 4.0f, delPos.y + 4.0f);
            TEVector2 iMax(delPos.x + 20.0f, delPos.y + 20.0f);
            if (!UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", iMin, iMax))
                dl.AddText(TEVector2(delPos.x + 8.0f, delPos.y + 4.0f), TIMEGUI_COL32(240, 100, 100, 255), "X");
        }
        TimeGUI::PopID();
    }
    if (removeVarIdx >= 0)
    {
        m_Variables.RemoveAt(static_cast<size_t>(removeVarIdx));
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void AnimationStateMachineAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    TEString tmpl = CreateDefaultTemplate(graph.GetName().IsEmpty() ? "StateMachine" : graph.GetName());
    int sStart = tmpl.Find("---BeginTScript---\n");
    int sEnd = tmpl.Find("---EndTScript---");
    if (sStart >= 0 && sEnd > sStart)
        outScript = tmpl.Mid(static_cast<size_t>(sStart + 19), static_cast<size_t>(sEnd - sStart - 19));
}

bool AnimationStateMachineAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    m_LastScript = inScript;
    m_ScriptHasAnimLogic = false;
    m_ScriptProceduralMode = "none";
    m_ScriptProceduralAmplitude = 10.0f;
    m_ScriptProceduralSpeed = 1.0f;

    TScriptDiagnostic diag;
    if (!TScriptParser::ValidateSource(inScript, &diag))
    {
        outError = "Line " + TEString::FromInt(diag.line) + ": " + diag.message;
        return false;
    }

    // Detect procedural animation calls in TScript (only animate if explicitly written in code)
    int procIdx = inScript.Find("Anim.SetProcedural");
    if (procIdx >= 0)
    {
        m_ScriptHasAnimLogic = true;
        int openP = inScript.Find("(", static_cast<size_t>(procIdx));
        int closeP = (openP >= 0) ? inScript.Find(")", static_cast<size_t>(openP)) : -1;
        if (closeP > openP)
        {
            TEString argsStr = inScript.Mid(static_cast<size_t>(openP + 1), static_cast<size_t>(closeP - openP - 1));
            auto args = argsStr.Split(",");
            if (args.Num() >= 1)
            {
                TEString modeArg = args[0].Trim();
                if (modeArg.Contains("bob"))
                    m_ScriptProceduralMode = "bob";
                else if (modeArg.Contains("pulse"))
                    m_ScriptProceduralMode = "pulse";
            }
            if (args.Num() >= 2)
            {
                float amp = args[1].Trim().ToFloat();
                if (amp > 0.0f)
                    m_ScriptProceduralAmplitude = amp;
            }
            if (args.Num() >= 3)
            {
                float spd = args[2].Trim().ToFloat();
                if (spd > 0.0f)
                    m_ScriptProceduralSpeed = spd;
            }
        }
    }

    outGraph.Clear();
    for (size_t i = 0; i < m_States.Num(); ++i)
    {
        auto stateNode = CreateRef<GraphNode>();
        stateNode->ID = static_cast<uint64_t>(i + 1);
        stateNode->Title = m_States[i].Name;
        stateNode->NodeType = "AnimStateNode";
        stateNode->Position = TEVector2(80.0f + static_cast<float>(i) * 260.0f, 120.0f);
        outGraph.GetNodes().Add(stateNode);
    }
    return true;
}

TE_REGISTER_ASSET_EDITOR(AnimationStateMachineAssetEditor);

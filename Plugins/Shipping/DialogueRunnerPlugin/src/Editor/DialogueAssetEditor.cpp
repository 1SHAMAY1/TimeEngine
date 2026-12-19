#include "Editor/DialogueAssetEditor.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Log.h"
#include "Reflection/TEReflection.hpp"
#include "TScriptMacros.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
    TEString ExtractQuoted(const TEString &s, size_t startPos, size_t &outEndPos)
    {
        size_t q1 = s.find('"', startPos);
        if (q1 == TEString::npos)
        {
            outEndPos = TEString::npos;
            return "";
        }
        size_t q2 = s.find('"', q1 + 1);
        if (q2 == TEString::npos)
        {
            outEndPos = TEString::npos;
            return "";
        }
        outEndPos = q2 + 1;
        return s.Mid(q1 + 1, q2 - q1 - 1);
    }

    struct RuntimeChoice
    {
        TEString Text;
        TEString TargetNode;
    };

    struct RuntimeDialogueNode
    {
        TEString ID;
        TEString Speaker;
        TEString Text;
        TEArray<RuntimeChoice> Choices;
    };

    struct DialogueRuntimeState
    {
        bool Active = false;
        TEString CurrentNodeID;
        TEMap<TEString, RuntimeDialogueNode> Nodes;
    };

    DialogueRuntimeState &GetDialogueRuntimeState()
    {
        static DialogueRuntimeState s_State;
        return s_State;
    }

    void ParseRuntimeDialogue(const TEString &script, TEMap<TEString, RuntimeDialogueNode> &outNodes,
                              TEString &outFirstNode)
    {
        outNodes.Clear();
        outFirstNode = "";
        TEArray<TEString> lines = script.Split('\n');
        RuntimeDialogueNode cur;
        bool inNode = false;
        for (const auto &raw : lines)
        {
            TEString t = raw.Trim();
            if (!inNode)
            {
                if (t.StartsWith("dialogue "))
                {
                    size_t endPos = 0;
                    TEString id = ExtractQuoted(t, 9, endPos);
                    if (!id.IsEmpty())
                    {
                        cur = RuntimeDialogueNode();
                        cur.ID = id;
                        inNode = true;
                        if (outFirstNode.IsEmpty())
                            outFirstNode = id;
                    }
                }
            }
            else
            {
                if (t == "}")
                {
                    outNodes[cur.ID] = cur;
                    inNode = false;
                }
                else if (t.StartsWith("speaker:"))
                {
                    size_t endPos = 0;
                    cur.Speaker = ExtractQuoted(t, 8, endPos);
                }
                else if (t.StartsWith("text:"))
                {
                    size_t endPos = 0;
                    cur.Text = ExtractQuoted(t, 5, endPos);
                }
                else if (t.StartsWith("choice "))
                {
                    size_t endPos = 0;
                    TEString cText = ExtractQuoted(t, 7, endPos);
                    TEString cTarget;
                    if (endPos != TEString::npos)
                    {
                        size_t arrow = t.find("->", endPos);
                        if (arrow != TEString::npos)
                            cTarget = ExtractQuoted(t, arrow + 2, endPos);
                    }
                    if (!cText.IsEmpty())
                        cur.Choices.Add({cText, cTarget});
                }
            }
        }
    }
} // namespace

TE_FUNCTION_LAMBDA("Dialogue.Start", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.empty())
        return TScriptValue::Bool(false);
    TEString path = args[0].AsString();
    if (!TEFileSystem::Exists(path))
        return TScriptValue::Bool(false);
    auto &st = GetDialogueRuntimeState();
    TEString firstNode;
    ParseRuntimeDialogue(TEFileSystem::ReadAllText(path), st.Nodes, firstNode);
    TEString startNode = (args.size() >= 2 && !args[1].AsString().IsEmpty()) ? args[1].AsString() : firstNode;
    if (!st.Nodes.Contains(startNode))
        return TScriptValue::Bool(false);
    st.CurrentNodeID = startNode;
    st.Active = true;
    return TScriptValue::Bool(true);
});

TE_FUNCTION_LAMBDA("Dialogue.SelectChoice", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    auto &st = GetDialogueRuntimeState();
    if (!st.Active)
        return TScriptValue::Bool(false);
    const auto *node = st.Nodes.Find(st.CurrentNodeID);
    int idx = args.empty() ? 0 : static_cast<int>(args[0].AsNumber());
    if (!node || idx < 0 || idx >= static_cast<int>(node->Choices.size()))
    {
        st.Active = false;
        return TScriptValue::Bool(false);
    }
    TEString target = node->Choices[static_cast<size_t>(idx)].TargetNode;
    if (target.IsEmpty() || !st.Nodes.Contains(target))
    {
        st.Active = false;
        return TScriptValue::Bool(false);
    }
    st.CurrentNodeID = target;
    return TScriptValue::Bool(true);
});

TE_FUNCTION_LAMBDA("Dialogue.GetCurrentSpeaker", [](const TEArray<TScriptValue> &) -> TScriptValue {
    auto &st = GetDialogueRuntimeState();
    const auto *node = st.Active ? st.Nodes.Find(st.CurrentNodeID) : nullptr;
    return TScriptValue::String(node ? node->Speaker : "");
});

TE_FUNCTION_LAMBDA("Dialogue.GetCurrentText", [](const TEArray<TScriptValue> &) -> TScriptValue {
    auto &st = GetDialogueRuntimeState();
    const auto *node = st.Active ? st.Nodes.Find(st.CurrentNodeID) : nullptr;
    return TScriptValue::String(node ? node->Text : "");
});

TE_FUNCTION_LAMBDA("Dialogue.GetChoiceCount", [](const TEArray<TScriptValue> &) -> TScriptValue {
    auto &st = GetDialogueRuntimeState();
    const auto *node = st.Active ? st.Nodes.Find(st.CurrentNodeID) : nullptr;
    return TScriptValue::Number(node ? static_cast<double>(node->Choices.size()) : 0.0);
});

TE_FUNCTION_LAMBDA("Dialogue.IsActive", [](const TEArray<TScriptValue> &) -> TScriptValue {
    return TScriptValue::Bool(GetDialogueRuntimeState().Active);
});

DialogueAssetEditor::DialogueAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
}

TEString DialogueAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    (void)name;
    return "---BeginTScript---\n"
           "// TimeEngine Narrative Dialogue Tree\n"
           "dialogue \"Start\" {\n"
           "    speaker: \"Narrator\";\n"
           "    text: \"Welcome to TimeEngine! Where would you like to go?\";\n\n"
           "    choice \"Visit the Town\" -> \"Town\";\n"
           "    choice \"Explore the Ruins\" -> \"Ruins\";\n"
           "}\n\n"
           "dialogue \"Town\" {\n"
           "    speaker: \"Merchant\";\n"
           "    text: \"Safe travels, adventurer!\";\n\n"
           "    choice \"Back to Crossroads\" -> \"Start\";\n"
           "}\n\n"
           "dialogue \"Ruins\" {\n"
           "    speaker: \"Narrator\";\n"
           "    text: \"An ancient clockwork mechanism hums softly.\";\n\n"
           "    choice \"Back to Crossroads\" -> \"Start\";\n"
           "}\n"
           "---EndTScript---\n";
}

void DialogueAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "DialogueRunnerPlugin/PluginIcon", min, max);
}

void DialogueAssetEditor::ParseDialogueFromScript(const TEString &script)
{
    m_LastParsedScript = script;
    m_Nodes.Clear();

    TEArray<TEString> lines = script.Split('\n');
    ParsedDialogueNode cur;
    bool inNode = false;

    for (const auto &raw : lines)
    {
        TEString t = raw.Trim();
        if (!inNode)
        {
            if (t.StartsWith("dialogue "))
            {
                size_t endPos = 0;
                TEString id = ExtractQuoted(t, 9, endPos);
                if (!id.IsEmpty())
                {
                    cur = ParsedDialogueNode();
                    cur.ID = id;
                    inNode = true;
                }
            }
        }
        else
        {
            if (t == "}")
            {
                m_Nodes.Add(cur);
                inNode = false;
            }
            else if (t.StartsWith("speaker:"))
            {
                size_t endPos = 0;
                cur.Speaker = ExtractQuoted(t, 8, endPos);
            }
            else if (t.StartsWith("text:"))
            {
                size_t endPos = 0;
                cur.Text = ExtractQuoted(t, 5, endPos);
            }
            else if (t.StartsWith("choice "))
            {
                size_t endPos = 0;
                TEString cText = ExtractQuoted(t, 7, endPos);
                TEString cTarget;
                if (endPos != TEString::npos)
                {
                    size_t arrow = t.find("->", endPos);
                    if (arrow != TEString::npos)
                        cTarget = ExtractQuoted(t, arrow + 2, endPos);
                }
                if (!cText.IsEmpty())
                    cur.Choices.Add({cText, cTarget});
            }
        }
    }

    if (!m_Nodes.IsEmpty() && !FindNode(m_ActiveNodeID))
        m_ActiveNodeID = m_Nodes[0].ID;
}

void DialogueAssetEditor::SyncNodesToScript(EditorTab &tab)
{
    TEString out = "// TimeEngine Narrative Dialogue Tree\n";
    for (size_t i = 0; i < m_Nodes.size(); ++i)
    {
        const auto &n = m_Nodes[i];
        out += "dialogue \"" + n.ID + "\" {\n";
        out += "    speaker: \"" + n.Speaker + "\";\n";
        out += "    text: \"" + n.Text + "\";\n";
        if (!n.Choices.IsEmpty())
            out += "\n";
        for (const auto &c : n.Choices)
            out += "    choice \"" + c.Text + "\" -> \"" + c.TargetNode + "\";\n";
        out += "}\n";
        if (i + 1 < m_Nodes.size())
            out += "\n";
    }
    m_LastParsedScript = out;
    m_CodeEditor.SetText(out);
    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

DialogueAssetEditor::ParsedDialogueNode *DialogueAssetEditor::FindNode(const TEString &id)
{
    for (auto &n : m_Nodes)
    {
        if (n.ID == id)
            return &n;
    }
    return nullptr;
}

void DialogueAssetEditor::OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript)
{
    (void)tab;
    if (inScript != m_LastParsedScript)
        ParseDialogueFromScript(inScript);
}

void DialogueAssetEditor::OnDrawViewport(const TEVector2 &size)
{
    TEString curText = m_CodeEditor.GetText();
    if (curText != m_LastParsedScript)
        ParseDialogueFromScript(curText);

    EditorUtils::DrawSectionHeader("Dialogue Live Playback Simulator");

    if (EditorUtils::WarningIconButton("Restart", "Playback/RestartIcon", TEVector2(88.0f, 24.0f)))
    {
        m_History.Clear();
        if (!m_Nodes.IsEmpty())
            m_ActiveNodeID = m_Nodes[0].ID;
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Back", "UI/LeftArrowIcon", TEVector2(74.0f, 24.0f)) && !m_History.IsEmpty())
    {
        m_ActiveNodeID = m_History[m_History.size() - 1];
        m_History.RemoveAt(m_History.size() - 1);
    }

    TimeGUI::Spacing();

    ParsedDialogueNode *active = FindNode(m_ActiveNodeID);
    if (!active)
    {
        TimeGUI::TextDisabled("No dialogue nodes parsed.");
        return;
    }

    TEVector2 cursor = TimeGUI::GetCursorScreenPos();
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float previewW = Max(120.0f, avail.x);
    float previewH = Max(90.0f, avail.y - 4.0f);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(cursor, TEVector2(cursor.x + previewW, cursor.y + previewH), TIMEGUI_COL32(18, 15, 30, 255), 6.0f);
    dl.AddRect(cursor, TEVector2(cursor.x + previewW, cursor.y + previewH), TIMEGUI_COL32(95, 70, 175, 255), 6.0f, 0, 1.5f);

    TimeGUI::SetCursorScreenPos(TEVector2(cursor.x + 12.0f, cursor.y + 8.0f));
    TimeGUI::BeginChild("##DialogueSimBox", TEVector2(previewW - 24.0f, previewH - 16.0f), false);

    TimeGUI::TextColored(TEColor(0.95f, 0.78f, 0.30f, 1.0f), "%s", active->Speaker.c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("[%s]", m_ActiveNodeID.c_str());
    TimeGUI::Separator();
    TimeGUI::TextWrapped("%s", active->Text.c_str());
    TimeGUI::Spacing();

    for (size_t i = 0; i < active->Choices.size(); ++i)
    {
        const auto &c = active->Choices[i];
        TEString btnLabel = c.Text + "##SimChoice" + TEString::FromInt(static_cast<int>(i));
        if (EditorUtils::PrimaryButton(btnLabel.c_str(), TEVector2(-1.0f, 24.0f)))
        {
            if (!c.TargetNode.IsEmpty() && FindNode(c.TargetNode))
            {
                m_History.Add(m_ActiveNodeID);
                m_ActiveNodeID = c.TargetNode;
            }
        }
    }

    TimeGUI::EndChild();
}

void DialogueAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    TEString curText = m_CodeEditor.GetText();
    if (curText != m_LastParsedScript)
        ParseDialogueFromScript(curText);

    const float fieldStartX = 96.0f;
    const float fieldW = Max(80.0f, TimeGUI::GetContentRegionAvail().x - fieldStartX - 10.0f);

    EditorUtils::DrawSectionHeader("Dialogue Node Properties");

    if (m_Nodes.IsEmpty())
    {
        TimeGUI::TextWrapped("Add a dialogue \"Start\" { ... } block in the script.");
        return;
    }

    TimeGUI::Text("Active Node");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::BeginCombo("##ActiveDialogueNode", m_ActiveNodeID.c_str()))
    {
        for (const auto &n : m_Nodes)
        {
            if (TimeGUI::Selectable(n.ID.c_str(), n.ID == m_ActiveNodeID))
                m_ActiveNodeID = n.ID;
        }
        TimeGUI::EndCombo();
    }

    ParsedDialogueNode *active = FindNode(m_ActiveNodeID);
    if (!active)
        return;

    bool changed = false;

    TimeGUI::Text("Speaker");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::InputText("##DialogueSpeaker", active->Speaker))
        changed = true;

    TimeGUI::Text("Line");
    if (TimeGUI::InputTextMultiline("##DialogueLine", active->Text, TEVector2(-1.0f, 76.0f)))
        changed = true;

    EditorUtils::DrawSectionHeader("Choices & Branching");

    if (EditorUtils::SuccessButton("+ Add Choice", TEVector2(-1.0f, 22.0f)))
    {
        active->Choices.Add({"Continue", m_Nodes[0].ID});
        changed = true;
    }

    int removeChoiceIdx = -1;
    const float iconColX = TimeGUI::GetWindowWidth() - 30.0f;
    const float choiceAvail = Max(80.0f, iconColX - 12.0f);

    for (size_t i = 0; i < active->Choices.size(); ++i)
    {
        TimeGUI::PushID(static_cast<int>(i));
        auto &c = active->Choices[i];

        TimeGUI::SetNextItemWidth(choiceAvail * 0.52f);
        if (TimeGUI::InputText("##CText", c.Text))
            changed = true;

        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(choiceAvail * 0.44f);
        if (TimeGUI::InputText("##CTarget", c.TargetNode))
            changed = true;

        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(iconColX);
        if (TimeGUI::InvisibleButton("##DelChoice", TEVector2(20.0f, 20.0f)))
            removeChoiceIdx = static_cast<int>(i);
        {
            TEVector2 bMin = TimeGUI::GetItemRectMin();
            TEVector2 bMax = TimeGUI::GetItemRectMax();
            TEVector2 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            unsigned int col = TimeGUI::IsItemHovered() ? 0xFF8888FF : TIMEGUI_COL32(235, 95, 95, 255);
            UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                        TEVector2(center.x + 6.0f, center.y + 6.0f), col);
        }

        TimeGUI::PopID();
    }

    if (removeChoiceIdx >= 0)
    {
        active->Choices.RemoveAt(static_cast<size_t>(removeChoiceIdx));
        changed = true;
    }

    if (changed)
        SyncNodesToScript(tab);
}

void DialogueAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    (void)graph;
    if (outScript.IsEmpty())
        outScript = CreateDefaultTemplate("DialogueTree");
}

void DialogueAssetEditor::OnValidateScript(const TEString &inScript, TEArray<CodeDiagnostic> &outDiagnostics)
{
    outDiagnostics.Clear();
    ParseDialogueFromScript(inScript);
    if (m_Nodes.IsEmpty())
    {
        CodeDiagnostic diag;
        diag.Line = 1;
        diag.Column = 1;
        diag.Message = "No dialogue \"NodeID\" { ... } blocks found.";
        outDiagnostics.Add(diag);
        return;
    }

    for (const auto &n : m_Nodes)
    {
        for (const auto &c : n.Choices)
        {
            if (!c.TargetNode.IsEmpty() && !FindNode(c.TargetNode))
            {
                CodeDiagnostic diag;
                diag.Line = 1;
                diag.Column = 1;
                diag.Message = "Dialogue node '" + n.ID + "' references unknown target '" + c.TargetNode + "'.";
                outDiagnostics.Add(diag);
            }
        }
    }
}

bool DialogueAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    (void)outGraph;
    ParseDialogueFromScript(inScript);
    if (m_Nodes.IsEmpty())
    {
        outError = "No dialogue \"NodeID\" { ... } blocks found.";
        return false;
    }
    return true;
}

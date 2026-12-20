#include "PreRequisites.h"
#include "DualViewAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "EditorUtils.hpp"
#include "TScriptAutoComplete.hpp"
#include "Graph/GraphSerializer.hpp"
#include "Log.h"

DualViewAssetEditor::DualViewAssetEditor(bool hasViewport)
    : m_CodeEditor("##DualViewCodeEdit"), m_HasViewport(hasViewport)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::DSL);
    m_Canvas.SetCustomNodeBodyDrawer([this](const TERef<GraphNode> &node)
    {
        OnDrawCustomNodeBody(node);
    });

    m_Canvas.OnGraphChanged = [this]()
    {
        if (!m_IsSyncing)
        {
            m_IsSyncing = true;
            TEString newCode;
            OnGraphToScript(m_WorkingGraph, newCode);
            m_CodeEditor.SetText(newCode);
            m_ScriptIsDirty = false;
            if (!m_LastLoadedPath.IsEmpty())
            {
                AssetEditorRegistry::MarkAssetDirty(m_LastLoadedPath, true);
            }
            m_IsSyncing = false;
        }
    };
}

bool DualViewAssetEditor::LoadTwoSectionAsset(const TEString &filepath, TEString &outScript, Graph &outGraph)
{
    if (!TEFileSystem::Exists(filepath))
    {
        TEString baseName = filepath;
        int slashIdx = baseName.FindLast("/");
        if (slashIdx == -1) slashIdx = baseName.FindLast("\\");
        if (slashIdx != -1) baseName = baseName.Substr(slashIdx + 1);
        int dotIdx = baseName.FindLast(".");
        if (dotIdx != -1) baseName = baseName.Substr(0, dotIdx);

        TEString defaultTemplate = CreateDefaultTemplate(baseName);
        if (!defaultTemplate.IsEmpty())
        {
            int scriptStart = defaultTemplate.Find("---BeginTScript---");
            int scriptEnd = defaultTemplate.Find("---EndTScript---");
            int metaStart = defaultTemplate.Find("---BeginMetadata---");
            int metaEnd = defaultTemplate.Find("---EndMetadata---");

            if (scriptStart >= 0 && scriptEnd > scriptStart)
            {
                int startPos = scriptStart + 18;
                outScript = defaultTemplate.Mid(startPos, scriptEnd - startPos).Trim();
                if (metaStart >= 0 && metaEnd > metaStart)
                {
                    int mStartPos = metaStart + 19;
                    TEString metaContent = defaultTemplate.Mid(mStartPos, metaEnd - mStartPos).Trim();
                    GraphSerializer serializer(outGraph);
                    serializer.DeserializeFromString(metaContent);
                }
                else
                {
                    TEString parseErr;
                    OnScriptToGraph(outScript, outGraph, parseErr);
                }
                return true;
            }
            else
            {
                outScript = defaultTemplate.Trim();
                TEString parseErr;
                OnScriptToGraph(outScript, outGraph, parseErr);
                return true;
            }
        }
        return false;
    }

    TEString fullText = TEFileSystem::ReadAllText(filepath);
    
    // Parse two sections
    int scriptStart = fullText.Find("---BeginTScript---");
    int scriptEnd = fullText.Find("---EndTScript---");
    int metaStart = fullText.Find("---BeginMetadata---");
    int metaEnd = fullText.Find("---EndMetadata---");

    // Case 1: Standard Modern Two-Section Asset
    if (scriptStart >= 0 && scriptEnd > scriptStart)
    {
        int startPos = scriptStart + 18; // length of "---BeginTScript---"
        outScript = fullText.Mid(startPos, scriptEnd - startPos).Trim();

        if (metaStart >= 0 && metaEnd > metaStart)
        {
            int mStartPos = metaStart + 19;
            TEString metaContent = fullText.Mid(mStartPos, metaEnd - mStartPos).Trim();
            GraphSerializer serializer(outGraph);
            serializer.DeserializeFromString(metaContent);
        }
        else
        {
            TEString parseErr;
            OnScriptToGraph(outScript, outGraph, parseErr);
        }
        return true;
    }

    // Case 2: Engine-Native Single-Section / Legacy Metadata Asset
    TEString baseName = filepath;
    int slashIdx = baseName.FindLast("/");
    if (slashIdx == -1) slashIdx = baseName.FindLast("\\");
    if (slashIdx != -1) baseName = baseName.Substr(slashIdx + 1);
    int dotIdx = baseName.FindLast(".");
    if (dotIdx != -1) baseName = baseName.Substr(0, dotIdx);

    // Deserialize native graph layout into outGraph
    GraphSerializer serializer(outGraph);
    if (!serializer.DeserializeFromString(fullText))
    {
        TEString parseErr;
        OnScriptToGraph(fullText, outGraph, parseErr);
    }

    // Synthesize clean TScript DSL from graph
    outScript = "";
    OnGraphToScript(outGraph, outScript);
    if (outScript.IsEmpty())
    {
        outScript = CreateDefaultTemplate(baseName);
    }

    return true;
}

bool DualViewAssetEditor::SaveTwoSectionAsset(const TEString &filepath, const TEString &inScript, const Graph &inGraph)
{
    TEString content;
    
    // 1. Script Section
    content += "---BeginTScript---\n";
    content += inScript;
    if (!inScript.EndsWith("\n"))
        content += "\n";
    content += "---EndTScript---\n\n";

    // 2. Metadata & Node Layout Section
    content += "---BeginMetadata---\n";
    Graph &mutGraph = const_cast<Graph &>(inGraph);
    GraphSerializer serializer(mutGraph);
    TEString metaStr;
    if (serializer.SerializeToString(metaStr))
    {
        content += metaStr;
    }
    content += "---EndMetadata---\n";

    return TEFileSystem::WriteAllText(filepath, content);
}

void DualViewAssetEditor::OnDrawToolbar(EditorTab &tab)
{
    // Clean filename without any internal ImGui ID tag (###)
    TEString displayName = tab.AssetPath.GetFilename();
    if (displayName.empty())
    {
        displayName = tab.Title;
        size_t hashPos = displayName.Find("###");
        if (hashPos != TEString::npos)
            displayName = displayName.Left(hashPos);
    }

    TimeGUI::TextColored(TEColor(0.25f, 0.85f, 1.0f, 1.0f), "%s", displayName.c_str());

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float availX = avail.x;
    float compileW = 142.0f;
    float saveW = 124.0f;
    float graphBtnW = 114.0f;
    float buttonGroupWidth = compileW + saveW + 8.0f + (m_AllowGraphView ? (graphBtnW * 2.0f + 16.0f) : 0.0f);

    // Dynamically right-align toolbar buttons without colliding with title
    if (availX > buttonGroupWidth + 10.0f)
    {
        TimeGUI::SameLine(TimeGUI::GetCursorPosX() + availX - buttonGroupWidth);
    }
    else
    {
        TimeGUI::SameLine();
    }

    if (m_AllowGraphView)
    {
        bool isGraph = (m_ViewMode != DualEditorViewMode::CodeOnly);
        bool graphClicked = isGraph ? EditorUtils::PrimaryButton("[Visual Graph]", TEVector2(graphBtnW, 24.0f))
                                    : TimeGUI::Button("Visual Graph", TEVector2(graphBtnW, 24.0f));
        if (graphClicked)
        {
            if (m_ViewMode == DualEditorViewMode::CodeOnly)
            {
                TEString parseErr;
                OnScriptToGraph(m_CodeEditor.GetText(), m_WorkingGraph, parseErr);
            }
            m_ViewMode = DualEditorViewMode::GraphOnly;
        }
        TimeGUI::SameLine();
        bool codeClicked = !isGraph ? EditorUtils::PrimaryButton("[Code Editor]", TEVector2(graphBtnW, 24.0f))
                                    : TimeGUI::Button("Code Editor", TEVector2(graphBtnW, 24.0f));
        if (codeClicked)
        {
            if (m_ViewMode != DualEditorViewMode::CodeOnly)
            {
                TEString newCode;
                OnGraphToScript(m_WorkingGraph, newCode);
                m_CodeEditor.SetText(newCode);
            }
            m_ViewMode = DualEditorViewMode::CodeOnly;
        }
        TimeGUI::SameLine();
    }
    if (EditorUtils::PrimaryIconButton("Compile / Check", "UI/CompileIcon", TEVector2(compileW, 24.0f)))
    {
        ValidateAndSyncScript(tab.AssetPath, m_CodeEditor.GetText(), &tab);
    }
    TimeGUI::SameLine();

    bool isDirty = AssetEditorRegistry::IsAssetDirty(tab.AssetPath);
    bool saveClicked = isDirty
                           ? EditorUtils::WarningIconButton("Save (Ctrl+S)", "UI/SaveIcon", TEVector2(saveW, 24.0f))
                           : EditorUtils::SuccessIconButton("Save (Ctrl+S)", "UI/SaveIcon", TEVector2(saveW, 24.0f));
    if (saveClicked)
    {
        SaveTab(tab);
    }
}

bool DualViewAssetEditor::OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph)
{
    return LoadTwoSectionAsset(tab.AssetPath, outScript, outGraph);
}

bool DualViewAssetEditor::OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph)
{
    return SaveTwoSectionAsset(tab.AssetPath, inScript, inGraph);
}

bool DualViewAssetEditor::SaveTab(EditorTab &tab)
{
    TEString scriptToSave;
    if (m_LastLoadedPath == tab.AssetPath)
    {
        scriptToSave = m_CodeEditor.GetText();
        m_TabScripts[tab.AssetPath] = scriptToSave;
    }
    else if (auto *cachedScript = m_TabScripts.Find(tab.AssetPath))
    {
        scriptToSave = *cachedScript;
    }
    else
    {
        return false;
    }

    OnSyncScriptToAsset(tab, scriptToSave);
    if (OnSaveTab(tab, scriptToSave, m_WorkingGraph))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

void DualViewAssetEditor::DrawEditor(EditorTab &tab)
{
    // Initial Load / Tab Switch
    if (m_LastLoadedPath != tab.AssetPath)
    {
        if (!m_LastLoadedPath.IsEmpty())
        {
            m_TabScripts[m_LastLoadedPath] = m_CodeEditor.GetText();
        }

        TEString script;
        m_WorkingGraph.Clear();
        if (auto *cachedScript = m_TabScripts.Find(tab.AssetPath))
        {
            script = *cachedScript;
        }
        else
        {
            OnLoadTab(tab, script, m_WorkingGraph);
            m_TabScripts[tab.AssetPath] = script;
        }

        m_CodeEditor.SetText(script);
        m_LastLoadedPath = tab.AssetPath;
        m_ScriptIsDirty = false;
        m_CodeEditor.SetValidationDebounceSeconds(m_AllowGraphView ? 0.10f : 0.25f);

        ValidateAndSyncScript(tab.AssetPath, script, &tab);

        TEString currentAssetPath = tab.AssetPath;
        m_CodeEditor.OnTextChanged = [this, currentAssetPath](const TEString &newText)
        {
            m_TabScripts[currentAssetPath] = newText;
            m_ScriptIsDirty = true;
            AssetEditorRegistry::MarkAssetDirty(currentAssetPath, true);
        };
        m_CodeEditor.OnValidateRequested = [this, currentAssetPath](const TEString &currentScript)
        {
            ValidateAndSyncScript(currentAssetPath, currentScript, nullptr);
        };
    }

    // Top Toolbar
    OnDrawToolbar(tab);
    TimeGUI::Separator();

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    if (avail.x <= 10.0f || avail.y <= 10.0f)
        return;

    // Responsive partitioning: optional Left Hierarchy (matches UIAssetEditor 3-pane layout), Center Code/Graph, Right Preview/Properties
    const bool showHierarchy = HasHierarchyPanel();
    float leftPanelWidth = 0.0f;
    if (showHierarchy)
    {
        leftPanelWidth = Clamp(avail.x * 0.24f, 220.0f, 320.0f);
    }

    float rightPanelWidth = m_HasViewport ? (avail.x * m_ViewportSplitRatio) : 260.0f;
    if (rightPanelWidth < 220.0f)
        rightPanelWidth = 220.0f;

    float remainingWidth = avail.x - leftPanelWidth - rightPanelWidth - (showHierarchy ? 16.0f : 8.0f);
    if (remainingWidth < 200.0f)
        remainingWidth = 200.0f;

    // Column 1 (Optional): Hierarchy & Component Details (Left — matches UIAssetEditor)
    if (showHierarchy)
    {
        TimeGUI::BeginChild("##DualHierarchyChild", TEVector2(leftPanelWidth, avail.y), false);
        if (EditorUtils::BeginCard("##DualHierarchyCard", nullptr, false))
        {
            TimeGUI::TextColored(TEColor(0.65f, 0.82f, 1.0f, 1.0f), "Hierarchy & Components");
            TimeGUI::Separator();
            OnDrawHierarchyPanel(tab);
        }
        EditorUtils::EndCard();
        TimeGUI::EndChild();
        TimeGUI::SameLine();
    }

    // Center Workspace: Either Visual Graph OR Code Editor at full remaining width
    if (!m_AllowGraphView || m_ViewMode == DualEditorViewMode::CodeOnly)
    {
        TimeGUI::BeginChild("##DualCodeChild", TEVector2(remainingWidth, avail.y), false);
        if (EditorUtils::BeginCard("##DualCodeCard", nullptr, false))
        {
            TimeGUI::TextColored(TEColor(0.22f, 0.75f, 0.98f, 1.0f), "TScript / Code");
            TimeGUI::Separator();
            TimeGUI::BeginChild("##DualCodeEditorRegion", TEVector2(0.0f, -108.0f), false);
            m_CodeEditor.DrawSelf();
            TimeGUI::EndChild();
            TimeGUI::Separator();
            if (TimeGUI::CollapsingHeader("Output / Logs"))
            {
                if (m_CompileError.IsEmpty())
                    TimeGUI::TextColored(TEColor(0.3f, 0.9f, 0.5f, 1.0f), "[OK] Script ready.");
                else
                {
                    TimeGUI::PushStyleColor(TimeGUICol_Text, TEColor(1.0f, 0.35f, 0.35f, 1.0f));
                    TimeGUI::TextWrapped("[Error] %s", m_CompileError.c_str());
                    TimeGUI::PopStyleColor();
                }
            }
        }
        EditorUtils::EndCard();
        TimeGUI::EndChild();
    }
    else
    {
        TimeGUI::BeginChild("##DualGraphChild", TEVector2(remainingWidth, avail.y), false);
        if (EditorUtils::BeginCard("##DualGraphCard", nullptr, false))
        {
            TimeGUI::TextColored(TEColor(0.22f, 0.75f, 0.98f, 1.0f), "Visual Node Graph");
            TimeGUI::Separator();
            m_Canvas.Draw(m_WorkingGraph, TEVector2(remainingWidth - 28.0f, avail.y - 56.0f));
        }
        EditorUtils::EndCard();
        TimeGUI::EndChild();
    }

    TimeGUI::SameLine();

    // Column 3: Properties & Inspector (Right)
    TimeGUI::BeginChild("##DualRightChild", TEVector2(rightPanelWidth, avail.y), false);
    if (m_HasViewport)
    {
        if (EditorUtils::BeginCard("##DualPreviewCard", nullptr))
        {
            TimeGUI::TextColored(TEColor(0.22f, 0.75f, 0.98f, 1.0f), "Live Preview");
            TimeGUI::Separator();
            OnDrawViewport(tab, TEVector2(rightPanelWidth - 28.0f, 180.0f));
        }
        EditorUtils::EndCard();
        TimeGUI::Spacing();
    }
    if (EditorUtils::BeginCard("##DualInspectorCard", nullptr, false))
    {
        TimeGUI::TextColored(TEColor(0.92f, 0.94f, 0.98f, 1.0f), "Properties & Inspector");
        TimeGUI::Separator();
        OnDrawVarEdit(tab);
    }
    EditorUtils::EndCard();
    TimeGUI::EndChild();
}

void DualViewAssetEditor::OnValidateScript(const TEString &inScript, TEArray<CodeDiagnostic> &outDiagnostics)
{
    if (m_CodeEditor.GetLanguage() == ECodeLanguage::TScript)
    {
        outDiagnostics = TScriptAutoComplete::ValidateTScript(inScript);
    }
}

void DualViewAssetEditor::ValidateAndSyncScript(const TEString &assetPath, const TEString &script, EditorTab *tab)
{
    if (m_IsSyncing)
        return;

    m_IsSyncing = true;
    m_TabScripts[assetPath] = script;

    TEString parseErr;
    OnScriptToGraph(script, m_WorkingGraph, parseErr);
    if (tab)
    {
        OnSyncScriptToAsset(*tab, script);
    }

    TEArray<CodeDiagnostic> diagnostics;
    OnValidateScript(script, diagnostics);
    if (diagnostics.IsEmpty() && !parseErr.IsEmpty())
    {
        CodeDiagnostic diag;
        diag.Line = 1;
        diag.Column = 1;
        diag.Length = 1;
        diag.Message = parseErr;
        if (parseErr.StartsWith("Line "))
        {
            int colonIdx = parseErr.Find(":");
            if (colonIdx > 5)
            {
                int parsedLine = parseErr.Mid(5, static_cast<size_t>(colonIdx - 5)).ToInt();
                if (parsedLine > 0)
                    diag.Line = parsedLine;
            }
        }
        diagnostics.Add(diag);
    }

    if (diagnostics.IsEmpty())
    {
        m_CompileError = "";
        m_CodeEditor.ClearDiagnostics();
    }
    else
    {
        const CodeDiagnostic &first = diagnostics[0];
        m_CompileError = "Line " + TEString::FromInt(first.Line) + ":" + TEString::FromInt(first.Column) + ": " + first.Message;
        if (!first.Suggestion.IsEmpty())
        {
            m_CompileError += " [Suggestion: " + first.Suggestion + "]";
        }
        m_CodeEditor.SetDiagnostics(diagnostics);
    }

    m_ScriptIsDirty = false;
    m_IsSyncing = false;
}

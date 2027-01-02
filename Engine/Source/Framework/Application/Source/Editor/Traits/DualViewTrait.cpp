#include "PreRequisites.h"
#include "Editor/Traits/DualViewTrait.hpp"
#include "AssetComponentContainer.hpp"
#include "AssetEditorRegistry.hpp"
#include "ComponentRegistry.hpp"
#include "ECS/RenderWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TETime.hpp"
#include "Framebuffer.hpp"
#include "PropertyDrawers.hpp"
#include "Reflection/TEReflection.hpp"
#include "RenderCommand.hpp"
#include "RendererAPI.hpp"
#include "TENestedViewportManager.hpp"
#include "TScriptAutoComplete.hpp"
#include "TScriptHeaderGen.hpp"
#include "TScriptInterpreter.hpp"
#include "TScriptNodePalette.hpp"
#include "TScriptParser.hpp"
#include "TimeGUI.hpp"
#include "TransformComponent.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

static constexpr const char *s_DualViewVariablesSeparator = "---VARIABLES---";
static constexpr const char *s_DualViewScriptSeparator = "---TSCRIPT---";

static TEMutex s_DualViewStatesMutex;

static TEMap<TEString, TERef<DualViewTabState>> &GetDualViewStatesMap()
{
    static TEMap<TEString, TERef<DualViewTabState>> s_TabStates;
    return s_TabStates;
}

static TEMap<TEString, EDualViewMode> &GetPendingViewModesMap()
{
    static TEMap<TEString, EDualViewMode> s_PendingModes;
    return s_PendingModes;
}

static TEString SerializeDualViewVariables(const TEArray<DualViewVariable> &variables)
{
    if (variables.IsEmpty())
        return "";

    TEString out;
    for (size_t i = 0; i < variables.Num(); ++i)
    {
        const DualViewVariable &v = variables[i];
        if (v.Name.IsEmpty())
            continue;
        out += "Var: " + v.Name + "|" + v.TypeName + "|" + v.Value.ToString() + "\n";
        if (!v.Category.IsEmpty() && v.Category != "Default")
            out += "  Category: " + v.Category + "\n";
        if (v.RareSpec && !v.RareSpec->IsDefault())
        {
            const TEPropertySpec &spec = *v.RareSpec;
            if (!spec.DisplayName.IsEmpty())
                out += "  DisplayName: " + spec.DisplayName + "\n";
            if (!spec.Tooltip.IsEmpty())
                out += "  Tooltip: " + spec.Tooltip + "\n";
            if (!spec.Category.IsEmpty() && spec.Category != v.Category)
                out += "  SpecCategory: " + spec.Category + "\n";
            if (spec.Editability != TEPropertyEditability::EditAnywhere)
                out += "  Editability: " + TEString::FromInt(TECast<int32>(spec.Editability)) + "\n";
            if (spec.Persistence != TEPropertyPersistence::Default)
                out += "  Persistence: " + TEString::FromInt(TECast<int32>(spec.Persistence)) + "\n";
            if (spec.RepType != TEPropertyRepType::None)
                out += "  RepType: " + TEString::FromInt(TECast<int32>(spec.RepType)) + "\n";
            if (spec.RepMethod != TEPropertyRepMethod::Everyone)
                out += "  RepMethod: " + TEString::FromInt(TECast<int32>(spec.RepMethod)) + "\n";
            if (spec.Reliability != TENetReliability::Reliable)
                out += "  Reliability: " + TEString::FromInt(TECast<int32>(spec.Reliability)) + "\n";
            if (spec.InitialOnly)
                out += "  InitialOnly: 1\n";
            if (!spec.OnRepFunc.IsEmpty())
                out += "  OnRepFunc: " + spec.OnRepFunc + "\n";
            if (!spec.EditCondition.IsEmpty())
                out += "  EditCondition: " + spec.EditCondition + "\n";
            if (spec.EditConditionHides)
                out += "  EditConditionHides: 1\n";
        }
    }
    return out;
}

static void DeserializeDualViewVariables(const TEString &raw, TEArray<DualViewVariable> &variables)
{
    if (raw.Trim().IsEmpty())
        return;

    DualViewVariable *currentVar = nullptr;
    TEArray<TEString> lines = raw.Split('\n');
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i];
        if (!line.IsEmpty() && line[line.Length() - 1] == '\r')
            line = line.Left(line.Length() - 1);
        TEString trimmed = line.Trim();
        if (trimmed.IsEmpty())
            continue;

        if (trimmed.StartsWith("Var:"))
        {
            TEString body = trimmed.Mid(4).Trim();
            int32 p1 = body.Find("|");
            if (p1 == -1)
                continue;
            int32 p2 = body.Find("|", static_cast<size_t>(p1 + 1));
            TEString name = body.Left(static_cast<size_t>(p1)).Trim();
            TEString typeName = (p2 != -1)
                                    ? body.Substr(static_cast<size_t>(p1 + 1), static_cast<size_t>(p2 - p1 - 1)).Trim()
                                    : body.Mid(static_cast<size_t>(p1 + 1)).Trim();
            TEString valStr = (p2 != -1) ? body.Mid(static_cast<size_t>(p2 + 1)) : TEString("");

            if (name.IsEmpty())
                continue;

            currentVar = nullptr;
            for (size_t vi = 0; vi < variables.Num(); ++vi)
            {
                if (variables[vi].Name == name)
                {
                    currentVar = &variables[vi];
                    break;
                }
            }
            if (!currentVar)
            {
                DualViewVariable newVar;
                newVar.Name = name;
                variables.Add(TEMove(newVar));
                currentVar = &variables[variables.Num() - 1];
            }

            currentVar->TypeName = typeName.IsEmpty() ? "float" : typeName;
            currentVar->Value = DataPropertyValue::CreateDefaultForType(currentVar->TypeName);
            if (!valStr.IsEmpty())
                currentVar->Value = DataPropertyValue::FromString(currentVar->Value.Type, valStr, currentVar->TypeName);
        }
        else if (currentVar)
        {
            int32 colon = trimmed.Find(":");
            if (colon == -1)
                continue;
            TEString key = trimmed.Left(static_cast<size_t>(colon)).Trim();
            TEString val = trimmed.Mid(static_cast<size_t>(colon + 1)).Trim();
            if (key == "Category")
                currentVar->Category = val;
            else if (key == "DisplayName")
                currentVar->EnsureSpec().DisplayName = val;
            else if (key == "Tooltip")
                currentVar->EnsureSpec().Tooltip = val;
            else if (key == "SpecCategory")
                currentVar->EnsureSpec().Category = val;
            else if (key == "Editability")
                currentVar->EnsureSpec().Editability = TECast<TEPropertyEditability>(val.ToInt());
            else if (key == "Persistence")
                currentVar->EnsureSpec().Persistence = TECast<TEPropertyPersistence>(val.ToInt());
            else if (key == "RepType")
                currentVar->EnsureSpec().RepType = TECast<TEPropertyRepType>(val.ToInt());
            else if (key == "RepMethod")
                currentVar->EnsureSpec().RepMethod = TECast<TEPropertyRepMethod>(val.ToInt());
            else if (key == "Reliability")
                currentVar->EnsureSpec().Reliability = TECast<TENetReliability>(val.ToInt());
            else if (key == "InitialOnly")
                currentVar->EnsureSpec().InitialOnly = (val.ToInt() != 0);
            else if (key == "OnRepFunc")
                currentVar->EnsureSpec().OnRepFunc = val;
            else if (key == "EditCondition")
                currentVar->EnsureSpec().EditCondition = val;
            else if (key == "EditConditionHides")
                currentVar->EnsureSpec().EditConditionHides = (val.ToInt() != 0);
        }
    }
}

static bool ResolveTargetEntity(AssetEditorTabComponent &tab, DualViewTabState &state, const DualViewTraitConfig &cfg,
                                EntityManager *&outEm, EntityID &outRootId)
{
    outEm = nullptr;
    outRootId = 0;
    if (cfg.GetAssetComponentContainerFn)
    {
        if (AssetComponentContainer *container = cfg.GetAssetComponentContainerFn(tab))
        {
            container->EnsureInitialized("Root");
            outEm = container->GetEntityManager();
            if (cfg.AllowNestedECSNodes && state.SelectedNodeID != 0 && container->FindNode(state.SelectedNodeID))
                outRootId = state.SelectedNodeID;
            else
                outRootId = container->GetRootID();
            return (outEm != nullptr && outRootId != 0);
        }
    }
    if (state.PreviewScene && state.PreviewEntity.IsValid())
    {
        outEm = &state.PreviewScene->GetEntityManager();
        outRootId = state.PreviewEntity.GetID();
        return true;
    }
    return false;
}

TERef<DualViewTabState> DualViewTrait::FindTabState(const TEString &assetPath)
{
    TELockGuard<TEMutex> lock(s_DualViewStatesMutex);
    if (auto *existing = GetDualViewStatesMap().Find(assetPath))
        return *existing;
    return nullptr;
}

void DualViewTrait::CloseTab(const TEString &assetPath)
{
    {
        TELockGuard<TEMutex> lock(s_DualViewStatesMutex);
        GetDualViewStatesMap().Remove(assetPath);
        GetPendingViewModesMap().Remove(assetPath);
    }
    TENestedViewportManager::Get().DestroyViewport("AssetPreview_" + assetPath);
}

void DualViewTrait::ClearAllStates()
{
    TEArray<TEString> keys;
    {
        TELockGuard<TEMutex> lock(s_DualViewStatesMutex);
        auto &map = GetDualViewStatesMap();
        for (const auto &[path, _] : map)
            keys.Add(path);
        map.Clear();
        GetPendingViewModesMap().Clear();
    }
    for (size_t i = 0; i < keys.Num(); ++i)
        TENestedViewportManager::Get().DestroyViewport("AssetPreview_" + keys[i]);
}

void DualViewTrait::StripDualViewSections(TEString &source, DualViewTabState &state)
{
    const TEString layoutSepStr(GraphLayoutData::kSectionSeparator);
    const TEString varsSepStr(s_DualViewVariablesSeparator);
    const size_t layoutSepLen = layoutSepStr.Length();
    const size_t varsSepLen = varsSepStr.Length();

    while (true)
    {
        const int32 layoutIdx = source.Find(layoutSepStr);
        const int32 varsIdx = source.Find(varsSepStr);
        if (layoutIdx == -1 && varsIdx == -1)
            break;

        const bool takeLayout = (layoutIdx > varsIdx);
        const int32 splitIdx = takeLayout ? layoutIdx : varsIdx;
        const size_t sepLen = takeLayout ? layoutSepLen : varsSepLen;
        const TEString sectionRaw = source.Mid(static_cast<size_t>(splitIdx) + sepLen);
        if (takeLayout)
            state.GraphLayout = GraphLayoutData::Parse(sectionRaw);
        else
            DeserializeDualViewVariables(sectionRaw, state.Variables);

        source = source.Left(static_cast<size_t>(splitIdx));
        if (!source.IsEmpty() && source[source.Length() - 1] == '\n')
        {
            source = source.Left(source.Length() - 1);
            if (!source.IsEmpty() && source[source.Length() - 1] == '\r')
                source = source.Left(source.Length() - 1);
        }
    }
}

void DualViewTrait::ComputeDiagnosticCounts(const TEArray<CodeDiagnostic> &diags, uint32 &outErrors,
                                            uint32 &outWarnings)
{
    outErrors = 0;
    outWarnings = 0;
    for (size_t i = 0; i < diags.Num(); ++i)
    {
        if (diags[i].IsWarning)
            ++outWarnings;
        else
            ++outErrors;
    }
}

bool DualViewTrait::MatchesLogFilter(EDualViewLogFilter filter, EDualViewLogSeverity severity, bool isDiagnostic)
{
    switch (filter)
    {
    case EDualViewLogFilter::All:
        return true;
    case EDualViewLogFilter::Errors:
        return severity == EDualViewLogSeverity::Error;
    case EDualViewLogFilter::Warnings:
        return severity == EDualViewLogSeverity::Warning;
    case EDualViewLogFilter::Log:
        return !isDiagnostic;
    }
    return true;
}

DualViewTabState &DualViewTrait::GetOrCreateTabState(AssetEditorTabComponent &tab, const DualViewTraitConfig &cfg)
{
    if (TERef<DualViewTabState> existing = FindTabState(tab.AssetPath))
        return *existing;

    const TEString editorId = "##CodeEdit_" + (tab.AssetPath.IsEmpty() ? cfg.AssetType : tab.AssetPath);
    auto state = CreateRef<DualViewTabState>(editorId);
    state->CodeEditor.SetLanguage(ECodeLanguage::TScript);
    state->CodeEditor.SetCompletionProvider(
        [](const TEString &prefix, const TEString &linePrefix, const TEString &fullSource)
        { return TScriptAutoComplete::GetCodeCompletions(prefix, linePrefix, fullSource); });

    const TEString assetPath = tab.AssetPath;
    const AssetEditorTabComponent tabCopy = tab;
    const DualViewTraitConfig cfgCopy = cfg;
    DualViewTabState *rawState = state.get();
    state->CodeEditor.OnTextChanged = [assetPath](const TEString &)
    { AssetEditorRegistry::MarkAssetDirty(assetPath, true); };
    state->CodeEditor.OnValidateRequested = [tabCopy, cfgCopy, rawState](const TEString &src)
    {
        if (rawState)
        {
            AssetEditorTabComponent liveTab = tabCopy;
            DualViewTrait::ValidateCodeEditor(liveTab, *rawState, src, cfgCopy);
        }
    };
    state->CodeEditor.OnBreakpointToggled = [assetPath, rawState](int line, bool enabled)
    {
        TScriptInterpreter::SetGlobalBreakpoint(assetPath, line, enabled);
        if (rawState)
        {
            DualViewTrait::AppendOutputLog(
                *rawState,
                TEString(enabled ? "Breakpoint enabled at line " : "Breakpoint cleared at line ") +
                    TEString::FromInt(line),
                EDualViewLogSeverity::Info, "Debug", line, 1);
        }
    };
    state->CodeEditor.OnLineClicked = [rawState](int line)
    {
        if (!rawState)
            return;
        const auto &diags = rawState->CodeEditor.GetDiagnostics();
        for (size_t i = 0; i < diags.Num(); ++i)
        {
            if (diags[i].Line == line)
            {
                DualViewTrait::AppendOutputLog(*rawState, diags[i].Message,
                                               diags[i].IsWarning ? EDualViewLogSeverity::Warning
                                                                  : EDualViewLogSeverity::Error,
                                               "Diagnostic", diags[i].Line, diags[i].Column);
                break;
            }
        }
    };

    state->GraphEditor.SetTextureResolver(
        [](const TEString &key) -> GraphSpriteRef
        {
            GraphSpriteRef ref;
            if (const UIAtlasEntry *e = UIIconAtlas::Get().Find(key))
            {
                ref.TextureID = UIIconAtlas::Get().GetTextureID();
                ref.UVMin = e->UVMin;
                ref.UVMax = e->UVMax;
                ref.PixelSize = e->PixelSize;
            }
            return ref;
        });
    state->GraphEditor.OnGraphChanged = [assetPath, rawState]()
    {
        if (rawState)
            rawState->GraphDirty = true;
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    };
    state->GraphEditor.OnCreateNodeFromPalette = [rawState](const GraphPaletteEntry &entry,
                                                            const TEVector2 &worldPos) -> TERef<GraphNode>
    { return rawState ? TScriptNodePalette::CreateNodeFromEntry(rawState->GraphEditor, entry, worldPos) : nullptr; };
    state->GraphEditor.OnQueryPinChoices = [tabCopy, cfgCopy, rawState](const GraphNode &node, const TEString &pinName,
                                                                        const TEString &pinType) -> TEArray<TEString>
    {
        if (!rawState || !cfgCopy.OnQueryPinChoicesFn)
            return {};
        AssetEditorTabComponent liveTab = tabCopy;
        return cfgCopy.OnQueryPinChoicesFn(liveTab, *rawState, node, pinName, pinType);
    };
    state->GraphEditor.OnActiveFunctionChanged = [rawState](uint64 activeFuncId)
    {
        if (!rawState)
            return;
        const TEArray<GraphLocalVar> *locals = nullptr;
        if (activeFuncId != 0)
            if (const GraphNode *fn = rawState->GraphEditor.FindNode(activeFuncId))
                locals = &fn->LocalVariables;
        rawState->GraphEditor.SetPalette(
            TScriptNodePalette::BuildPalette(rawState->Variables, nullptr, rawState->ParentClassName, locals));
    };

    state->ParentClassName = cfg.DefaultParentClassName.IsEmpty() ? cfg.ReflectedClassName : cfg.DefaultParentClassName;
    if (state->ParentClassName.IsEmpty())
        state->ParentClassName = cfg.AssetType;

    state->PreviewScene = CreateScope<Scene>("DualViewPreview");
    state->PreviewEntity = state->PreviewScene->CreateEntity(tab.Title.IsEmpty() ? "PreviewRoot" : tab.Title);
    if (cfg.OnInitPreviewSceneFn)
        cfg.OnInitPreviewSceneFn(tab, *state);
    if (cfg.OnInitVariablesFn)
        cfg.OnInitVariablesFn(tab, *state);

    TEString source;
    const bool loaded = cfg.LoadSourceFn ? cfg.LoadSourceFn(tab, source) : DefaultLoadSource(tab, source);
    if (!loaded || source.Trim().IsEmpty())
    {
        const TEString stem = tab.AssetPath.IsEmpty() ? cfg.AssetType : tab.AssetPath.GetStem();
        const TEString tmpl = cfg.CreateDefaultTemplateFn ? cfg.CreateDefaultTemplateFn(stem) : TEString("");
        const int32 sepIdx = tmpl.Find(s_DualViewScriptSeparator);
        if (sepIdx != -1)
        {
            int32 bodyStart = sepIdx + 13;
            if (bodyStart < static_cast<int32>(tmpl.Length()) && tmpl[bodyStart] == '\r')
                ++bodyStart;
            if (bodyStart < static_cast<int32>(tmpl.Length()) && tmpl[bodyStart] == '\n')
                ++bodyStart;
            source = tmpl.Substr(bodyStart);
        }
        else
        {
            source = tmpl;
        }
    }

    StripDualViewSections(source, *state);

    if (!tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath))
        state->CachedFileSizeBytes = static_cast<uint64>(TEFileSystem::FileSize(tab.AssetPath));

    SyncCodeEditorReflection(tab, *state, cfg);
    if (!source.IsEmpty())
    {
        state->CodeEditor.SetText(source);
        ValidateCodeEditor(tab, *state, source, cfg);
        if (state->GraphLayout.NodePositions.IsEmpty())
            state->GraphLayout = BuildDefaultGraphLayoutForSource(source, state->Variables, cfg);
    }
    state->Loaded = true;

    bool hasPendingMode = false;
    EDualViewMode pendingMode = EDualViewMode::Code;
    DualViewTabState *resultPtr = state.get();
    {
        TELockGuard<TEMutex> lock(s_DualViewStatesMutex);
        auto &pendingMap = GetPendingViewModesMap();
        if (EDualViewMode *pending = pendingMap.Find(tab.AssetPath))
        {
            pendingMode = *pending;
            hasPendingMode = true;
            pendingMap.Remove(tab.AssetPath);
        }
        GetDualViewStatesMap()[tab.AssetPath] = TEMove(state);
    }
    if (hasPendingMode)
        SwitchViewMode(*resultPtr, pendingMode, cfg);
    return *resultPtr;
}

GraphLayoutData DualViewTrait::BuildDefaultGraphLayoutForSource(const TEString &tscriptSource,
                                                                const TEArray<DualViewVariable> &variables,
                                                                const DualViewTraitConfig &cfg)
{
    GraphLayoutData outLayout;
    if (tscriptSource.Trim().IsEmpty())
        return outLayout;

    TScriptParseOptions opts;
    opts.AllowClassDecl = cfg.AllowClassDeclInCode;
    opts.AllowTopLevelVar = cfg.AllowTopLevelVarInCode;
    TScriptProgram program;
    if (!TScriptParser::ValidateSource(tscriptSource, nullptr, &program, opts))
        return outLayout;

    TEMap<TEString, TEString> varTypes;
    for (size_t i = 0; i < variables.Num(); ++i)
        varTypes[variables[i].Name] = variables[i].TypeName;

    UINodeGraph tempGraph;
    GraphLayoutData emptyLayout;
    TScriptGraphModel::BuildFromProgram(program, emptyLayout, tempGraph, tscriptSource, &varTypes);

    float minX = 48.0f;
    float minY = 48.0f;
    const auto &nodes = tempGraph.GetNodes();
    for (size_t i = 0; i < nodes.Num(); ++i)
    {
        if (!nodes[i] || nodes[i]->IsCommentNote())
            continue;
        if (!nodes[i]->LayoutKey.IsEmpty())
            outLayout.NodePositions[nodes[i]->LayoutKey] = nodes[i]->Position;
        if (nodes[i]->Position.x < minX)
            minX = nodes[i]->Position.x;
        if (nodes[i]->Position.y < minY)
            minY = nodes[i]->Position.y;
    }

    const TEString starterNote = cfg.DefaultGraphStarterNote.IsEmpty()
                                     ? (cfg.AssetType + " Graph (Right-click to add nodes)")
                                     : cfg.DefaultGraphStarterNote;
    if (!starterNote.IsEmpty() && !nodes.IsEmpty())
    {
        GraphNoteLayout nl;
        nl.Key = "note:starter";
        nl.Position = TEVector2(minX, Max(8.0f, minY - 56.0f));
        const float noteW = Max(260.0f, static_cast<float>(starterNote.Length()) * 8.2f + 64.0f);
        nl.Size = TEVector2(noteW, 40.0f);
        nl.Text = starterNote;
        outLayout.Notes.Add(nl);
    }
    return outLayout;
}

bool DualViewTrait::DefaultLoadSource(const AssetEditorTabComponent &tab, TEString &outSource)
{
    if (tab.AssetPath.IsEmpty() || !TEFileSystem::Exists(tab.AssetPath))
        return false;

    const TEString raw = TEFileSystem::ReadAllText(tab.AssetPath);
    const int32 sepIdx = raw.Find(s_DualViewScriptSeparator);
    if (sepIdx != -1)
    {
        int32 bodyStart = sepIdx + 13;
        if (bodyStart < static_cast<int32>(raw.Length()) && raw[bodyStart] == '\r')
            ++bodyStart;
        if (bodyStart < static_cast<int32>(raw.Length()) && raw[bodyStart] == '\n')
            ++bodyStart;
        outSource = raw.Substr(bodyStart);
    }
    else
    {
        outSource = raw;
    }
    return true;
}

bool DualViewTrait::DefaultSaveSource(const AssetEditorTabComponent &tab, const TEString &source,
                                      const DualViewTraitConfig &cfg)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    const TEString name = tab.AssetPath.GetStem();
    TEString content;
    content += cfg.AssetType + ": " + name + "\n";
    if (!cfg.ReflectedClassName.IsEmpty())
        content += "Class: " + cfg.ReflectedClassName + "\n";
    content += TEString(s_DualViewScriptSeparator) + "\n";
    content += source;
    return TEFileSystem::WriteAllText(tab.AssetPath, content);
}

bool DualViewTrait::Save(AssetEditorTabComponent &tab, const DualViewTraitConfig &cfg)
{
    TERef<DualViewTabState> stateRef = FindTabState(tab.AssetPath);
    if (!stateRef)
        return false;

    DualViewTabState &state = *stateRef;
    if (state.ViewMode == EDualViewMode::Graph && state.GraphDirty)
    {
        TEString emitted;
        GraphBuildReport report = TScriptGraphModel::EmitTScript(state.GraphEditor, state.GraphLayout, emitted);
        for (size_t i = 0; i < report.Warnings.Num(); ++i)
            AppendOutputLog(state, report.Warnings[i], EDualViewLogSeverity::Warning, "Graph");
        state.CodeEditor.SetText(emitted);
        ValidateCodeEditor(tab, state, emitted, cfg);
    }

    TEString toWrite = state.CodeEditor.GetText();
    const TEString varsSerialized = SerializeDualViewVariables(state.Variables);
    if (!varsSerialized.IsEmpty())
    {
        if (!toWrite.IsEmpty() && toWrite[toWrite.Length() - 1] != '\n')
            toWrite += "\n";
        toWrite += TEString(s_DualViewVariablesSeparator) + "\n" + varsSerialized;
    }
    const TEString layoutSerialized = state.GraphLayout.Serialize();
    if (!layoutSerialized.IsEmpty())
    {
        if (!toWrite.IsEmpty() && toWrite[toWrite.Length() - 1] != '\n')
            toWrite += "\n";
        toWrite += TEString(GraphLayoutData::kSectionSeparator) + "\n" + layoutSerialized;
    }

    const bool saved = cfg.SaveSourceFn ? cfg.SaveSourceFn(tab, toWrite) : DefaultSaveSource(tab, toWrite, cfg);
    if (saved)
    {
        state.GraphDirty = false;
        tab.Dirty = false;
        state.LastSavedTimeStr = PlatformUtils::FormatLocalTimeHMS();
        if (!tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath))
        {
            state.CachedFileSizeBytes = static_cast<uint64>(TEFileSystem::FileSize(tab.AssetPath));
            const TEString codeText = state.CodeEditor.GetText();
            TScriptProgram prog;
            if (!codeText.Trim().IsEmpty() && TScriptParser::ValidateSource(codeText, nullptr, &prog) &&
                (!prog.classes.IsEmpty() || !prog.structs.IsEmpty() || !prog.enums.IsEmpty() ||
                 !prog.topLevel.IsEmpty()))
            {
                const TEString dir = tab.AssetPath.GetParentPath();
                const TEString stem = tab.AssetPath.GetStem();
                const TEString headerPath =
                    dir.IsEmpty() ? (stem + ".generated.hpp") : (dir / (stem + ".generated.hpp"));
                TScriptHeaderGen::GenerateForProgram(prog, headerPath);
            }
        }
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

bool DualViewTrait::SwitchViewMode(DualViewTabState &state, EDualViewMode targetMode, const DualViewTraitConfig &cfg)
{
    if (targetMode == EDualViewMode::Code)
    {
        state.ViewMode = EDualViewMode::Code;
        return true;
    }

    TScriptParseOptions opts;
    opts.AllowClassDecl = cfg.AllowClassDeclInCode;
    opts.AllowTopLevelVar = cfg.AllowTopLevelVarInCode;
    TScriptDiagnostic diag;
    TScriptProgram program;
    if (!TScriptParser::ValidateSource(state.CodeEditor.GetText(), &diag, &program, opts))
    {
        AppendOutputLog(state, "Cannot switch: " + diag.message, EDualViewLogSeverity::Error, "Graph",
                        static_cast<int32>(diag.line), static_cast<int32>(diag.column));
        return false;
    }

    state.GraphEditor.SetPalette(TScriptNodePalette::BuildPalette(state.Variables, &program, state.ParentClassName));
    TEMap<TEString, TEString> varTypes;
    for (size_t vi = 0; vi < state.Variables.Num(); ++vi)
        varTypes[state.Variables[vi].Name] = state.Variables[vi].TypeName;

    GraphBuildReport report = TScriptGraphModel::BuildFromProgram(program, state.GraphLayout, state.GraphEditor,
                                                                  state.CodeEditor.GetText(), &varTypes);
    if (!report.Warnings.IsEmpty())
        state.GraphEditor.SetDiagnosticsBanner(report.Warnings[0]);
    for (size_t wi = 0; wi < report.Warnings.Num(); ++wi)
        AppendOutputLog(state, report.Warnings[wi], EDualViewLogSeverity::Warning, "Graph");

    state.GraphEditor.RequestInitialFrame();
    state.GraphDirty = false;
    state.ViewMode = EDualViewMode::Graph;
    return true;
}

bool DualViewTrait::SetGraphViewMode(const TEString &assetPath, bool enabled, const DualViewTraitConfig &cfg)
{
    const EDualViewMode targetMode = enabled ? EDualViewMode::Graph : EDualViewMode::Code;
    TERef<DualViewTabState> stateRef = FindTabState(assetPath);
    if (!stateRef || !stateRef->Loaded)
    {
        TELockGuard<TEMutex> lock(s_DualViewStatesMutex);
        GetPendingViewModesMap()[assetPath] = targetMode;
        return true;
    }
    return SwitchViewMode(*stateRef, targetMode, cfg);
}

void DualViewTrait::DrawDefaultInspector(AssetEditorTabComponent &tab, DualViewTabState &state,
                                         const DualViewTraitConfig &cfg)
{
    if (!cfg.ReflectedClassName.IsEmpty())
    {
        if (const auto *type = TEReflectionRegistry::Get().FindClass(cfg.ReflectedClassName))
        {
            TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f),
                                 TEString::Format("Class: %s", type->GetName().c_str()));
            TimeGUI::Separator();
            const auto &props = type->GetProperties();
            TimeGUI::TextMuted(TEString::Format("Reflected Properties (%zu)", props.Num()));
            for (const auto &prop : props)
                TimeGUI::Text(TEString::Format("  %s : %s", prop.GetName().c_str(), prop.GetTypeName().c_str()));
            return;
        }
    }

    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), TEString::Format("%s Inspector", cfg.AssetType.c_str()));
    TimeGUI::TextWrapped(cfg.Description);
    TimeGUI::Separator();
    TimeGUI::TextMuted(TEString::Format("Asset: %s", tab.Title.c_str()));
    if (state.PreviewScene && state.PreviewEntity.IsValid())
        TimeGUI::TextMuted(TEString::Format("ECS Preview Entity: %llu", TECast<uint64>(state.PreviewEntity.GetID())));
}

void DualViewTrait::AppendOutputLog(DualViewTabState &state, const TEString &line, EDualViewLogSeverity severity,
                                    const TEString &source, int32 lineNum, int32 colNum)
{
    DualViewLogEntry entry;
    entry.Severity = severity;
    entry.Line = lineNum;
    entry.Column = colNum;
    entry.Timestamp = PlatformUtils::FormatLocalTimeHMS();
    entry.Source = source;
    entry.Message = line;

    if (entry.Source.IsEmpty() && line.StartsWith("["))
    {
        const int32 closeBracket = line.Find("]");
        if (closeBracket > 1)
        {
            entry.Source = line.Substr(1, static_cast<size_t>(closeBracket - 1)).Trim();
            entry.Message = line.Mid(static_cast<size_t>(closeBracket + 1)).Trim();
        }
    }

    state.OutputLogs.Add(TEMove(entry));
    if (state.OutputLogs.Num() > 200)
        state.OutputLogs.RemoveAt(0);
    state.LogScrollDirty = true;
}

void DualViewTrait::OnRender(AssetEditorTabComponent &tab, const DualViewTraitConfig &cfg)
{
    if (!cfg.HasPreview)
        return;

    TERef<DualViewTabState> stateRef = FindTabState(tab.AssetPath);
    if (!stateRef || !stateRef->Loaded || !stateRef->PreviewActive)
        return;

    const TEString vpId = "AssetPreview_" + tab.AssetPath;
    if (stateRef->PreviewDrawnSinceRender)
    {
        stateRef->PreviewDrawnSinceRender = false;
        stateRef->InactivePreviewTicks = 0;
    }
    else
    {
        if (++stateRef->InactivePreviewTicks >= 60u)
        {
            if (stateRef->PreviewViewport)
            {
                stateRef->PreviewViewport->ReleaseRetiredFramebuffer();
                stateRef->PreviewViewport.Reset();
            }
            TENestedViewportManager::Get().DestroyViewport(vpId);
            stateRef->RetiredPreviewFramebuffer.Reset();
            stateRef->PreviewActive = false;
            stateRef->InactivePreviewTicks = 0;
        }
        return;
    }

    const uint32 vpW = stateRef->PendingPreviewWidth;
    const uint32 vpH = stateRef->PendingPreviewHeight;
    if (vpW == 0 || vpH == 0)
        return;

    stateRef->RetiredPreviewFramebuffer.Reset();
    if (stateRef->PreviewViewport)
        stateRef->PreviewViewport->ReleaseRetiredFramebuffer();

    if (!stateRef->PreviewViewport)
    {
        stateRef->PreviewViewport = TENestedViewportManager::Get().GetViewport(vpId);
        if (!stateRef->PreviewViewport)
            stateRef->PreviewViewport = TENestedViewportManager::Get().CreateViewport(vpId, vpW, vpH);
    }
    if (stateRef->PreviewViewport)
        stateRef->PreviewViewport->Resize(vpW, vpH);
    if (!stateRef->PreviewRenderer)
        stateRef->PreviewRenderer = Renderer2D::Create();

    TERef<Framebuffer> fb = stateRef->PreviewViewport ? stateRef->PreviewViewport->GetFramebuffer() : nullptr;
    if (!fb || !stateRef->PreviewRenderer)
        return;

    EntityManager *em = nullptr;
    EntityID rootId = 0;
    ResolveTargetEntity(tab, *stateRef, cfg, em, rootId);

    fb->Bind();
    RenderCommand::SetViewport(0, 0, vpW, vpH);
    RenderCommand::SetClearColor(TEVector4(0.0f, 0.0f, 0.0f, 1.0f));
    RenderCommand::Clear();

    const float32 aspect = TECast<float32>(vpW) / TECast<float32>(vpH);
    const float32 halfH = Max(0.5f, stateRef->PreviewZoom);
    const float32 halfW = halfH * aspect;
    const TEMatrix4 viewProj = TEMatrix4::Ortho(-halfW, halfW, -halfH, halfH, -10.0f, 10.0f);

    stateRef->PreviewRenderer->BeginFrame(viewProj);
    stateRef->PreviewRenderer->DrawLine(TEVector2(-halfW, -0.9f), TEVector2(halfW, -0.9f), 0.02f,
                                        TEColor(0.25f, 0.35f, 0.45f, 0.85f));

    if (em && rootId != 0)
    {
        RenderWorld previewWorld;
        previewWorld.ExtractEntity(*em, rootId, &stateRef->HiddenComponents);
        previewWorld.SwapBuffers();
        stateRef->PreviewRenderer->SubmitRenderWorld(previewWorld.GetReadFrame());
    }

    stateRef->PreviewRenderer->EndFrame();
    stateRef->PreviewRenderer->Flush();
    fb->Unbind();
}

void DualViewTrait::DrawECSViewportPreview(AssetEditorTabComponent &tab, DualViewTabState &state, const TEString &title,
                                           float32 height)
{
    (void)tab;
    TimeGUI::Text(title);

    const TEVector2 avail = TimeGUI::GetAvailableRegion();
    const float32 previewH = height > 0.0f ? height : Max(140.0f, avail.y - 4.0f);

    TimeGUI::BeginPanel("##ECSViewportPreviewBox", TEVector2(avail.x, previewH), true);

    const TEVector2 vpSize = TimeGUI::GetAvailableRegion();
    const uint32 vpW = vpSize.x > 4.0f ? TECast<uint32>(vpSize.x) : 0;
    const uint32 vpH = vpSize.y > 4.0f ? TECast<uint32>(vpSize.y) : 0;

    if (vpW > 0 && vpH > 0)
    {
        state.PreviewActive = true;
        state.PreviewDrawnSinceRender = true;
        state.PendingPreviewWidth = vpW;
        state.PendingPreviewHeight = vpH;

        TERef<Framebuffer> fb = state.PreviewViewport ? state.PreviewViewport->GetFramebuffer() : nullptr;
        const uintptr_t texId = fb ? fb->GetColorAttachmentRendererID() : 0;
        if (texId != 0)
        {
            const bool flipY =
                (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
            const TEVector2 uv0 = flipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
            const TEVector2 uv1 = flipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
            TimeGUI::Image(TECast<TimeGUITextureID>(texId), vpSize, uv0, uv1);

            const TEVector4 itemRect = TimeGUI::GetItemRect();
            const TEVector2 vpMin(itemRect.x, itemRect.y);
            const TEVector2 vpRectSize(itemRect.z, itemRect.w);
            TimeGUIDrawList dl = TimeGUI::GetDrawList();
            const float32 halfH = Max(0.5f, state.PreviewZoom);
            const float32 pxPerUnit = vpRectSize.y / (halfH * 2.0f);
            EditorUtils::DrawInfinite2DGrid(dl, vpMin, vpRectSize, TEVector2(0.0f, 0.0f), pxPerUnit);
        }
    }

    TimeGUI::EndPanel();
}

void DualViewTrait::DrawParentClassPicker(AssetEditorTabComponent &tab, DualViewTabState &state,
                                          const DualViewTraitConfig &cfg)
{
    TimeGUI::TextMuted("Parent:");
    if (TimeGUI::BeginCombo("##ParentClassPicker", state.ParentClassName.c_str(), UIDimension::Px(200.0f)))
    {
        TEString defaultParent =
            cfg.DefaultParentClassName.IsEmpty() ? cfg.ReflectedClassName : cfg.DefaultParentClassName;
        if (defaultParent.IsEmpty())
            defaultParent = cfg.AssetType;

        if (TimeGUI::Selectable(defaultParent.c_str(), state.ParentClassName == defaultParent))
        {
            state.ParentClassName = defaultParent;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }

        const auto &classes = TEReflectionRegistry::Get().GetAllClasses();
        for (const auto &pair : classes)
        {
            const TEString &clsName = pair.first;
            if (clsName == defaultParent)
                continue;
            if (TimeGUI::Selectable(clsName.c_str(), state.ParentClassName == clsName))
            {
                state.ParentClassName = clsName;
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        TimeGUI::EndCombo();
    }
}

void DualViewTrait::DrawVariableContainer(AssetEditorTabComponent &tab, DualViewTabState &state,
                                          const DualViewTraitConfig &cfg)
{
    TimeGUI::Text("Variables");
    TimeGUI::Separator();

    TETypePickerFilter effectiveFilter = cfg.VariableTypeFilter;
    if (!effectiveFilter.AllowedTypes.IsEmpty())
    {
        const TEArray<TEString> extras = EditorWorld::GetExtendedAssetParamTypes(cfg.AssetType);
        for (size_t i = 0; i < extras.Num(); ++i)
            effectiveFilter.AddAllowedType(extras[i]);
    }
    const TEReflectionRegistry &reflReg = TEReflectionRegistry::Get();
    auto isVarTypeAllowed = [&](const TEString &typeName) -> bool
    {
        if (!effectiveFilter.IsRestricted())
            return true;
        if (const TETypeDescriptor *desc = reflReg.FindDescriptor(typeName))
            return effectiveFilter.Matches(*desc, reflReg);
        for (size_t i = 0; i < effectiveFilter.AllowedTypes.Num(); ++i)
        {
            if (effectiveFilter.AllowedTypes[i].Equals(typeName, ESearchCase::IgnoreCase))
                return true;
        }
        return false;
    };
    if (!effectiveFilter.AllowedTypes.IsEmpty() && !isVarTypeAllowed(state.NewVarTypeName))
        state.NewVarTypeName = effectiveFilter.AllowedTypes[0];
    if (!effectiveFilter.AllowsContainer(state.NewVarContainer))
        state.NewVarContainer = TEContainerKind::Single;

    TimeGUI::InputText("##NewVarName", state.NewVarName, "Variable name...");

    TimeGUI::BeginRow(6.0f);
    const bool hasVarContainer = (effectiveFilter.ContainerMask != TEContainerMask_Single);
    const float addRowRem = TimeGUI::GetRemainingRowWidth();
    const float addComboW = Max(76.0f, addRowRem - 72.0f - (hasVarContainer ? 34.0f : 0.0f));
    EditorUtils::DrawTypePicker("##NewVarType", state.NewVarTypeName, &state.NewVarContainer, effectiveFilter,
                                &state.NewVarKeyTypeName, addComboW);
    if (EditorUtils::SuccessIconButton("Add##AddVar", "UI/AddIcon", TEVector2(64.0f, 0.0f)))
    {
        const TEString trimmed = state.NewVarName.Trim();
        if (!trimmed.IsEmpty())
        {
            DualViewVariable v;
            v.Name = trimmed;
            v.TypeName = state.NewVarTypeName.IsEmpty() ? "float" : state.NewVarTypeName;
            v.Value =
                DataPropertyValue::CreateDefaultForType(v.TypeName, state.NewVarContainer, state.NewVarKeyTypeName);

            bool replaced = false;
            for (size_t i = 0; i < state.Variables.Num(); ++i)
            {
                if (state.Variables[i].Name == v.Name)
                {
                    state.Variables[i] = v;
                    replaced = true;
                    break;
                }
            }
            if (!replaced)
                state.Variables.Add(v);

            AppendOutputLog(state, "[Var] Added " + v.Name + " (" + v.TypeName + ")");
            if (cfg.OnVariablesChangedFn)
                cfg.OnVariablesChangedFn(tab, state);
            if (state.ViewMode == EDualViewMode::Graph)
                state.GraphEditor.SetPalette(
                    TScriptNodePalette::BuildPalette(state.Variables, nullptr, state.ParentClassName));
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    int32 removeIdx = -1;
    for (size_t i = 0; i < state.Variables.Num(); ++i)
    {
        DualViewVariable &var = state.Variables[i];
        TimeGUI::PushID(static_cast<int32>(i) + 5000);

        TimeGUI::BeginRow(6.0f);
        TimeGUI::Spacer(TEVector2(8.0f, 18.0f));
        const TEVector4 notchRect = TimeGUI::GetItemRect();
        const TEColor typeCol = EditorUtils::GetTypeColor(var.TypeName);
        TimeGUI::GetDrawList().AddRectFilled(TEVector2(notchRect.x, notchRect.y + 3.0f),
                                             TEVector2(notchRect.x + 5.0f, notchRect.y + 18.0f), typeCol, 2.5f);
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip((var.Name + " (" + var.TypeName + ")").c_str());

        if (effectiveFilter.IsRestricted() &&
            (!isVarTypeAllowed(var.TypeName) || !effectiveFilter.AllowsContainer(var.Value.Container)))
        {
            TimeGUI::TextColored(TEColor(1.0f, 0.72f, 0.25f, 1.0f), "[!]");
            if (TimeGUI::IsItemHovered())
                TimeGUI::SetTooltip("Type '" + var.TypeName + "' is outside " + cfg.AssetType +
                                    "'s supported variable filter.");
        }

        bool changed = false;
        TEString editType = var.TypeName;
        TEContainerKind editContainer = var.Value.Container;
        TEString editKeyType = var.Value.GetKeyTypeName();
        const float varRowRem = TimeGUI::GetRemainingRowWidth();
        const float varComboW = Max(76.0f, varRowRem - 36.0f - (hasVarContainer ? 34.0f : 0.0f));
        if (EditorUtils::DrawTypePicker("VarType_" + TEString::FromInt(static_cast<int32>(i)), editType, &editContainer,
                                        effectiveFilter, &editKeyType, varComboW))
        {
            var.TypeName = editType;
            var.Value = DataPropertyValue::CreateDefaultForType(editType, editContainer, editKeyType);
            changed = true;
        }
        if (EditorUtils::DangerIconButton("##DelVar", "UI/DeleteIcon"))
            removeIdx = static_cast<int32>(i);
        TimeGUI::EndRow();

        if (EditorUtils::DrawPropertyValueEditor(var.Name, var.Value))
            changed = true;
        if (TimeGUI::TreeNode(("Metadata##VarMeta_" + TEString::FromInt(static_cast<int32>(i))).c_str(), false, false,
                              false))
        {
            TEArray<TEString> boolCandidates;
            for (size_t c = 0; c < state.Variables.Num(); ++c)
            {
                if (c != i && state.Variables[c].TypeName.Equals("Bool", ESearchCase::IgnoreCase))
                    boolCandidates.Add(state.Variables[c].Name);
            }
            TEPropertySpec tempSpec = var.RareSpec ? *var.RareSpec : TEPropertySpec{};
            if (tempSpec.Category.IsEmpty() && var.Category != "Default")
                tempSpec.Category = var.Category;
            if (EditorUtils::DrawPropertySpecEditor("VarSpec_" + TEString::FromInt(static_cast<int32>(i)), tempSpec,
                                                    var.Modifiers, &boolCandidates))
            {
                var.Category = tempSpec.Category.IsEmpty() ? TEString("Default") : tempSpec.Category;
                if (tempSpec.IsDefault())
                    var.RareSpec.Reset();
                else
                    var.EnsureSpec() = tempSpec;
                changed = true;
            }
            TimeGUI::TreePop();
        }

        if (changed)
        {
            if (cfg.OnVariablesChangedFn)
                cfg.OnVariablesChangedFn(tab, state);
            if (state.ViewMode == EDualViewMode::Graph)
                state.GraphEditor.SetPalette(
                    TScriptNodePalette::BuildPalette(state.Variables, nullptr, state.ParentClassName));
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }

        TimeGUI::PopID();
    }

    if (removeIdx >= 0)
    {
        AppendOutputLog(state, "[Var] Removed " + state.Variables[removeIdx].Name);
        state.Variables.RemoveAt(static_cast<size_t>(removeIdx));
        if (cfg.OnVariablesChangedFn)
            cfg.OnVariablesChangedFn(tab, state);
        if (state.ViewMode == EDualViewMode::Graph)
            state.GraphEditor.SetPalette(
                TScriptNodePalette::BuildPalette(state.Variables, nullptr, state.ParentClassName));
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    if (state.Variables.IsEmpty())
        TimeGUI::TextMuted("No variables yet.");

    // Scoped Local Variables for active FunctionEntry in Graph View
    if (state.ViewMode == EDualViewMode::Graph)
    {
        const uint64 activeFnId = state.GraphEditor.FindOwningFunctionNodeId(state.GraphEditor.GetSelectedNodeId());
        if (GraphNode *activeFn = (activeFnId != 0) ? state.GraphEditor.FindNode(activeFnId) : nullptr)
        {
            if (activeFn->Role == EGraphNodeRole::FunctionEntry)
            {
                TimeGUI::Separator();
                TimeGUI::TextColored(GetHeaderColorForRole(EGraphNodeRole::FunctionEntry),
                                     "Local Variables (" + activeFn->SymbolName + ")");
                static TEString s_NewLocalName;
                static int32 s_NewLocalTypeIdx = 0;
                static const TEArray<TEString> kLocalTypes = {"float", "int", "bool", "string", "vec2"};
                TimeGUI::InputText("##NewLocalVarName", s_NewLocalName, "Local variable name...");
                TimeGUI::BeginRow(6.0f);
                TimeGUI::Combo("##NewLocalVarType", &s_NewLocalTypeIdx, kLocalTypes, UIDimension::Px(96.0f));
                if (EditorUtils::SuccessIconButton("Add##AddLocalVar", "UI/AddIcon", TEVector2(64.0f, 0.0f)))
                {
                    TEString trimmed = s_NewLocalName.Trim();
                    if (!trimmed.IsEmpty())
                    {
                        state.GraphEditor.PushUndoSnapshot();
                        GraphLocalVar lv;
                        lv.Name = trimmed;
                        lv.TypeName = kLocalTypes[static_cast<size_t>(s_NewLocalTypeIdx)];
                        lv.DefaultValue =
                            (lv.TypeName == "bool") ? "false" : ((lv.TypeName == "string") ? "\"\"" : "0");
                        activeFn->LocalVariables.Add(lv);
                        s_NewLocalName = "";
                        state.GraphEditor.SetPalette(TScriptNodePalette::BuildPalette(
                            state.Variables, nullptr, state.ParentClassName, &activeFn->LocalVariables));
                        state.GraphDirty = true;
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                TimeGUI::EndRow();

                int32 rmLocal = -1;
                for (size_t li = 0; li < activeFn->LocalVariables.Num(); ++li)
                {
                    GraphLocalVar &lv = activeFn->LocalVariables[li];
                    TimeGUI::PushID(7500 + static_cast<int32>(li));
                    TimeGUI::BeginRow(4.0f);
                    TimeGUI::Text(lv.Name + " : " + lv.TypeName);
                    if (TimeGUI::InputText("##LocalDef", lv.DefaultValue, UIDimension::Px(72.0f)))
                    {
                        state.GraphDirty = true;
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                    if (EditorUtils::DangerIconButton("##DelLocalVar", "UI/DeleteIcon"))
                        rmLocal = static_cast<int32>(li);
                    TimeGUI::EndRow();
                    TimeGUI::PopID();
                }
                if (rmLocal >= 0)
                {
                    state.GraphEditor.PushUndoSnapshot();
                    activeFn->LocalVariables.RemoveAt(static_cast<size_t>(rmLocal));
                    state.GraphEditor.SetPalette(TScriptNodePalette::BuildPalette(
                        state.Variables, nullptr, state.ParentClassName, &activeFn->LocalVariables));
                    state.GraphDirty = true;
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
            }
        }
    }
}

static bool DrawAtlasIconBtn(const TEString &id, const TEString &iconKey, const TEString &tooltip,
                             const TEVector2 &btnSize = TEVector2(20.0f, 20.0f), uint32_t tint = 0xFFDCE4F0)
{
    const bool clicked = TimeGUI::InvisibleButton(id, btnSize);
    const bool hovered = TimeGUI::IsItemHovered();
    const UIRect r = TimeGUI::GetItemRect();
    TimeGUIDrawList dl = TimeGUI::GetDrawList();
    if (hovered)
        dl.AddRectFilled({r.X, r.Y}, {r.X + r.W, r.Y + r.H}, TEColor(1.0f, 1.0f, 1.0f, 0.10f), 4.0f);
    const float32 pad = 3.0f;
    UIIconAtlas::Get().DrawIcon(dl, iconKey, {r.X + pad, r.Y + pad}, {r.X + r.W - pad, r.Y + r.H - pad},
                                hovered ? 0xFFFFFFFF : tint);
    if (hovered && !tooltip.IsEmpty())
        TimeGUI::SetTooltip(tooltip);
    return clicked;
}

static void DrawNestedECSTreeNode(AssetEditorTabComponent &tab, DualViewTabState &state, const DualViewTraitConfig &cfg,
                                  AssetComponentContainer &container, EntityManager &em, EntityID nodeId, int32 depth,
                                  EntityID &pendingDeleteId, EntityID &pendingDuplicateId, EntityID &pendingMoveId,
                                  int32 &pendingMoveDelta, EntityID &pendingAddChildParentId,
                                  EntityID &pendingReparentSrc, EntityID &pendingReparentDst)
{
    AssetNodeEntry *node = container.FindNode(nodeId);
    if (!node)
        return;

    TEArray<EntityID> children;
    const auto &allNodes = container.GetNodes();
    for (size_t i = 0; i < allNodes.Num(); ++i)
    {
        if (allNodes[i].ParentID == nodeId)
            children.Add(allNodes[i].ID);
    }

    const bool hasChildren = !children.IsEmpty();
    const bool isRoot = (nodeId == container.GetRootID());
    const bool isCollapsed = state.CollapsedECSNodes.Contains(nodeId);
    const bool isSelected = (state.SelectedNodeID == nodeId && state.SelectedComponentClass.IsEmpty());

    TimeGUI::PushID(static_cast<int32>(nodeId) + 30000);
    TimeGUI::BeginRow(3.0f, 22.0f, UIAlign::Center);

    if (depth > 0)
    {
        const float32 indentW = static_cast<float32>(depth) * 14.0f;
        TimeGUI::InvisibleButton("##Indent", TEVector2(indentW, 22.0f));
        const UIRect ir = TimeGUI::GetItemRect();
        TimeGUIDrawList dl = TimeGUI::GetDrawList();
        for (int32 lvl = 0; lvl < depth; ++lvl)
        {
            const float32 gx = ir.X + static_cast<float32>(lvl) * 14.0f + 7.0f;
            dl.AddLine({gx, ir.Y}, {gx, ir.Y + ir.H}, TEColor(0.32f, 0.38f, 0.48f, 0.45f), 1.0f);
        }
    }

    if (hasChildren)
    {
        if (DrawAtlasIconBtn("##Disclose", isCollapsed ? "UI/RightArrowIcon" : "UI/DownArrowIcon",
                             isCollapsed ? "Expand" : "Collapse", TEVector2(18.0f, 18.0f), 0xFFB8C6DA))
        {
            if (isCollapsed)
                state.CollapsedECSNodes.Remove(nodeId);
            else
                state.CollapsedECSNodes.Add(nodeId);
        }
    }
    else
    {
        TimeGUI::Spacer(TEVector2(18.0f, 18.0f));
    }

    if (state.RenamingNodeID == nodeId)
    {
        TimeGUI::InputText("##RenameNode", state.RenameNodeBuffer, UIDimension::Grow());
        if (TimeGUI::IsItemDeactivatedAfterEdit() || TimeGUI::WasKeyPressedThisFrame(257 /*Enter*/))
        {
            const TEString clean = state.RenameNodeBuffer.Trim();
            if (!clean.IsEmpty())
            {
                node->Name = clean;
                if (auto *tag = em.GetComponent<TagComponent>(nodeId))
                    tag->Tag = clean;
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
            state.RenamingNodeID = 0;
        }
    }
    else
    {
        const TEString label = node->Name.IsEmpty() ? TEString("Node") : node->Name;
        if (TimeGUI::Selectable(label.c_str(), isSelected, TEVector2(0.0f, 20.0f)))
        {
            state.SelectedNodeID = nodeId;
            state.SelectedComponentClass = "";
        }
        if (TimeGUI::IsItemHovered() && TimeGUI::IsMouseDoubleClicked(0) && !isRoot)
        {
            state.RenamingNodeID = nodeId;
            state.RenameNodeBuffer = node->Name;
        }

        if (!isRoot && TimeGUI::BeginDragDropSource())
        {
            TimeGUI::SetDragDropPayload("TE_ECS_NODE", &nodeId, sizeof(EntityID));
            TimeGUI::Text(label);
            TimeGUI::EndDragDropSource();
        }
        if (TimeGUI::BeginDragDropTarget())
        {
            const UIDragDropPayload payload = TimeGUI::AcceptDragDropPayload("TE_ECS_NODE");
            if (payload.Active && payload.Data && payload.DataSize == sizeof(EntityID))
            {
                const EntityID dragged = *static_cast<const EntityID *>(payload.Data);
                if (dragged != 0 && dragged != nodeId)
                {
                    pendingReparentSrc = dragged;
                    pendingReparentDst = nodeId;
                }
            }
            TimeGUI::EndDragDropTarget();
        }

        if (TimeGUI::BeginPopupContextItem("##NodeCtx"))
        {
            if (cfg.OnDrawAddNodeMenuFn && TimeGUI::BeginMenu("Add Child"))
            {
                cfg.OnDrawAddNodeMenuFn(tab, state, nodeId);
                TimeGUI::EndMenu();
            }
            if (!isRoot && TimeGUI::MenuItem("Rename"))
            {
                state.RenamingNodeID = nodeId;
                state.RenameNodeBuffer = node->Name;
            }
            if (!isRoot && TimeGUI::MenuItem("Duplicate"))
                pendingDuplicateId = nodeId;
            if (!isRoot && TimeGUI::MenuItem("Move Up"))
            {
                pendingMoveId = nodeId;
                pendingMoveDelta = -1;
            }
            if (!isRoot && TimeGUI::MenuItem("Move Down"))
            {
                pendingMoveId = nodeId;
                pendingMoveDelta = 1;
            }
            if (!isRoot && TimeGUI::MenuItem("Delete"))
                pendingDeleteId = nodeId;
            TimeGUI::EndPopup();
        }
    }

    TimeGUI::FlexSpacer();
    if (cfg.OnDrawAddNodeMenuFn)
    {
        if (DrawAtlasIconBtn("##AddChild", "UI/AddIcon", "Add Child Widget", TEVector2(18.0f, 18.0f), 0xFF7BE8A6))
            pendingAddChildParentId = nodeId;
    }
    if (DrawAtlasIconBtn("##VisToggle", node->Visible ? "UI/EyeOpenIcon" : "UI/EyeClosedIcon",
                         node->Visible ? "Hide Node" : "Show Node", TEVector2(18.0f, 18.0f),
                         node->Visible ? 0xFFDCE4F0 : 0xFF707B8E))
    {
        node->Visible = !node->Visible;
        if (auto *rcRaw = em.GetComponentRaw(nodeId, ComponentRegistry::Get().GetMetadata("HUDRectComponent")
                                                         ? ComponentRegistry::Get().GetMetadata("HUDRectComponent")->ID
                                                         : NullComponentID))
        {
            // Toggle Visible property via reflection so DualViewTrait stays decoupled from HUD components
            const ComponentMetadata *rm = ComponentRegistry::Get().GetMetadata("HUDRectComponent");
            for (size_t pi = 0; rm && pi < rm->Properties.Num(); ++pi)
            {
                if (rm->Properties[pi].Name == "Visible" && rm->Properties[pi].DeserializeFunc)
                {
                    rm->Properties[pi].DeserializeFunc(rcRaw, node->Visible ? "true" : "false");
                    break;
                }
            }
        }
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    if (!isRoot)
    {
        if (DrawAtlasIconBtn("##DelNode", "UI/DeleteIcon", "Delete Node", TEVector2(18.0f, 18.0f), 0xFFFF8888))
            pendingDeleteId = nodeId;
    }
    else
    {
        TimeGUI::Spacer(TEVector2(18.0f, 18.0f));
    }
    TimeGUI::EndRow();

    // Show allowed attached components beneath the selected node so designers can inspect/remove them cleanly
    if (state.SelectedNodeID == nodeId)
    {
        TEArray<ComponentID> compIDs;
        em.GetAllComponentIDs(nodeId, compIDs);
        auto &registry = ComponentRegistry::Get();
        ComponentID pendingRemoveComp = NullComponentID;
        TEString pendingRemoveCompName;
        for (size_t ci = 0; ci < compIDs.Num(); ++ci)
        {
            const ComponentID cid = compIDs[ci];
            const ComponentMetadata *meta = registry.GetMetadataByID(cid);
            if (!meta || meta->IsInternal)
                continue;
            if (cfg.IsComponentAllowedInHierarchyFn && !cfg.IsComponentAllowedInHierarchyFn(*meta))
                continue;
            const TEString compLabel = meta->DisplayName.IsEmpty() ? meta->ClassName : meta->DisplayName;
            const bool compSel = (state.SelectedComponentClass == meta->ClassName);

            TimeGUI::PushID(static_cast<int32>(ci) + 45000);
            TimeGUI::BeginRow(4.0f, 19.0f, UIAlign::Center);
            TimeGUI::Spacer(TEVector2(static_cast<float32>(depth + 1) * 14.0f + 16.0f, 19.0f));
            if (TimeGUI::Selectable(compLabel.c_str(), compSel, TEVector2(0.0f, 18.0f)))
            {
                state.SelectedNodeID = nodeId;
                state.SelectedComponentClass = meta->ClassName;
            }
            TimeGUI::FlexSpacer();
            if (DrawAtlasIconBtn("##RmNodeComp", "UI/DeleteIcon", "Remove Component", TEVector2(16.0f, 16.0f),
                                 0xFFCC7777))
            {
                pendingRemoveComp = cid;
                pendingRemoveCompName = meta->ClassName;
            }
            TimeGUI::EndRow();
            TimeGUI::PopID();
        }
        if (pendingRemoveComp != NullComponentID)
        {
            em.RemoveComponentByID(nodeId, pendingRemoveComp);
            if (state.SelectedComponentClass == pendingRemoveCompName)
                state.SelectedComponentClass = "";
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    if (hasChildren && !isCollapsed)
    {
        for (size_t i = 0; i < children.Num(); ++i)
        {
            DrawNestedECSTreeNode(tab, state, cfg, container, em, children[i], depth + 1, pendingDeleteId,
                                  pendingDuplicateId, pendingMoveId, pendingMoveDelta, pendingAddChildParentId,
                                  pendingReparentSrc, pendingReparentDst);
        }
    }

    TimeGUI::PopID();
}

void DualViewTrait::DrawECSHierarchy(AssetEditorTabComponent &tab, DualViewTabState &state,
                                     const DualViewTraitConfig &cfg)
{
    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text(cfg.AllowNestedECSNodes ? "Hierarchy" : "ECS Hierarchy");
    if (cfg.AllowNestedECSNodes && cfg.OnDrawAddNodeMenuFn)
    {
        if (EditorUtils::SuccessIconButton("Widget##AddWidgetNode", "UI/AddIcon"))
            TimeGUI::OpenPopup("##AddWidgetPalettePopup");
    }
    if (EditorUtils::PrimaryIconButton("Comp##AddECSComp", "UI/AddIcon"))
        TimeGUI::OpenPopup("##AddECSComponentPopup");
    TimeGUI::EndRow();

    if (cfg.AllowNestedECSNodes && cfg.OnDrawAddNodeMenuFn)
    {
        if (TimeGUI::BeginPopup("##AddWidgetPalettePopup"))
        {
            AssetComponentContainer *container =
                cfg.GetAssetComponentContainerFn ? cfg.GetAssetComponentContainerFn(tab) : nullptr;
            const EntityID targetParent =
                (state.SelectedNodeID != 0 && container && container->FindNode(state.SelectedNodeID))
                    ? state.SelectedNodeID
                    : (container ? container->GetRootID() : 0);
            cfg.OnDrawAddNodeMenuFn(tab, state, targetParent);
            TimeGUI::EndPopup();
        }
    }

    if (TimeGUI::BeginPopup("##AddECSComponentPopup"))
    {
        TimeGUI::InputText("##CompFilter", state.ComponentSearchFilter, "Search all components...");
        TimeGUI::Separator();

        TimeGUI::BeginPanel("##AddECSCompList", TEVector2(240.0f, 260.0f), false);
        EntityManager *addEm = nullptr;
        EntityID addRootId = 0;
        if (ResolveTargetEntity(tab, state, cfg, addEm, addRootId))
        {
            const auto &components = ComponentRegistry::Get().GetComponents();
            TEArray<const ComponentMetadata *> sortedComps;
            for (const auto &pair : components)
            {
                const ComponentMetadata &meta = pair.second;
                if (meta.IsInternal || !meta.Factory)
                    continue;
                if (!state.ComponentSearchFilter.IsEmpty() &&
                    meta.DisplayName.ToLower().Find(state.ComponentSearchFilter.ToLower()) == -1 &&
                    meta.ClassName.ToLower().Find(state.ComponentSearchFilter.ToLower()) == -1)
                    continue;
                if (cfg.IsComponentAllowedInHierarchyFn && !cfg.IsComponentAllowedInHierarchyFn(meta))
                    continue;
                sortedComps.Add(&meta);
            }
            sortedComps.Sort(
                [](const ComponentMetadata *a, const ComponentMetadata *b)
                {
                    const TEString la = a->DisplayName.IsEmpty() ? a->ClassName : a->DisplayName;
                    const TEString lb = b->DisplayName.IsEmpty() ? b->ClassName : b->DisplayName;
                    return la < lb;
                });

            for (size_t i = 0; i < sortedComps.Num(); ++i)
            {
                const ComponentMetadata *meta = sortedComps[i];
                const TEString label = meta->DisplayName.IsEmpty() ? meta->ClassName : meta->DisplayName;
                if (TimeGUI::Selectable(label.c_str()))
                {
                    meta->Factory(addEm, addRootId);
                    state.SelectedComponentClass = meta->ClassName;
                    AppendOutputLog(state, "[ECS] Added component: " + label);
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    SyncCodeEditorReflection(tab, state, cfg);
                    ValidateCodeEditor(tab, state, state.CodeEditor.GetText(), cfg);
                    TimeGUI::CloseCurrentPopup();
                }
            }
            if (sortedComps.IsEmpty())
                TimeGUI::TextMuted("No matching components.");
        }
        TimeGUI::EndPanel();
        TimeGUI::EndPopup();
    }

    TimeGUI::Separator();

    if (cfg.AllowNestedECSNodes && cfg.GetAssetComponentContainerFn)
    {
        if (AssetComponentContainer *container = cfg.GetAssetComponentContainerFn(tab))
        {
            container->EnsureInitialized("Root");
            EntityManager *em = container->GetEntityManager();
            if (em && container->GetRootID() != 0)
            {
                if (state.SelectedNodeID == 0 || !container->FindNode(state.SelectedNodeID))
                    state.SelectedNodeID = container->GetRootID();

                EntityID pendingDeleteId = 0;
                EntityID pendingDuplicateId = 0;
                EntityID pendingMoveId = 0;
                int32 pendingMoveDelta = 0;
                EntityID pendingAddChildParentId = 0;
                EntityID pendingReparentSrc = 0;
                EntityID pendingReparentDst = 0;

                DrawNestedECSTreeNode(tab, state, cfg, *container, *em, container->GetRootID(), 0, pendingDeleteId,
                                      pendingDuplicateId, pendingMoveId, pendingMoveDelta, pendingAddChildParentId,
                                      pendingReparentSrc, pendingReparentDst);

                if (pendingAddChildParentId != 0)
                {
                    state.SelectedNodeID = pendingAddChildParentId;
                    TimeGUI::OpenPopup("##AddWidgetPalettePopup");
                }
                if (pendingReparentSrc != 0 && pendingReparentDst != 0 &&
                    container->ReparentNode(pendingReparentSrc, pendingReparentDst))
                {
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
                if (pendingDuplicateId != 0)
                {
                    const EntityID dupId = container->DuplicateNode(pendingDuplicateId);
                    if (dupId != 0)
                    {
                        state.SelectedNodeID = dupId;
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                if (pendingMoveId != 0 && container->MoveNodeOrder(pendingMoveId, pendingMoveDelta))
                {
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
                if (pendingDeleteId != 0 && container->DeleteNode(pendingDeleteId))
                {
                    if (state.SelectedNodeID == pendingDeleteId || !container->FindNode(state.SelectedNodeID))
                    {
                        state.SelectedNodeID = container->GetRootID();
                        state.SelectedComponentClass = "";
                    }
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
                return;
            }
        }
    }

    EntityManager *treeEm = nullptr;
    EntityID treeRootId = 0;
    if (!ResolveTargetEntity(tab, state, cfg, treeEm, treeRootId))
    {
        TimeGUI::TextMuted("No preview entity.");
        return;
    }

    const bool rootOpen = TimeGUI::TreeNode("Root", true, state.SelectedComponentClass.IsEmpty(), false);
    if (TimeGUI::IsItemClicked())
        state.SelectedComponentClass = "";
    if (rootOpen)
    {
        TEArray<ComponentID> compIDs;
        treeEm->GetAllComponentIDs(treeRootId, compIDs);
        int32 visibleCount = 0;
        ComponentID pendingRemoveID = NullComponentID;
        TEString pendingRemoveName;
        auto &registry = ComponentRegistry::Get();

        if (TimeGUI::BeginTable("##ECSCompTable", 3))
        {
            TimeGUI::TableSetupColumn("Component", 0.72f);
            TimeGUI::TableSetupColumn("Vis", 0.14f);
            TimeGUI::TableSetupColumn("Del", 0.14f);

            for (size_t i = 0; i < compIDs.Num(); ++i)
            {
                const ComponentID cid = compIDs[i];
                const ComponentMetadata *meta = registry.GetMetadataByID(cid);
                if (meta && meta->IsInternal)
                    continue;
                if (meta && cfg.IsComponentAllowedInHierarchyFn && !cfg.IsComponentAllowedInHierarchyFn(*meta))
                    continue;
                const TEString clsName = meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(cid));
                if (clsName.IsEmpty())
                    continue;
                ++visibleCount;

                bool isInherited = false;
                for (size_t h = 0; h < state.InheritedComponents.Num(); ++h)
                {
                    if (state.InheritedComponents[h] == clsName)
                    {
                        isInherited = true;
                        break;
                    }
                }

                const bool isHidden = state.HiddenComponents.Test(cid);
                TEString displayName = (meta && !meta->DisplayName.IsEmpty()) ? meta->DisplayName : clsName;
                if (isInherited)
                    displayName += " (Inherited)";
                const bool isSelected = (state.SelectedComponentClass == clsName);

                TimeGUI::TableNextRow();
                TimeGUI::PushID(static_cast<int32>(i) + 7000);

                TimeGUI::TableNextColumn();
                if (TimeGUI::Selectable(displayName.c_str(), isSelected))
                    state.SelectedComponentClass = clsName;

                if (TimeGUI::BeginPopupContextItem("##ECSCompCtx"))
                {
                    if (TimeGUI::MenuItem(isHidden ? "Show in Preview" : "Hide in Preview"))
                    {
                        if (isHidden)
                            state.HiddenComponents.Reset(cid);
                        else
                            state.HiddenComponents.Set(cid);
                    }
                    if (!isInherited && TimeGUI::MenuItem("Remove Component"))
                    {
                        pendingRemoveID = cid;
                        pendingRemoveName = clsName;
                    }
                    TimeGUI::EndPopup();
                }

                TimeGUI::TableNextColumn();
                if (DrawAtlasIconBtn("##Vis", isHidden ? "UI/EyeClosedIcon" : "UI/EyeOpenIcon",
                                     isHidden ? "Hidden in Preview (click to show)"
                                              : "Visible in Preview (click to hide)",
                                     TEVector2(20.0f, 20.0f), isHidden ? 0xFF707B8E : 0xFFDCE4F0))
                {
                    if (isHidden)
                        state.HiddenComponents.Reset(cid);
                    else
                        state.HiddenComponents.Set(cid);
                }

                TimeGUI::TableNextColumn();
                if (!isInherited)
                {
                    if (EditorUtils::DangerIconButton("##RmComp", "UI/DeleteIcon"))
                    {
                        pendingRemoveID = cid;
                        pendingRemoveName = clsName;
                    }
                    if (TimeGUI::IsItemHovered())
                        TimeGUI::SetTooltip("Remove Component");
                }

                TimeGUI::PopID();
            }

            TimeGUI::EndTable();
        }

        if (pendingRemoveID != NullComponentID)
        {
            treeEm->RemoveComponentByID(treeRootId, pendingRemoveID);
            state.HiddenComponents.Reset(pendingRemoveID);
            if (state.SelectedComponentClass == pendingRemoveName)
                state.SelectedComponentClass = "";
            AppendOutputLog(state, "[ECS] Removed component: " + pendingRemoveName);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            SyncCodeEditorReflection(tab, state, cfg);
            ValidateCodeEditor(tab, state, state.CodeEditor.GetText(), cfg);
        }

        if (visibleCount == 0)
            TimeGUI::TextMuted("Root only (no components)");
        TimeGUI::TreePop();
    }
}

void DualViewTrait::DrawSelectedComponentInspector(AssetEditorTabComponent &tab, DualViewTabState &state,
                                                   const DualViewTraitConfig &cfg)
{
    if (state.SelectedComponentClass.IsEmpty())
        return;

    EntityManager *em = nullptr;
    EntityID rootId = 0;
    if (!ResolveTargetEntity(tab, state, cfg, em, rootId))
        return;

    const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadata(state.SelectedComponentClass);
    if (!meta || meta->ID == NullComponentID)
        return;
    void *target = em->GetComponentRaw(rootId, meta->ID);
    if (!target)
        return;

    TimeGUI::Separator();
    const TEString title = meta->DisplayName.IsEmpty() ? meta->ClassName : meta->DisplayName;
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), title);
    TimeGUI::Separator();

    if (meta->Properties.IsEmpty())
    {
        TimeGUI::TextMuted("No editable properties.");
        return;
    }

    for (size_t i = 0; i < meta->Properties.Num(); ++i)
    {
        const PropertyMetadata &prop = meta->Properties[i];
        if (prop.Condition && !prop.Condition(target))
            continue;
        if (prop.DrawFunc && prop.DrawFunc(target, prop.DisplayName.IsEmpty() ? prop.Name : prop.DisplayName))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void DualViewTrait::SyncCodeEditorReflection(AssetEditorTabComponent &tab, DualViewTabState &state,
                                             const DualViewTraitConfig &cfg)
{
    TEArray<CodeCompletionItem> items;
    TESet<TEString> seenLabels;

    auto addItem =
        [&](const TEString &label, const TEString &insertText, const TEString &detail, ECodeCompletionKind kind)
    {
        if (label.IsEmpty() || seenLabels.Contains(label))
            return;
        seenLabels.Add(label);
        CodeCompletionItem item;
        item.Label = label;
        item.InsertText = insertText.IsEmpty() ? label : insertText;
        item.Detail = detail;
        item.Kind = kind;
        items.Add(item);
    };

    EntityManager *em = nullptr;
    EntityID rootId = 0;
    if (ResolveTargetEntity(tab, state, cfg, em, rootId))
    {
        TEArray<ComponentID> compIDs;
        em->GetAllComponentIDs(rootId, compIDs);
        auto &registry = ComponentRegistry::Get();
        for (size_t i = 0; i < compIDs.Num(); ++i)
        {
            const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[i]);
            const TEString clsName =
                meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(compIDs[i]));
            if (clsName.IsEmpty())
                continue;
            addItem(clsName, clsName, "Attached ECS Component", ECodeCompletionKind::Type);

            const TEClass *cls = TEReflectionRegistry::Get().FindClass(clsName);
            while (cls)
            {
                addItem(cls->GetName(), cls->GetName(), "ECS Component Class", ECodeCompletionKind::Type);
                for (const auto &prop : cls->GetProperties())
                    addItem(prop.GetName(), prop.GetName(),
                            cls->GetName() + "." + prop.GetName() + " : " + prop.GetTypeName(),
                            ECodeCompletionKind::Property);
                for (const auto &fn : cls->GetMethods())
                    addItem(fn.Name, fn.Name + "()", cls->GetName() + "::" + fn.Name + "()",
                            ECodeCompletionKind::Function);
                const TEString parentName = cls->GetParentName();
                cls = parentName.IsEmpty() ? nullptr : TEReflectionRegistry::Get().FindClass(parentName);
            }
        }
    }

    const auto &allMeta = ComponentRegistry::Get().GetComponents();
    for (const auto &pair : allMeta)
    {
        const ComponentMetadata &meta = pair.second;
        if (meta.IsInternal)
            continue;
        addItem(meta.ClassName, meta.ClassName, meta.DisplayName.IsEmpty() ? "ECS Component" : meta.DisplayName,
                ECodeCompletionKind::Type);
    }

    state.CodeEditor.SetExtraCompletions(items);
}

void DualViewTrait::ValidateCodeEditor(AssetEditorTabComponent &tab, DualViewTabState &state, const TEString &src,
                                       const DualViewTraitConfig &cfg)
{
    const TETimePoint startTime = TETimePoint::Now();
    TEArray<CodeDiagnostic> diags =
        TScriptAutoComplete::ValidateTScript(src, cfg.AllowClassDeclInCode, cfg.AllowTopLevelVarInCode);

    TESet<TEString> attachedClasses;
    EntityManager *em = nullptr;
    EntityID rootId = 0;
    if (ResolveTargetEntity(tab, state, cfg, em, rootId))
    {
        TEArray<ComponentID> compIDs;
        em->GetAllComponentIDs(rootId, compIDs);
        auto &registry = ComponentRegistry::Get();
        for (size_t i = 0; i < compIDs.Num(); ++i)
        {
            const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[i]);
            const TEString clsName =
                meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(compIDs[i]));
            if (clsName.IsEmpty())
                continue;
            attachedClasses.Add(clsName);
            const TEClass *cls = TEReflectionRegistry::Get().FindClass(clsName);
            while (cls)
            {
                attachedClasses.Add(cls->GetName());
                const TEString parentName = cls->GetParentName();
                cls = parentName.IsEmpty() ? nullptr : TEReflectionRegistry::Get().FindClass(parentName);
            }
        }
    }

    const auto &allMeta = ComponentRegistry::Get().GetComponents();
    if (!allMeta.IsEmpty() && cfg.UsesECSTree)
    {
        const TEArray<TEString> lines = src.Split('\n');
        for (size_t li = 0; li < lines.Num(); ++li)
        {
            const TEString &line = lines[li];
            const int32 commentPos = line.Find("//");
            const TEString codePart = (commentPos != -1) ? line.Substr(0, commentPos) : line;

            size_t pos = 0;
            while (pos < codePart.Length())
            {
                const char c = codePart[pos];
                const bool isIdentStart = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
                if (!isIdentStart)
                {
                    ++pos;
                    continue;
                }
                const size_t start = pos;
                while (pos < codePart.Length())
                {
                    const char ch = codePart[pos];
                    const bool isIdent =
                        (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_';
                    if (!isIdent)
                        break;
                    ++pos;
                }
                const TEString token = codePart.Substr(start, pos - start);
                if (allMeta.Contains(token) && !attachedClasses.Contains(token))
                {
                    CodeDiagnostic d;
                    d.Line = TECast<int>(li) + 1;
                    d.Column = TECast<int>(start) + 1;
                    d.Length = TECast<int>(token.Length());
                    d.IsWarning = true;
                    d.Message = "Component '" + token + "' is not attached to this asset's ECS Hierarchy.";
                    d.Suggestion =
                        "Attach " + token + " in ECS Hierarchy or guard with has_component(\"" + token + "\").";
                    diags.Add(d);
                }
            }
        }
    }

    ComputeDiagnosticCounts(diags, state.LastErrorCount, state.LastWarningCount);
    state.LastValidateMs = (TETimePoint::Now() - startTime).AsMillisecondsF();
    state.CodeEditor.SetDiagnostics(diags);
}

void DualViewTrait::DrawClassDefaults(AssetEditorTabComponent &tab, DualViewTabState &state,
                                      const DualViewTraitConfig &cfg)
{
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Class Defaults");
    TimeGUI::Separator();

    struct ReflectedEntry
    {
        const TEProperty *Prop = nullptr;
        void *Instance = nullptr;
        TEString DisplayCategory;
    };

    TEArray<TEString> categoryOrder;
    TEMap<TEString, TEArray<ReflectedEntry>> grouped;

    auto collectClassProps = [&](const TEClass *cls, void *instance, const TEString &fallbackCategory)
    {
        if (!cls)
            return;
        const auto &props = cls->GetProperties();
        for (size_t i = 0; i < props.Num(); ++i)
        {
            const TEProperty &prop = props[i];
            if (instance && !prop.ShouldDisplay(instance))
                continue;

            const TEString rawCat = prop.GetCategory();
            TEString displayCat = rawCat;
            if (displayCat.IsEmpty())
                displayCat = fallbackCategory;
            else if (displayCat.StartsWith("Asset:"))
                displayCat = "Assets";

            if (!grouped.Contains(displayCat))
            {
                categoryOrder.Add(displayCat);
                grouped[displayCat] = TEArray<ReflectedEntry>();
            }
            ReflectedEntry entry;
            entry.Prop = &prop;
            entry.Instance = instance;
            entry.DisplayCategory = displayCat;
            grouped[displayCat].Add(entry);
        }
    };

    TEString className = cfg.ReflectedClassName;
    if (className.IsEmpty())
        className = state.ParentClassName;
    const TEClass *assetCls = className.IsEmpty() ? nullptr : TEReflectionRegistry::Get().FindClass(className);
    void *asset = cfg.GetClassDefaultsDataFn ? cfg.GetClassDefaultsDataFn(tab) : nullptr;
    collectClassProps(assetCls, asset, "General");

    if (cfg.GetAssetComponentContainerFn)
    {
        if (AssetComponentContainer *container = cfg.GetAssetComponentContainerFn(tab))
        {
            container->EnsureInitialized("Root");
            EntityManager *em = container->GetEntityManager();
            const EntityID rootId = container->GetRootID();
            if (em && rootId != 0)
            {
                TEArray<ComponentID> compIDs;
                em->GetAllComponentIDs(rootId, compIDs);
                auto &registry = ComponentRegistry::Get();
                for (size_t i = 0; i < compIDs.Num(); ++i)
                {
                    void *raw = em->GetComponentRaw(rootId, compIDs[i]);
                    if (!raw)
                        continue;
                    const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[i]);
                    const TEString clsName =
                        meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(compIDs[i]));
                    const TEClass *compCls = TEReflectionRegistry::Get().FindClass(clsName);
                    collectClassProps(compCls, raw, clsName);
                }
            }
        }
    }

    if (categoryOrder.IsEmpty())
    {
        TimeGUI::TextMuted("No reflected properties.");
        return;
    }

    int32 widgetIdCounter = 9000;
    for (size_t ci = 0; ci < categoryOrder.Num(); ++ci)
    {
        const TEString &catName = categoryOrder[ci];
        auto *entries = grouped.Find(catName);
        if (!entries || entries->IsEmpty())
            continue;

        if (TimeGUI::CollapsingHeader(catName, true))
        {
            for (size_t i = 0; i < entries->Num(); ++i)
            {
                const ReflectedEntry &entry = (*entries)[i];
                const TEProperty &prop = *entry.Prop;
                const TEString label = prop.GetDisplayName().IsEmpty() ? prop.GetName() : prop.GetDisplayName();

                if (entry.Instance)
                {
                    TimeGUI::PushID(widgetIdCounter++);
                    void *memberAddr =
                        reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(entry.Instance) + prop.GetOffset());
                    bool modified = false;

                    const uint32_t propDrawFlags = prop.IsReadOnly() ? TEPropertyDraw_ReadOnly : TEPropertyDraw_None;
                    TETypeId resolvedTypeId = prop.GetTypeId();
                    if (resolvedTypeId == TE_INVALID_TYPE_ID && !prop.GetTypeName().IsEmpty())
                        resolvedTypeId = TEReflectionRegistry::Get().FindTypeId(prop.GetTypeName());

                    if (prop.HasDrawFunc())
                    {
                        modified = prop.Draw(entry.Instance, label);
                    }
                    else if (prop.GetCategory().StartsWith("Asset:"))
                    {
                        modified = EditorUtils::DrawAssetPathPicker(label, *reinterpret_cast<TEString *>(memberAddr),
                                                                    prop.GetCategory().Mid(6));
                    }
                    else if (resolvedTypeId != TE_INVALID_TYPE_ID &&
                             TEPropertyDrawerRegistry::Get().DrawByTypeId(resolvedTypeId, memberAddr, label,
                                                                          prop.GetContainerKind(), prop.GetKeyTypeId(),
                                                                          propDrawFlags, prop.GetSize()))
                    {
                        modified = true;
                    }
                    else
                    {
                        DataPropertyValue val;
                        if (prop.ToDataValue(entry.Instance, val))
                        {
                            if (EditorUtils::DrawPropertyValueEditor(label, val))
                            {
                                prop.FromDataValue(entry.Instance, val);
                                modified = true;
                            }
                        }
                    }

                    if (modified)
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    TimeGUI::PopID();
                }
                else
                {
                    TimeGUI::BeginRow(6.0f);
                    TimeGUI::Text(label);
                    TimeGUI::TextMuted(TEString::Format("(%s)", prop.GetTypeName().c_str()));
                    TimeGUI::EndRow();
                }
            }
        }
    }
}

void DualViewTrait::DrawOutputLog(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    const auto &diags = state.CodeEditor.GetDiagnostics();
    uint32 totalErrors = 0;
    uint32 totalWarnings = 0;
    ComputeDiagnosticCounts(diags, totalErrors, totalWarnings);
    for (size_t i = 0; i < state.OutputLogs.Num(); ++i)
    {
        if (state.OutputLogs[i].Severity == EDualViewLogSeverity::Error)
            ++totalErrors;
        else if (state.OutputLogs[i].Severity == EDualViewLogSeverity::Warning)
            ++totalWarnings;
    }

    auto drawFilterPill = [&](const TEString &label, EDualViewLogFilter filter)
    {
        const bool active = (state.LogFilter == filter);
        const bool clicked = active ? EditorUtils::PrimaryButton(label, TEVector2(0.0f, 22.0f))
                                    : TimeGUI::Button(label, TEVector2(0.0f, 22.0f));
        if (clicked)
            state.LogFilter = filter;
    };

    TimeGUI::BeginRow(4.0f, 0.0f, UIAlign::Center, UIRowFlags::Wrap);
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Output Log");
    drawFilterPill("All##LogF", EDualViewLogFilter::All);
    drawFilterPill(TEString::Format("Errors (%u)##LogF", totalErrors), EDualViewLogFilter::Errors);
    drawFilterPill(TEString::Format("Warnings (%u)##LogF", totalWarnings), EDualViewLogFilter::Warnings);
    drawFilterPill("Log##LogF", EDualViewLogFilter::Log);
    if (TimeGUI::Button("Clear##OutLog", TEVector2(0.0f, 22.0f)))
        state.OutputLogs.Clear();
    TimeGUI::Checkbox("Auto-scroll##OutLog", &state.AutoScrollLog);
    TimeGUI::EndRow();
    TimeGUI::Separator();

    const TEString scrollId = "##DualViewLogScroll_" + tab.AssetPath;
    if (TimeGUI::BeginScrollView(scrollId, UIDimension::Grow(), UIDimension::Grow(), &state.LogScrollY))
    {
        uint32 shownCount = 0;
        for (size_t i = 0; i < diags.Num(); ++i)
        {
            const auto &d = diags[i];
            const EDualViewLogSeverity sev = d.IsWarning ? EDualViewLogSeverity::Warning : EDualViewLogSeverity::Error;
            if (!MatchesLogFilter(state.LogFilter, sev, true))
                continue;

            ++shownCount;
            const TEColor col = d.IsWarning ? TEColor(1.0f, 0.82f, 0.25f, 1.0f) : TEColor(1.0f, 0.35f, 0.35f, 1.0f);
            TimeGUI::PushID(static_cast<int32>(i));
            TimeGUI::BeginRow(6.0f, 0.0f, UIAlign::Center, UIRowFlags::Shrink);
            const TEString locBtn = TEString::Format("[%d:%d]##JumpDiag", d.Line, d.Column);
            if (TimeGUI::Button(locBtn, TEVector2(0.0f, 20.0f)))
            {
                state.ViewMode = EDualViewMode::Code;
                state.CodeEditor.JumpToLine(d.Line, d.Column);
            }
            TEString msg = (d.IsWarning ? "[Warn] " : "[Error] ") + d.Message;
            if (!d.Suggestion.IsEmpty())
                msg += " — " + d.Suggestion;
            TimeGUI::TextColored(col, msg);
            TimeGUI::EndRow();
            TimeGUI::PopID();
        }

        for (size_t i = 0; i < state.OutputLogs.Num(); ++i)
        {
            const DualViewLogEntry &entry = state.OutputLogs[i];
            if (!MatchesLogFilter(state.LogFilter, entry.Severity, false))
                continue;

            ++shownCount;
            TEColor msgCol(0.76f, 0.79f, 0.84f, 1.0f);
            if (entry.Severity == EDualViewLogSeverity::Error)
                msgCol = TEColor(1.0f, 0.38f, 0.38f, 1.0f);
            else if (entry.Severity == EDualViewLogSeverity::Warning)
                msgCol = TEColor(1.0f, 0.82f, 0.28f, 1.0f);

            TimeGUI::PushID(10000 + static_cast<int32>(i));
            TimeGUI::BeginRow(6.0f, 0.0f, UIAlign::Center, UIRowFlags::Shrink);
            if (!entry.Timestamp.IsEmpty())
                TimeGUI::TextMuted("[" + entry.Timestamp + "]");
            if (!entry.Source.IsEmpty())
                TimeGUI::TextColored(TEColor(0.35f, 0.78f, 1.0f, 1.0f), "[" + entry.Source + "]");
            if (entry.Line > 0)
            {
                const int32 col = entry.Column > 0 ? entry.Column : 1;
                const TEString locBtn = TEString::Format("[%d:%d]##JumpLog", entry.Line, col);
                if (TimeGUI::Button(locBtn, TEVector2(0.0f, 20.0f)))
                {
                    state.ViewMode = EDualViewMode::Code;
                    state.CodeEditor.JumpToLine(entry.Line, col);
                }
            }
            TimeGUI::TextColored(msgCol, entry.Message);
            TimeGUI::EndRow();
            TimeGUI::PopID();
        }

        if (shownCount == 0)
        {
            if (diags.IsEmpty() && state.OutputLogs.IsEmpty())
                TimeGUI::TextMuted("Ready. Zero syntax errors.");
            else
                TimeGUI::TextMuted("No entries matching active filter.");
        }

        if (state.AutoScrollLog && state.LogScrollDirty)
        {
            state.LogScrollY = 1000000.0f;
            state.LogScrollDirty = false;
        }
        TimeGUI::EndScrollView();
    }
}

void DualViewTrait::Draw(AssetEditorTabComponent &tab, const DualViewTraitConfig &cfg)
{
    DualViewTabState &state = GetOrCreateTabState(tab, cfg);

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.25f, 0.85f, 1.0f, 1.0f), cfg.AssetType);
    TimeGUI::TextMuted(TEString::Format("(%s)", tab.Title.c_str()));

    if (!cfg.AllowClassDeclInCode)
        DrawParentClassPicker(tab, state, cfg);

    if (EditorUtils::SuccessIconButton("Save", "UI/SaveIcon"))
    {
        if (Save(tab, cfg))
            AppendOutputLog(state, "Saved " + tab.Title, EDualViewLogSeverity::Info, "Save");
    }
    if (EditorUtils::PrimaryIconButton("Validate", "UI/CompileIcon"))
    {
        ValidateCodeEditor(tab, state, state.CodeEditor.GetText(), cfg);
        if (state.LastErrorCount == 0 && state.LastWarningCount == 0)
        {
            AppendOutputLog(state, TEString::Format("OK (0 issues, %.2f ms)", state.LastValidateMs),
                            EDualViewLogSeverity::Info, "Validate");
        }
        else
        {
            const EDualViewLogSeverity sev =
                state.LastErrorCount > 0 ? EDualViewLogSeverity::Error : EDualViewLogSeverity::Warning;
            AppendOutputLog(state,
                            TEString::Format("%u error(s), %u warning(s) (%.2f ms)", state.LastErrorCount,
                                             state.LastWarningCount, state.LastValidateMs),
                            sev, "Validate");
        }
    }

    const bool isDirty = AssetEditorRegistry::IsAssetDirty(tab.AssetPath);
    const bool hasSyntaxErrors = (state.LastErrorCount > 0);
    const bool blockToggle = isDirty || (state.ViewMode == EDualViewMode::Code && hasSyntaxErrors);
    TimeGUI::BeginDisabled(blockToggle);
    const char *toggleLabel = (state.ViewMode == EDualViewMode::Graph) ? "Code View" : "Graph View";
    const char *toggleIcon = (state.ViewMode == EDualViewMode::Graph) ? "Graph/CodeViewIcon" : "Graph/GraphViewIcon";
    if (EditorUtils::PrimaryIconButton(toggleLabel, toggleIcon))
    {
        const EDualViewMode targetMode =
            (state.ViewMode == EDualViewMode::Code) ? EDualViewMode::Graph : EDualViewMode::Code;
        SwitchViewMode(state, targetMode, cfg);
    }
    TimeGUI::EndDisabled();
    if (blockToggle && TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip(isDirty ? "Save asset before switching view"
                                    : "Fix TScript syntax errors before switching to Graph view");
    TimeGUI::EndRow();

    if (cfg.OnDrawToolbarFn)
        cfg.OnDrawToolbarFn(tab, state);
    TimeGUI::Spacing(6.0f);
    TimeGUI::Separator();

    const TEVector2 avail = TimeGUI::GetAvailableRegion();
    const float32 safeAvailW = avail.x > 360.0f ? avail.x : 360.0f;
    const float32 safeAvailH = Max(220.0f, avail.y > 260.0f ? avail.y : 260.0f);

    auto drawBottomRight = [&]()
    {
        if (cfg.OnDrawBottomRightFn)
            cfg.OnDrawBottomRightFn(tab, state);
        else if (cfg.OnDrawInspectorFn)
            cfg.OnDrawInspectorFn(tab, state);
        else
            DrawDefaultInspector(tab, state, cfg);
    };

    auto makeStructuralPanel = [](float32 w, float32 h, bool border) -> PanelConfig
    {
        PanelConfig cfg;
        cfg.Width = w > 0.0f ? UIDimension::Px(w) : UIDimension::Grow();
        cfg.Height = h > 0.0f ? UIDimension::Px(h) : UIDimension::Grow();
        cfg.Border = border;
        cfg.Scrollable = false;
        return cfg;
    };

    if (cfg.UsesMultiPaneLayout)
    {
        const float32 usableW = safeAvailW - 12.0f;
        const float32 leftWidth = Clamp(usableW * 0.25f, 160.0f, usableW * 0.30f);
        const float32 centerWidth = Clamp(usableW * 0.43f, 180.0f, usableW * 0.50f);
        const float32 rightWidth = Max(120.0f, usableW - leftWidth - centerWidth);

        TimeGUI::BeginRow(6.0f);

        TimeGUI::BeginPanel("##DualViewLeftCol", makeStructuralPanel(leftWidth, safeAvailH, false));
        if (cfg.UsesECSTree)
        {
            const float32 ecsH = Clamp(safeAvailH * 0.42f, 120.0f, Max(120.0f, safeAvailH - 130.0f));
            const float32 varH = Max(100.0f, safeAvailH - ecsH - 10.0f);
            TimeGUI::BeginPanel("##DualViewECSTree", TEVector2(0.0f, ecsH), true);
            DrawECSHierarchy(tab, state, cfg);
            TimeGUI::EndPanel();

            TimeGUI::BeginPanel("##DualViewVarContainer", TEVector2(0.0f, varH), true);
            DrawVariableContainer(tab, state, cfg);
            TimeGUI::EndPanel();
        }
        else
        {
            TimeGUI::BeginPanel("##DualViewVarContainer", TEVector2(0.0f, safeAvailH - 6.0f), true);
            DrawVariableContainer(tab, state, cfg);
            TimeGUI::EndPanel();
        }
        TimeGUI::EndPanel();

        TimeGUI::BeginPanel("##DualViewCenterCol", makeStructuralPanel(centerWidth, safeAvailH, false));
        const float32 codeHeight = Clamp(safeAvailH * 0.68f, 140.0f, Max(140.0f, safeAvailH - 110.0f));
        const float32 logHeight = Max(96.0f, safeAvailH - codeHeight - 10.0f);
        TimeGUI::BeginPanel("##DualViewCodePane", makeStructuralPanel(0.0f, codeHeight, true));
        if (state.ViewMode == EDualViewMode::Graph)
            state.GraphEditor.DrawSelf();
        else
            state.CodeEditor.DrawSelf();
        TimeGUI::EndPanel();

        TimeGUI::BeginPanel("##DualViewOutputLog", TEVector2(0.0f, logHeight), true);
        if (cfg.OnDrawMiddleBottomFn)
            cfg.OnDrawMiddleBottomFn(tab, state);
        else
            DrawOutputLog(tab, state);
        TimeGUI::EndPanel();
        TimeGUI::EndPanel();

        TimeGUI::BeginPanel("##DualViewRightCol", makeStructuralPanel(rightWidth, safeAvailH, false));
        if (cfg.HasPreview)
        {
            const float32 previewH = Clamp(safeAvailH * 0.48f, 140.0f, Max(140.0f, safeAvailH - 130.0f));
            const float32 bottomH = Max(110.0f, safeAvailH - previewH - 10.0f);
            TimeGUI::BeginPanel("##DualViewPreviewPane", TEVector2(0.0f, previewH), true);
            if (cfg.OnDrawPreviewFn)
                cfg.OnDrawPreviewFn(tab, state);
            TimeGUI::EndPanel();

            TimeGUI::BeginPanel("##DualViewBottomRightPane", TEVector2(0.0f, bottomH), true);
            drawBottomRight();
            TimeGUI::EndPanel();
        }
        else
        {
            TimeGUI::BeginPanel("##DualViewBottomRightPane", TEVector2(0.0f, safeAvailH - 6.0f), true);
            drawBottomRight();
            TimeGUI::EndPanel();
        }
        TimeGUI::EndPanel();

        TimeGUI::EndRow();
    }
    else
    {
        const float32 usableW = safeAvailW - 6.0f;
        const float32 leftWidth = Clamp(usableW * 0.60f, 180.0f, Max(180.0f, usableW - 180.0f));
        const float32 rightWidth = Max(140.0f, usableW - leftWidth);

        TimeGUI::BeginRow(6.0f);

        TimeGUI::BeginPanel("##DualViewLeftCol", makeStructuralPanel(leftWidth, safeAvailH, false));
        const float32 codeHeight = Clamp(safeAvailH * 0.68f, 140.0f, Max(140.0f, safeAvailH - 110.0f));
        const float32 logHeight = Max(96.0f, safeAvailH - codeHeight - 10.0f);
        TimeGUI::BeginPanel("##DualViewCodePane", makeStructuralPanel(0.0f, codeHeight, true));
        if (state.ViewMode == EDualViewMode::Graph)
            state.GraphEditor.DrawSelf();
        else
            state.CodeEditor.DrawSelf();
        TimeGUI::EndPanel();

        TimeGUI::BeginPanel("##DualViewOutputLog", TEVector2(0.0f, logHeight), true);
        DrawOutputLog(tab, state);
        TimeGUI::EndPanel();
        TimeGUI::EndPanel();

        TimeGUI::BeginPanel("##DualViewRightCol", makeStructuralPanel(rightWidth, safeAvailH, false));
        if (cfg.HasPreview)
        {
            const float32 previewH = Clamp(safeAvailH * 0.45f, 160.0f, Min(320.0f, Max(160.0f, safeAvailH - 120.0f)));
            const float32 bottomH = Max(100.0f, safeAvailH - previewH - 10.0f);
            TimeGUI::BeginPanel("##DualViewPreviewPane", TEVector2(0.0f, previewH), true);
            if (cfg.OnDrawPreviewFn)
                cfg.OnDrawPreviewFn(tab, state);
            TimeGUI::EndPanel();

            TimeGUI::BeginPanel("##DualViewBottomRightPane", TEVector2(0.0f, bottomH), true);
            drawBottomRight();
            TimeGUI::EndPanel();
        }
        else
        {
            TimeGUI::BeginPanel("##DualViewBottomRightPane", TEVector2(0.0f, safeAvailH - 6.0f), true);
            drawBottomRight();
            TimeGUI::EndPanel();
        }
        TimeGUI::EndPanel();

        TimeGUI::EndRow();
    }
}

AssetEditorDescriptorComponent DualViewTrait::BuildDescriptor(const DualViewTraitConfig &cfg)
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = cfg.AssetType;
    desc.Extension = ".teasset";
    desc.Category = cfg.Category;
    desc.Description = cfg.Description;
    desc.ReflectedTypeName = cfg.ReflectedClassName;
    desc.Traits = EAssetEditorTrait_TScriptDualView | (cfg.HasPreview ? EAssetEditorTrait_ViewportPreview2D : 0u) |
                  (cfg.UsesECSTree ? EAssetEditorTrait_ECSTree : 0u);
    desc.SupportsGraphView = true;
    desc.CreateDefaultTemplateFn = cfg.CreateDefaultTemplateFn;
    desc.DrawThumbnailFn = cfg.DrawThumbnailFn;
    desc.ContextMenuFn = cfg.ContextMenuFn;
    desc.CustomThemeFn = cfg.CustomThemeFn;

    if (cfg.DrawIconFn)
    {
        desc.DrawIconFn = cfg.DrawIconFn;
    }
    else if (!cfg.IconKey.IsEmpty())
    {
        const TEString iconKey = cfg.IconKey;
        desc.DrawIconFn = [iconKey](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
        { UIIconAtlas::Get().DrawIcon(dl, iconKey, min, max); };
    }

    const DualViewTraitConfig captured = cfg;
    desc.DrawEditorFn = [captured](AssetEditorTabComponent &tab) { DualViewTrait::Draw(tab, captured); };
    desc.OnRenderFn = [captured](AssetEditorTabComponent &tab) { DualViewTrait::OnRender(tab, captured); };
    desc.SaveFn = [captured](AssetEditorTabComponent &tab) { return DualViewTrait::Save(tab, captured); };
    desc.SetGraphViewModeFn = [captured](const TEString &assetPath, bool enabled)
    { return DualViewTrait::SetGraphViewMode(assetPath, enabled, captured); };
    desc.EnumerateViewStatesFn = [captured]() -> TEArray<TEString>
    {
        TEArray<TEString> states;
        states.Add("code");
        states.Add("graph");
        if (captured.EnumerateSubTabsFn)
        {
            const TEArray<TEString> extra = captured.EnumerateSubTabsFn();
            for (size_t i = 0; i < extra.Num(); ++i)
            {
                if (!extra[i].IsEmpty() && !states.Contains(extra[i]))
                    states.Add(extra[i]);
            }
        }
        return states;
    };
    desc.SetViewStateFn = [captured](const TEString &assetPath, const TEString &stateId) -> bool
    {
        if (stateId.Equals("code", ESearchCase::IgnoreCase))
            return DualViewTrait::SetGraphViewMode(assetPath, false, captured);
        if (stateId.Equals("graph", ESearchCase::IgnoreCase))
            return DualViewTrait::SetGraphViewMode(assetPath, true, captured);
        if (captured.SetSubTabFn)
            return captured.SetSubTabFn(assetPath, stateId);
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { DualViewTrait::CloseTab(assetPath); };
    desc.GetStatusInfoFn = [captured](AssetEditorTabComponent &tab) -> AssetEditorStatusInfo
    {
        AssetEditorStatusInfo info;
        TERef<DualViewTabState> st = DualViewTrait::FindTabState(tab.AssetPath);
        if (!st)
            return info;
        info.ErrorCount = st->LastErrorCount;
        info.WarningCount = st->LastWarningCount;
        info.ValidateMs = st->LastValidateMs;
        info.LastSavedTime = st->LastSavedTimeStr;
        info.FileSizeBytes = st->CachedFileSizeBytes;
        if (captured.OnGetStatusMetricsFn)
            info.Metrics = captured.OnGetStatusMetricsFn(tab, *st);
        return info;
    };
    return desc;
}

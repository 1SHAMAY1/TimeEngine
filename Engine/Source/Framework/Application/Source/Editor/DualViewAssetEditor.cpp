#include "PreRequisites.h"
#include "DualViewAssetEditor.hpp"
#include "ECS/RenderWorld.hpp"
#include "AssetComponentContainer.hpp"
#include "AssetEditorRegistry.hpp"
#include "ComponentRegistry.hpp"
#include "EditorUtils.hpp"
#include "Framebuffer.hpp"
#include "PropertyDrawers.hpp"
#include "Reflection/TEReflection.hpp"
#include "RenderCommand.hpp"
#include "RendererAPI.hpp"
#include "TENestedViewportManager.hpp"
#include "TScriptAutoComplete.hpp"
#include "TScriptNodePalette.hpp"
#include "TScriptParser.hpp"
#include "TimeGUI.hpp"
#include "TransformComponent.hpp"
#include "Editor/UIIconAtlas.hpp"

static constexpr const char *s_DualViewVariablesSeparator = "---VARIABLES---";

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
            TEString typeName =
                (p2 != -1) ? body.Substr(static_cast<size_t>(p1 + 1), static_cast<size_t>(p2 - p1 - 1)).Trim()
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

DualViewTabState &DualViewAssetEditor::GetOrCreateTabState(EditorTab &tab)
{
    {
        TELockGuard<TEMutex> lock(m_TabStatesMutex);
        auto *existing = m_TabStates.Find(tab.AssetPath);
        if (existing && *existing)
        {
            return **existing;
        }
    }

    auto state = CreateRef<DualViewTabState>();
    state->CodeEditor.SetLanguage(ECodeLanguage::TScript);
    state->CodeEditor.SetCompletionProvider(
        [](const TEString &prefix, const TEString &linePrefix, const TEString &fullSource)
        { return TScriptAutoComplete::GetCodeCompletions(prefix, linePrefix, fullSource); });

    TEString assetPath = tab.AssetPath;
    DualViewTabState *rawState = state.get();
    state->CodeEditor.OnTextChanged = [assetPath](const TEString &)
    { AssetEditorRegistry::MarkAssetDirty(assetPath, true); };
    state->CodeEditor.OnValidateRequested = [this, &tab, rawState](const TEString &src)
    {
        if (rawState)
        {
            ValidateCodeEditor(tab, *rawState, src);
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
    state->GraphEditor.OnCreateNodeFromPalette =
        [rawState](const GraphPaletteEntry &entry, const TEVector2 &worldPos) -> TERef<GraphNode>
    { return rawState ? TScriptNodePalette::CreateNodeFromEntry(rawState->GraphEditor, entry, worldPos) : nullptr; };

    state->ParentClassName = GetDefaultParentClassName();
    if (state->ParentClassName.IsEmpty())
    {
        state->ParentClassName = GetAssetType();
    }

    // Initialize internal ECS scene for live preview / component inspection
    state->PreviewScene = CreateScope<Scene>("DualViewPreview");
    state->PreviewEntity = state->PreviewScene->CreateEntity(tab.Title.IsEmpty() ? "PreviewRoot" : tab.Title);
    OnInitPreviewScene(tab, *state);
    OnInitVariables(tab, *state);

    TEString source;
    if (!LoadSource(tab, source) || source.Trim().IsEmpty())
    {
        TEString stem = tab.AssetPath.IsEmpty() ? GetAssetType() : tab.AssetPath.GetStem();
        TEString tmpl = CreateDefaultTemplate(stem);
        int32 sepIdx = tmpl.Find("---TSCRIPT---");
        if (sepIdx != -1)
        {
            int32 bodyStart = sepIdx + 13;
            if (bodyStart < (int32)tmpl.Length() && tmpl[bodyStart] == '\r')
                ++bodyStart;
            if (bodyStart < (int32)tmpl.Length() && tmpl[bodyStart] == '\n')
                ++bodyStart;
            source = tmpl.Substr(bodyStart);
        }
        else
        {
            source = tmpl;
        }
    }
    else
    {
        int32 layoutSep = source.Find(GraphLayoutData::kSectionSeparator);
        if (layoutSep != -1)
        {
            TEString layoutRaw = source.Mid(static_cast<size_t>(layoutSep + 18));
            state->GraphLayout = GraphLayoutData::Parse(layoutRaw);
            source = source.Left(static_cast<size_t>(layoutSep));
        }
        int32 varsSep = source.Find(s_DualViewVariablesSeparator);
        if (varsSep != -1)
        {
            TEString varsRaw = source.Mid(static_cast<size_t>(varsSep + 15));
            DeserializeDualViewVariables(varsRaw, state->Variables);
            source = source.Left(static_cast<size_t>(varsSep));
        }
    }
    SyncCodeEditorReflection(tab, *state);
    if (!source.IsEmpty())
    {
        state->CodeEditor.SetText(source);
        ValidateCodeEditor(tab, *state, source);
        if (state->GraphLayout.NodePositions.IsEmpty())
            state->GraphLayout = BuildDefaultGraphLayoutForSource(source, state->Variables);
    }
    state->Loaded = true;

    DualViewTabState *resultPtr = state.get();
    {
        TELockGuard<TEMutex> lock(m_TabStatesMutex);
        m_TabStates[tab.AssetPath] = TEMove(state);
    }
    return *resultPtr;
}

GraphLayoutData DualViewAssetEditor::BuildDefaultGraphLayoutForSource(
    const TEString &tscriptSource, const TEArray<DualViewVariable> &variables) const
{
    GraphLayoutData outLayout;
    if (tscriptSource.Trim().IsEmpty())
        return outLayout;

    TScriptParseOptions opts;
    opts.AllowClassDecl = AllowClassDeclInCode();
    opts.AllowTopLevelVar = AllowTopLevelVarInCode();
    TScriptProgram program;
    if (!TScriptParser::ValidateSource(tscriptSource, nullptr, &program, opts))
        return outLayout;

    TEMap<TEString, TEString> varTypes;
    for (size_t i = 0; i < variables.Num(); ++i)
        varTypes[variables[i].Name] = variables[i].TypeName;

    UINodeGraph tempGraph;
    GraphLayoutData emptyLayout;
    TScriptGraphModel::BuildFromProgram(program, emptyLayout, tempGraph, tscriptSource, &varTypes);

    // Record auto-laid-out node positions + a clean starter note positioned above the first event
    float minX = 48.0f, minY = 48.0f;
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

    TEString starterNote = GetDefaultGraphStarterNote();
    if (!starterNote.IsEmpty() && !nodes.IsEmpty())
    {
        GraphNoteLayout nl;
        nl.Key = "note:starter";
        nl.Position = TEVector2(minX, Max(8.0f, minY - 40.0f));
        nl.Size = TEVector2(340.0f, 36.0f);
        nl.Text = starterNote;
        outLayout.Notes.Add(nl);
    }
    return outLayout;
}

static const char *s_DualViewScriptSeparator = "---TSCRIPT---";

bool DualViewAssetEditor::LoadSource(EditorTab &tab, TEString &outSource)
{
    if (tab.AssetPath.IsEmpty() || !TEFileSystem::Exists(tab.AssetPath))
    {
        return false;
    }
    TEString raw = TEFileSystem::ReadAllText(tab.AssetPath);
    int32 sepIdx = raw.Find(s_DualViewScriptSeparator);
    if (sepIdx != -1)
    {
        int32 bodyStart = sepIdx + 13; // strlen("---TSCRIPT---")
        if (bodyStart < (int32)raw.Length() && raw[bodyStart] == '\r')
            ++bodyStart;
        if (bodyStart < (int32)raw.Length() && raw[bodyStart] == '\n')
            ++bodyStart;
        outSource = raw.Substr(bodyStart);
    }
    else
    {
        outSource = raw;
    }
    return true;
}

bool DualViewAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
    {
        return false;
    }
    TEString name = tab.AssetPath.GetStem();
    TEString content;
    content += GetAssetType() + ": " + name + "\n";
    TEString clsName = GetReflectedClassName();
    if (!clsName.IsEmpty())
    {
        content += "Class: " + clsName + "\n";
    }
    content += TEString(s_DualViewScriptSeparator) + "\n";
    content += source;
    return TEFileSystem::WriteAllText(tab.AssetPath, content);
}

bool DualViewAssetEditor::SaveTab(EditorTab &tab)
{
    auto *existing = m_TabStates.Find(tab.AssetPath);
    if (!existing || !*existing)
    {
        return false;
    }
    DualViewTabState &state = **existing;
    if (state.ViewMode == EDualViewMode::Graph && state.GraphDirty)
    {
        TEString emitted;
        GraphBuildReport report = TScriptGraphModel::EmitTScript(state.GraphEditor, state.GraphLayout, emitted);
        for (size_t i = 0; i < report.Warnings.Num(); ++i)
            AppendOutputLog(state, "[Graph] " + report.Warnings[i]);
        state.CodeEditor.SetText(emitted);
        ValidateCodeEditor(tab, state, emitted);
    }
    TEString toWrite = state.CodeEditor.GetText();
    TEString varsSerialized = SerializeDualViewVariables(state.Variables);
    if (!varsSerialized.IsEmpty())
    {
        if (!toWrite.IsEmpty() && toWrite[toWrite.Length() - 1] != '\n')
            toWrite += "\n";
        toWrite += TEString(s_DualViewVariablesSeparator) + "\n" + varsSerialized;
    }
    TEString layoutSerialized = state.GraphLayout.Serialize();
    if (!layoutSerialized.IsEmpty())
    {
        if (!toWrite.IsEmpty() && toWrite[toWrite.Length() - 1] != '\n')
            toWrite += "\n";
        toWrite += TEString(GraphLayoutData::kSectionSeparator) + "\n" + layoutSerialized;
    }
    if (SaveSource(tab, toWrite))
    {
        state.GraphDirty = false;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

bool DualViewAssetEditor::SwitchViewMode(DualViewTabState &state, EDualViewMode targetMode)
{
    if (targetMode == EDualViewMode::Code)
    {
        state.ViewMode = EDualViewMode::Code;
        return true;
    }

    TScriptParseOptions opts;
    opts.AllowClassDecl = AllowClassDeclInCode();
    opts.AllowTopLevelVar = AllowTopLevelVarInCode();
    TScriptDiagnostic diag;
    TScriptProgram program;
    if (!TScriptParser::ValidateSource(state.CodeEditor.GetText(), &diag, &program, opts))
    {
        AppendOutputLog(state, "[Graph] Cannot switch: " + diag.message);
        return false;
    }

    state.GraphEditor.SetPalette(
        TScriptNodePalette::BuildPalette(state.Variables, &program, state.ParentClassName));
    TEMap<TEString, TEString> varTypes;
    for (size_t vi = 0; vi < state.Variables.Num(); ++vi)
        varTypes[state.Variables[vi].Name] = state.Variables[vi].TypeName;

    GraphBuildReport report = TScriptGraphModel::BuildFromProgram(
        program, state.GraphLayout, state.GraphEditor, state.CodeEditor.GetText(), &varTypes);
    if (!report.Warnings.IsEmpty())
        state.GraphEditor.SetDiagnosticsBanner(report.Warnings[0]);
    for (size_t wi = 0; wi < report.Warnings.Num(); ++wi)
        AppendOutputLog(state, "[Graph] " + report.Warnings[wi]);

    state.GraphEditor.RequestInitialFrame();
    state.GraphDirty = false;
    state.ViewMode = EDualViewMode::Graph;
    return true;
}

bool DualViewAssetEditor::SetGraphViewMode(const TEString &assetPath, bool enabled)
{
    TERef<DualViewTabState> stateRef;
    {
        TELockGuard<TEMutex> lock(m_TabStatesMutex);
        if (auto *existing = m_TabStates.Find(assetPath))
            stateRef = *existing;
    }
    if (!stateRef || !stateRef->Loaded)
        return false;

    return SwitchViewMode(*stateRef, enabled ? EDualViewMode::Graph : EDualViewMode::Code);
}

void DualViewAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    TEString className = GetReflectedClassName();
    if (!className.IsEmpty())
    {
        const auto *type = TEReflectionRegistry::Get().FindClass(className);
        if (type)
        {
            TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Class: %s", type->GetName().c_str());
            TimeGUI::Separator();
            const auto &props = type->GetProperties();
            TimeGUI::TextDisabled("Reflected Properties (%zu)", props.Num());
            for (const auto &prop : props)
            {
                TimeGUI::Text("  %s : %s", prop.GetName().c_str(), prop.GetTypeName().c_str());
            }
            return;
        }
    }

    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "%s Inspector", GetAssetType().c_str());
    TimeGUI::TextWrapped("%s", GetAssetDescription().c_str());
    TimeGUI::Separator();
    TimeGUI::TextDisabled("Asset: %s", tab.Title.c_str());
    if (state.PreviewScene && state.PreviewEntity.IsValid())
    {
        TimeGUI::TextDisabled("ECS Preview Entity: %llu", (uint64)state.PreviewEntity.GetID());
    }
}

void DualViewAssetEditor::AppendOutputLog(DualViewTabState &state, const TEString &line)
{
    state.OutputLogs.Add(line);
    if (state.OutputLogs.Num() > 200)
    {
        state.OutputLogs.RemoveAt(0);
    }
}

void DualViewAssetEditor::OnRender(EditorTab &tab)
{
    if (!HasPreview())
        return;

    TERef<DualViewTabState> stateRef;
    {
        TELockGuard<TEMutex> lock(m_TabStatesMutex);
        if (auto *found = m_TabStates.Find(tab.AssetPath))
            stateRef = *found;
    }

    if (!stateRef || !stateRef->Loaded || !stateRef->PreviewActive)
        return;

    uint32 vpW = stateRef->PendingPreviewWidth;
    uint32 vpH = stateRef->PendingPreviewHeight;
    if (vpW == 0 || vpH == 0)
        return;

    // Safe to release last frame's retired framebuffer now: its UI draw data already executed.
    stateRef->RetiredPreviewFramebuffer.Reset();
    if (stateRef->PreviewViewport)
    {
        stateRef->PreviewViewport->ReleaseRetiredFramebuffer();
    }

    TEString vpId = "AssetPreview_" + tab.AssetPath;
    if (!stateRef->PreviewViewport)
    {
        stateRef->PreviewViewport = TENestedViewportManager::Get().GetViewport(vpId);
        if (!stateRef->PreviewViewport)
        {
            stateRef->PreviewViewport = TENestedViewportManager::Get().CreateViewport(vpId, vpW, vpH);
        }
    }
    if (stateRef->PreviewViewport)
    {
        stateRef->PreviewViewport->Resize(vpW, vpH);
    }
    if (!stateRef->PreviewRenderer)
    {
        stateRef->PreviewRenderer = Renderer2D::Create();
    }

    TERef<Framebuffer> fb = stateRef->PreviewViewport ? stateRef->PreviewViewport->GetFramebuffer() : nullptr;
    if (!fb || !stateRef->PreviewRenderer)
        return;

    EntityManager *em = nullptr;
    EntityID rootId = 0;
    if (AssetComponentContainer *container = GetAssetComponentContainer(tab))
    {
        container->EnsureInitialized("Root");
        em = container->GetEntityManager();
        rootId = container->GetRootID();
    }
    else if (stateRef->PreviewScene && stateRef->PreviewEntity.IsValid())
    {
        em = &stateRef->PreviewScene->GetEntityManager();
        rootId = stateRef->PreviewEntity.GetID();
    }

    fb->Bind();
    RenderCommand::SetViewport(0, 0, vpW, vpH);
    RenderCommand::SetClearColor(TEVector4(0.07f, 0.09f, 0.12f, 1.0f));
    RenderCommand::Clear();

    float32 aspect = TECast<float32>(vpW) / TECast<float32>(vpH);
    float32 halfH = Max(0.5f, stateRef->PreviewZoom);
    float32 halfW = halfH * aspect;
    TEMatrix4 viewProj = TEMatrix4::Ortho(-halfW, halfW, -halfH, halfH, -10.0f, 10.0f);

    stateRef->PreviewRenderer->BeginFrame(viewProj);

    // Subtle world-space ground axis (y = -0.9)
    stateRef->PreviewRenderer->DrawLine(TEVector2(-halfW, -0.9f), TEVector2(halfW, -0.9f), 0.02f,
                                        TEColor(0.25f, 0.35f, 0.45f, 0.85f));

    // Pure ECS rendering via RenderWorld extraction + SubmitRenderWorld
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

void DualViewAssetEditor::DrawECSViewportPreview(EditorTab &tab, DualViewTabState &state, const TEString &title,
                                                 float32 height)
{
    (void)tab;
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "%s", title.c_str());

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 previewH = height > 0.0f ? height : Max(140.0f, avail.y - 4.0f);

    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(0.0f, 0.0f));
    TimeGUI::BeginChild("##ECSViewportPreviewBox", TEVector2(avail.x, previewH), true,
                        TimeGUIWindowFlags_NoScrollbar | TimeGUIWindowFlags_NoScrollWithMouse);
    TimeGUI::PopStyleVar();

    TEVector2 vpSize = TimeGUI::GetContentRegionAvail();
    uint32 vpW = vpSize.x > 4.0f ? TECast<uint32>(vpSize.x) : 0;
    uint32 vpH = vpSize.y > 4.0f ? TECast<uint32>(vpSize.y) : 0;

    if (vpW > 0 && vpH > 0)
    {
        state.PreviewActive = true;
        state.PendingPreviewWidth = vpW;
        state.PendingPreviewHeight = vpH;

        TERef<Framebuffer> fb = state.PreviewViewport ? state.PreviewViewport->GetFramebuffer() : nullptr;
        uintptr_t texId = fb ? fb->GetColorAttachmentRendererID() : 0;
        if (texId != 0)
        {
            bool flipY =
                (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
            TEVector2 uv0 = flipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
            TEVector2 uv1 = flipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
            TimeGUI::Image((TimeGUI::TimeGUITextureID)texId, vpSize, uv0, uv1);

            TEVector2 vpMin = TimeGUI::GetItemRectMin();
            TEVector2 vpRectSize = TimeGUI::GetItemRectSize();
            TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            float32 halfH = Max(0.5f, state.PreviewZoom);
            float32 pxPerUnit = vpRectSize.y / (halfH * 2.0f);
            EditorUtils::DrawInfinite2DGrid(dl, vpMin, vpRectSize, TEVector2(0.0f, 0.0f), pxPerUnit);
        }
    }

    TimeGUI::EndChild();
}

void DualViewAssetEditor::DrawParentClassPicker(EditorTab &tab, DualViewTabState &state)
{
    TimeGUI::TextDisabled("Parent:");
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(190.0f);
    if (TimeGUI::BeginCombo("##ParentClassPicker", state.ParentClassName.c_str()))
    {
        TEString defaultParent = GetDefaultParentClassName();
        if (defaultParent.IsEmpty())
            defaultParent = GetAssetType();

        bool isDefSelected = (state.ParentClassName == defaultParent);
        if (TimeGUI::Selectable(defaultParent.c_str(), isDefSelected))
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
            bool selected = (state.ParentClassName == clsName);
            if (TimeGUI::Selectable(clsName.c_str(), selected))
            {
                state.ParentClassName = clsName;
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        TimeGUI::EndCombo();
    }
}

void DualViewAssetEditor::DrawVariableContainer(EditorTab &tab, DualViewTabState &state)
{
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Variables");
    TimeGUI::Separator();

    // Auto-scaled Add Variable bar (never clips at any pane width)
    float32 availW = TimeGUI::GetContentRegionAvail().x;
    TimeGUI::SetNextItemWidth(availW);
    TimeGUI::InputTextWithHint("##NewVarName", "Variable name...", state.NewVarName);

    float32 addBtnW = 64.0f;
    float32 pickerW = availW - addBtnW - 44.0f;
    if (pickerW < 80.0f)
        pickerW = availW;
    TimeGUI::SetNextItemWidth(pickerW);
    EditorUtils::DrawTypePicker("##NewVarType", state.NewVarTypeName, &state.NewVarContainer, TETypeFilter_All,
                                &state.NewVarKeyTypeName);
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add##AddVar", "UI/AddIcon", TEVector2(addBtnW, 0.0f)))
    {
        TEString trimmed = state.NewVarName.Trim();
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
            OnVariablesChanged(tab, state);
            if (state.ViewMode == EDualViewMode::Graph)
                state.GraphEditor.SetPalette(
                    TScriptNodePalette::BuildPalette(state.Variables, nullptr, state.ParentClassName));
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    TimeGUI::Separator();

    // Variable list rendered via unified EditorUtils::DrawTypePicker + DrawPropertyValueEditor
    int32 removeIdx = -1;
    for (size_t i = 0; i < state.Variables.Num(); ++i)
    {
        DualViewVariable &var = state.Variables[i];
        TimeGUI::PushID((int32)i + 5000);

        // Side type-color notch pill + hover tooltip
        TEVector2 cursorPos = TimeGUI::GetCursorScreenPos();
        TEColor typeCol = EditorUtils::GetTypeColor(var.TypeName);
        TimeGUI::GetWindowDrawList().AddRectFilled(TEVector2(cursorPos.x, cursorPos.y + 3.0f),
                                                   TEVector2(cursorPos.x + 5.0f, cursorPos.y + 18.0f),
                                                   TimeGUI::ColorConvertFloat4ToU32(typeCol), 2.5f);
        TimeGUI::Dummy(TEVector2(8.0f, 18.0f));
        if (TimeGUI::IsItemHovered())
        {
            TEString tip = var.Name + " (" + var.TypeName + ")";
            TimeGUI::SetTooltip(tip.c_str());
        }
        TimeGUI::SameLine();

        bool changed = false;
        TEString editType = var.TypeName;
        TEContainerKind editContainer = var.Value.Container;
        TEString editKeyType = var.Value.GetKeyTypeName();
        TimeGUI::SetNextItemWidth(92.0f);
        if (EditorUtils::DrawTypePicker("VarType_" + TEString::FromInt((int32)i), editType, &editContainer,
                                        TETypeFilter_All, &editKeyType))
        {
            var.TypeName = editType;
            var.Value = DataPropertyValue::CreateDefaultForType(editType, editContainer, editKeyType);
            changed = true;
        }
        TimeGUI::SameLine();
        if (EditorUtils::DangerIconButton("##DelVar", "UI/DeleteIcon"))
        {
            removeIdx = (int32)i;
        }

        TimeGUI::Indent(12.0f);
        float32 fieldW = Max(60.0f, TimeGUI::GetContentRegionAvail().x * 0.65f);
        TimeGUI::SetNextItemWidth(fieldW);
        if (EditorUtils::DrawPropertyValueEditor(var.Name, var.Value))
        {
            changed = true;
        }
        if (TimeGUI::TreeNodeEx(("Metadata##VarMeta_" + TEString::FromInt((int32)i)).c_str()))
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
            if (EditorUtils::DrawPropertySpecEditor("VarSpec_" + TEString::FromInt((int32)i), tempSpec, var.Modifiers,
                                                    &boolCandidates))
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
        TimeGUI::Unindent(12.0f);

        if (changed)
        {
            OnVariablesChanged(tab, state);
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
        state.Variables.RemoveAt((size_t)removeIdx);
        OnVariablesChanged(tab, state);
        if (state.ViewMode == EDualViewMode::Graph)
            state.GraphEditor.SetPalette(
                TScriptNodePalette::BuildPalette(state.Variables, nullptr, state.ParentClassName));
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    if (state.Variables.IsEmpty())
    {
        TimeGUI::TextDisabled("No variables yet.");
    }
}

void DualViewAssetEditor::DrawECSHierarchy(EditorTab &tab, DualViewTabState &state)
{
    TimeGUI::AlignTextToFramePadding();
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "ECS Hierarchy");
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add##AddECSComp", "UI/AddIcon"))
    {
        TimeGUI::OpenPopup("##AddECSComponentPopup");
    }

    if (TimeGUI::BeginPopup("##AddECSComponentPopup"))
    {
        TimeGUI::SetNextItemWidth(220.0f);
        TimeGUI::InputTextWithHint("##CompFilter", "Search all components...", state.ComponentSearchFilter);
        TimeGUI::Separator();

        TimeGUI::BeginChild("##AddECSCompList", TEVector2(240.0f, 260.0f), false);
        EntityManager *addEm = nullptr;
        EntityID addRootId = 0;
        if (AssetComponentContainer *container = GetAssetComponentContainer(tab))
        {
            container->EnsureInitialized("Root");
            addEm = container->GetEntityManager();
            addRootId = container->GetRootID();
        }
        else if (state.PreviewScene && state.PreviewEntity.IsValid())
        {
            addEm = &state.PreviewScene->GetEntityManager();
            addRootId = state.PreviewEntity.GetID();
        }
        if (addEm && addRootId != 0)
        {
            EntityManager *em = addEm;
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
                if (!IsComponentAllowedInHierarchy(meta))
                    continue;
                sortedComps.Add(&meta);
            }
            sortedComps.Sort(
                [](const ComponentMetadata *a, const ComponentMetadata *b)
                {
                    TEString la = a->DisplayName.IsEmpty() ? a->ClassName : a->DisplayName;
                    TEString lb = b->DisplayName.IsEmpty() ? b->ClassName : b->DisplayName;
                    return la < lb;
                });

            for (size_t i = 0; i < sortedComps.Num(); ++i)
            {
                const ComponentMetadata *meta = sortedComps[i];
                TEString label = meta->DisplayName.IsEmpty() ? meta->ClassName : meta->DisplayName;
                if (TimeGUI::Selectable(label.c_str()))
                {
                    if (em)
                    {
                        meta->Factory(em, addRootId);
                        state.SelectedComponentClass = meta->ClassName;
                        AppendOutputLog(state, "[ECS] Added component: " + label);
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                    SyncCodeEditorReflection(tab, state);
                    ValidateCodeEditor(tab, state, state.CodeEditor.GetText());
                    TimeGUI::CloseCurrentPopup();
                }
            }
            if (sortedComps.IsEmpty())
            {
                TimeGUI::TextDisabled("No matching components.");
            }
        }
        TimeGUI::EndChild();
        TimeGUI::EndPopup();
    }

    TimeGUI::Separator();

    EntityManager *treeEm = nullptr;
    EntityID treeRootId = 0;
    if (AssetComponentContainer *container = GetAssetComponentContainer(tab))
    {
        container->EnsureInitialized("Root");
        treeEm = container->GetEntityManager();
        treeRootId = container->GetRootID();
    }
    else if (state.PreviewScene && state.PreviewEntity.IsValid())
    {
        treeEm = &state.PreviewScene->GetEntityManager();
        treeRootId = state.PreviewEntity.GetID();
    }

    if (!treeEm || treeRootId == 0)
    {
        TimeGUI::TextDisabled("No preview entity.");
        return;
    }

    TEString rootLabel = "Root";
    int32 rootFlags = TimeGUITreeNodeFlags_DefaultOpen | TimeGUITreeNodeFlags_OpenOnArrow;
    if (state.SelectedComponentClass.IsEmpty())
    {
        rootFlags |= TimeGUITreeNodeFlags_Selected;
    }
    bool rootOpen = TimeGUI::TreeNodeEx(rootLabel.c_str(), rootFlags);
    if (TimeGUI::IsItemClicked())
    {
        state.SelectedComponentClass = "";
    }
    if (rootOpen)
    {
        EntityManager *em = treeEm;
        if (em)
        {
            TEArray<ComponentID> compIDs;
            em->GetAllComponentIDs(treeRootId, compIDs);
            int32 visibleCount = 0;
            ComponentID pendingRemoveID = NullComponentID;
            TEString pendingRemoveName;
            auto &registry = ComponentRegistry::Get();

            if (TimeGUI::BeginTable("##ECSCompTable", 3,
                                    TimeGUITableFlags_SizingFixedFit | TimeGUITableFlags_NoBordersInBody))
            {
                TimeGUI::TableSetupColumn("Component", TimeGUITableColumnFlags_WidthStretch);
                TimeGUI::TableSetupColumn("Vis", TimeGUITableColumnFlags_WidthFixed, 24.0f);
                TimeGUI::TableSetupColumn("Del", TimeGUITableColumnFlags_WidthFixed, 26.0f);

                for (size_t i = 0; i < compIDs.Num(); ++i)
                {
                    const ComponentID cid = compIDs[i];
                    const ComponentMetadata *meta = registry.GetMetadataByID(cid);
                    if (meta && meta->IsInternal)
                        continue;
                    TEString clsName = meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(cid));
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

                    bool isHidden = state.HiddenComponents.Test(cid);
                    TEString displayName = (meta && !meta->DisplayName.IsEmpty()) ? meta->DisplayName : clsName;
                    if (isInherited)
                    {
                        displayName += " (Inherited)";
                    }
                    bool isSelected = (state.SelectedComponentClass == clsName);

                    TimeGUI::TableNextRow();
                    TimeGUI::PushID((int32)i + 7000);

                    TimeGUI::TableNextColumn();
                    if (isHidden)
                    {
                        TimeGUI::PushStyleColor(TimeGUICol_Text, TEColor(0.50f, 0.54f, 0.60f, 0.80f));
                    }

                    if (TimeGUI::Selectable(displayName.c_str(), isSelected, 0, TEVector2(0.0f, 0.0f)))
                    {
                        state.SelectedComponentClass = clsName;
                    }

                    if (isHidden)
                    {
                        TimeGUI::PopStyleColor();
                    }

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
                    if (TimeGUI::SmallButton(isHidden ? "H##Vis" : "V##Vis"))
                    {
                        if (isHidden)
                            state.HiddenComponents.Reset(cid);
                        else
                            state.HiddenComponents.Set(cid);
                    }
                    if (TimeGUI::IsItemHovered())
                    {
                        TimeGUI::SetTooltip(isHidden ? "Hidden in Preview (click to show)"
                                                     : "Visible in Preview (click to hide)");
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
                        {
                            TimeGUI::SetTooltip("Remove Component");
                        }
                    }

                    TimeGUI::PopID();
                }

                TimeGUI::EndTable();
            }

            if (pendingRemoveID != NullComponentID)
            {
                em->RemoveComponentByID(treeRootId, pendingRemoveID);
                state.HiddenComponents.Reset(pendingRemoveID);
                if (state.SelectedComponentClass == pendingRemoveName)
                {
                    state.SelectedComponentClass = "";
                }
                AppendOutputLog(state, "[ECS] Removed component: " + pendingRemoveName);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                SyncCodeEditorReflection(tab, state);
                ValidateCodeEditor(tab, state, state.CodeEditor.GetText());
            }

            if (visibleCount == 0)
            {
                TimeGUI::TextDisabled("Root only (no components)");
            }
        }
        TimeGUI::TreePop();
    }
}

void DualViewAssetEditor::DrawSelectedComponentInspector(EditorTab &tab, DualViewTabState &state)
{
    if (state.SelectedComponentClass.IsEmpty())
        return;

    EntityManager *em = nullptr;
    EntityID rootId = 0;
    if (AssetComponentContainer *container = GetAssetComponentContainer(tab))
    {
        container->EnsureInitialized("Root");
        em = container->GetEntityManager();
        rootId = container->GetRootID();
    }
    else if (state.PreviewScene && state.PreviewEntity.IsValid())
    {
        em = &state.PreviewScene->GetEntityManager();
        rootId = state.PreviewEntity.GetID();
    }
    if (!em || rootId == 0)
        return;

    const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadata(state.SelectedComponentClass);
    if (!meta || meta->ID == NullComponentID)
        return;
    void *target = em->GetComponentRaw(rootId, meta->ID);
    if (!target)
        return;

    TimeGUI::Separator();
    TEString title = meta->DisplayName.IsEmpty() ? meta->ClassName : meta->DisplayName;
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "%s", title.c_str());
    TimeGUI::Separator();

    if (meta->Properties.IsEmpty())
    {
        TimeGUI::TextDisabled("No editable properties.");
        return;
    }

    for (size_t i = 0; i < meta->Properties.Num(); ++i)
    {
        const PropertyMetadata &prop = meta->Properties[i];
        if (prop.Condition && !prop.Condition(target))
            continue;
        if (prop.DrawFunc && prop.DrawFunc(target, prop.DisplayName.IsEmpty() ? prop.Name : prop.DisplayName))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
}

void DualViewAssetEditor::SyncCodeEditorReflection(EditorTab &tab, DualViewTabState &state)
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
    if (AssetComponentContainer *container = GetAssetComponentContainer(tab))
    {
        container->EnsureInitialized("Root");
        em = container->GetEntityManager();
        rootId = container->GetRootID();
    }
    else if (state.PreviewScene && state.PreviewEntity.IsValid())
    {
        em = &state.PreviewScene->GetEntityManager();
        rootId = state.PreviewEntity.GetID();
    }

    // 1. Reflect attached components (+ parent class chain) -> properties & functions
    if (em && rootId != 0)
    {
        TEArray<ComponentID> compIDs;
        em->GetAllComponentIDs(rootId, compIDs);
        auto &registry = ComponentRegistry::Get();
        for (size_t i = 0; i < compIDs.Num(); ++i)
        {
            const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[i]);
            TEString clsName = meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(compIDs[i]));
            if (clsName.IsEmpty())
                continue;
            addItem(clsName, clsName, "Attached ECS Component", ECodeCompletionKind::Type);

            const TEClass *cls = TEReflectionRegistry::Get().FindClass(clsName);
            while (cls)
            {
                addItem(cls->GetName(), cls->GetName(), "ECS Component Class", ECodeCompletionKind::Type);
                for (const auto &prop : cls->GetProperties())
                {
                    addItem(prop.GetName(), prop.GetName(),
                            cls->GetName() + "." + prop.GetName() + " : " + prop.GetTypeName(),
                            ECodeCompletionKind::Property);
                }
                for (const auto &fn : cls->GetMethods())
                {
                    addItem(fn.Name, fn.Name + "()", cls->GetName() + "::" + fn.Name + "()",
                            ECodeCompletionKind::Function);
                }
                TEString parentName = cls->GetParentName();
                cls = parentName.IsEmpty() ? nullptr : TEReflectionRegistry::Get().FindClass(parentName);
            }
        }
    }

    // 2. Also suggest all registered ECS component types for GetComponent / has_component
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

void DualViewAssetEditor::ValidateCodeEditor(EditorTab &tab, DualViewTabState &state, const TEString &src)
{
    TEArray<CodeDiagnostic> diags =
        TScriptAutoComplete::ValidateTScript(src, AllowClassDeclInCode(), AllowTopLevelVarInCode());

    // Build set of attached component classes (+ their reflected parent classes, e.g. CollisionComponent)
    TESet<TEString> attachedClasses;
    EntityManager *em = nullptr;
    EntityID rootId = 0;
    if (AssetComponentContainer *container = GetAssetComponentContainer(tab))
    {
        container->EnsureInitialized("Root");
        em = container->GetEntityManager();
        rootId = container->GetRootID();
    }
    else if (state.PreviewScene && state.PreviewEntity.IsValid())
    {
        em = &state.PreviewScene->GetEntityManager();
        rootId = state.PreviewEntity.GetID();
    }

    if (em && rootId != 0)
    {
        TEArray<ComponentID> compIDs;
        em->GetAllComponentIDs(rootId, compIDs);
        auto &registry = ComponentRegistry::Get();
        for (size_t i = 0; i < compIDs.Num(); ++i)
        {
            const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[i]);
            TEString clsName = meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(compIDs[i]));
            if (clsName.IsEmpty())
                continue;
            attachedClasses.Add(clsName);
            const TEClass *cls = TEReflectionRegistry::Get().FindClass(clsName);
            while (cls)
            {
                attachedClasses.Add(cls->GetName());
                TEString parentName = cls->GetParentName();
                cls = parentName.IsEmpty() ? nullptr : TEReflectionRegistry::Get().FindClass(parentName);
            }
        }
    }

    // Build set of all known ECS component class names from ComponentRegistry
    const auto &allMeta = ComponentRegistry::Get().GetComponents();
    if (!allMeta.IsEmpty() && UsesECSTree())
    {
        TEArray<TEString> lines = src.Split('\n');
        for (size_t li = 0; li < lines.Num(); ++li)
        {
            const TEString &line = lines[li];
            int32 commentPos = line.Find("//");
            TEString codePart = (commentPos != -1) ? line.Substr(0, commentPos) : line;

            size_t pos = 0;
            while (pos < codePart.Length())
            {
                char c = codePart[pos];
                bool isIdentStart = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
                if (!isIdentStart)
                {
                    ++pos;
                    continue;
                }
                size_t start = pos;
                while (pos < codePart.Length())
                {
                    char ch = codePart[pos];
                    bool isIdent =
                        (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_';
                    if (!isIdent)
                        break;
                    ++pos;
                }
                TEString token = codePart.Substr(start, pos - start);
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

    state.CodeEditor.SetDiagnostics(diags);
}

void DualViewAssetEditor::DrawClassDefaults(EditorTab &tab, DualViewTabState &state)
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

            TEString rawCat = prop.GetCategory();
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

    // 1. Asset's own reflected TE_PROPERTY fields
    TEString className = GetReflectedClassName();
    if (className.IsEmpty())
        className = state.ParentClassName;
    const TEClass *assetCls = className.IsEmpty() ? nullptr : TEReflectionRegistry::Get().FindClass(className);
    void *asset = GetClassDefaultsData(tab);
    collectClassProps(assetCls, asset, "General");

    // 2. Attached ECS components' reflected TE_PROPERTY fields (grouped category-wise)
    if (AssetComponentContainer *container = GetAssetComponentContainer(tab))
    {
        container->EnsureInitialized("Root");
        EntityManager *em = container->GetEntityManager();
        EntityID rootId = container->GetRootID();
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
                TEString clsName = meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(compIDs[i]));
                const TEClass *compCls = TEReflectionRegistry::Get().FindClass(clsName);
                collectClassProps(compCls, raw, clsName);
            }
        }
    }

    if (categoryOrder.IsEmpty())
    {
        TimeGUI::TextDisabled("No reflected properties.");
        return;
    }

    int32 widgetIdCounter = 9000;
    for (size_t ci = 0; ci < categoryOrder.Num(); ++ci)
    {
        const TEString &catName = categoryOrder[ci];
        auto *entries = grouped.Find(catName);
        if (!entries || entries->IsEmpty())
            continue;

        if (TimeGUI::CollapsingHeader(catName.c_str(), TimeGUITreeNodeFlags_DefaultOpen))
        {
            TEString tableId = "##ClassDefaultsTable_" + catName;
            if (TimeGUI::BeginTable(tableId.c_str(), 2, TimeGUITableFlags_SizingStretchProp))
            {
                TimeGUI::TableSetupColumn("Property", TimeGUITableColumnFlags_WidthStretch, 0.44f);
                TimeGUI::TableSetupColumn("Value", TimeGUITableColumnFlags_WidthStretch, 0.56f);

                for (size_t i = 0; i < entries->Num(); ++i)
                {
                    const ReflectedEntry &entry = (*entries)[i];
                    const TEProperty &prop = *entry.Prop;
                    TEString label = prop.GetDisplayName().IsEmpty() ? prop.GetName() : prop.GetDisplayName();

                    TimeGUI::TableNextRow();
                    TimeGUI::TableNextColumn();
                    TimeGUI::AlignTextToFramePadding();
                    TimeGUI::Text("%s", label.c_str());

                    TimeGUI::TableNextColumn();
                    if (entry.Instance)
                    {
                        TimeGUI::PushID(widgetIdCounter++);
                        TimeGUI::SetNextItemWidth(-1.0f);
                        void *memberAddr = reinterpret_cast<uint8 *>(entry.Instance) + prop.GetOffset();
                        TEString widgetLabel = "##" + label;
                        bool modified = false;

                        if (prop.HasDrawFunc())
                        {
                            modified = prop.Draw(entry.Instance, widgetLabel);
                        }
                        else if (prop.GetCategory().StartsWith("Asset:"))
                        {
                            modified = EditorUtils::DrawAssetPathPicker(
                                widgetLabel, *reinterpret_cast<TEString *>(memberAddr), prop.GetCategory().Mid(6));
                        }
                        else if (prop.GetTypeId() != TE_INVALID_TYPE_ID &&
                                 TEPropertyDrawerRegistry::Get().HasTypeDrawer(prop.GetTypeId()))
                        {
                            modified = TEPropertyDrawerRegistry::Get().DrawByTypeId(
                                prop.GetTypeId(), memberAddr, widgetLabel, prop.GetContainerKind(),
                                prop.GetKeyTypeId());
                        }
                        else if (TEPropertyDrawerRegistry::Get().DrawByTypeName(prop.GetTypeName(), memberAddr,
                                                                                widgetLabel, prop.GetContainerKind()))
                        {
                            modified = true;
                        }
                        else if (const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(prop.GetTypeName()))
                        {
                            int64 currentVal = 0;
                            size_t sz = prop.GetSize();
                            if (sz == 1)
                                currentVal = static_cast<int64>(*reinterpret_cast<uint8 *>(memberAddr));
                            else if (sz == 2)
                                currentVal = static_cast<int64>(*reinterpret_cast<uint16 *>(memberAddr));
                            else if (sz == 4)
                                currentVal = static_cast<int64>(*reinterpret_cast<int32 *>(memberAddr));
                            else if (sz == 8)
                                currentVal = *reinterpret_cast<int64 *>(memberAddr);

                            TEString preview = en->FindNameByValue(currentVal);
                            if (preview.IsEmpty())
                                preview = TEString::FromInt(static_cast<int32>(currentVal));

                            if (TimeGUI::BeginCombo(widgetLabel.c_str(), preview.c_str()))
                            {
                                for (size_t ei = 0; ei < en->Entries.Num(); ++ei)
                                {
                                    const auto &e = en->Entries[ei];
                                    TEString itemLabel = e.DisplayName.IsEmpty() ? e.Name : e.DisplayName;
                                    bool selected = (e.Value == currentVal);
                                    if (TimeGUI::Selectable(itemLabel.c_str(), selected))
                                    {
                                        if (sz == 1)
                                            *reinterpret_cast<uint8 *>(memberAddr) = static_cast<uint8>(e.Value);
                                        else if (sz == 2)
                                            *reinterpret_cast<uint16 *>(memberAddr) = static_cast<uint16>(e.Value);
                                        else if (sz == 4)
                                            *reinterpret_cast<int32 *>(memberAddr) = static_cast<int32>(e.Value);
                                        else if (sz == 8)
                                            *reinterpret_cast<int64 *>(memberAddr) = e.Value;
                                        modified = true;
                                    }
                                    if (selected)
                                        TimeGUI::SetItemDefaultFocus();
                                }
                                TimeGUI::EndCombo();
                            }
                        }
                        else
                        {
                            DataPropertyValue val;
                            if (prop.ToDataValue(entry.Instance, val))
                            {
                                if (EditorUtils::DrawPropertyValueEditor(widgetLabel, val))
                                {
                                    prop.FromDataValue(entry.Instance, val);
                                    modified = true;
                                }
                            }
                        }

                        if (modified)
                        {
                            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                        }
                        TimeGUI::PopID();
                    }
                    else
                    {
                        TimeGUI::TextDisabled("(%s)", prop.GetTypeName().c_str());
                    }
                }
                TimeGUI::EndTable();
            }
        }
    }
}

void DualViewAssetEditor::DrawOutputLog(DualViewTabState &state)
{
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Output Log");
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("Clear##OutLog"))
    {
        state.OutputLogs.Clear();
    }
    TimeGUI::Separator();

    const auto &diags = state.CodeEditor.GetDiagnostics();
    for (size_t i = 0; i < diags.Num(); ++i)
    {
        const auto &d = diags[i];
        TEColor col = d.IsWarning ? TEColor(1.0f, 0.82f, 0.25f, 1.0f) : TEColor(1.0f, 0.35f, 0.35f, 1.0f);
        TimeGUI::TextColored(col, "[Line %d] %s", d.Line, d.Message.c_str());
    }

    for (size_t i = 0; i < state.OutputLogs.Num(); ++i)
    {
        TimeGUI::TextDisabled("%s", state.OutputLogs[i].c_str());
    }

    if (diags.IsEmpty() && state.OutputLogs.IsEmpty())
    {
        TimeGUI::TextDisabled("Ready. Zero syntax errors.");
    }
}

void DualViewAssetEditor::DrawEditor(EditorTab &tab)
{
    DualViewTabState &state = GetOrCreateTabState(tab);

    // Top toolbar
    TimeGUI::TextColored(TEColor(0.25f, 0.85f, 1.0f, 1.0f), "%s", GetAssetType().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%s)", tab.Title.c_str());
    TimeGUI::SameLine();

    if (!AllowClassDeclInCode())
    {
        DrawParentClassPicker(tab, state);
        TimeGUI::SameLine();
    }

    if (EditorUtils::SuccessIconButton("Save", "UI/SaveIcon"))
    {
        if (SaveTab(tab))
        {
            AppendOutputLog(state, "[Save] Saved " + tab.Title);
        }
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Validate"))
    {
        auto diags = TScriptAutoComplete::ValidateTScript(state.CodeEditor.GetText(), AllowClassDeclInCode(),
                                                          AllowTopLevelVarInCode());
        state.CodeEditor.SetDiagnostics(diags);
        if (!UsesMultiPaneLayout())
        {
            state.ShowDiagnostics = true;
            state.CodeEditor.SetShowDiagnosticsPanel(true);
        }
        AppendOutputLog(state, diags.IsEmpty() ? "[Validate] OK (0 errors)"
                                               : ("[Validate] " + TEString::FromInt((int32)diags.Num()) + " issue(s)"));
    }
    if (!UsesMultiPaneLayout())
    {
        TimeGUI::SameLine();
        if (TimeGUI::Checkbox("Diagnostics", &state.ShowDiagnostics))
        {
            state.CodeEditor.SetShowDiagnosticsPanel(state.ShowDiagnostics);
        }
    }

    // Code <-> Graph View toggle (strict save & syntax-error gate)
    TimeGUI::SameLine();
    bool isDirty = AssetEditorRegistry::IsAssetDirty(tab.AssetPath);
    bool hasSyntaxErrors = false;
    const auto &toggleDiags = state.CodeEditor.GetDiagnostics();
    for (size_t di = 0; di < toggleDiags.Num(); ++di)
    {
        if (!toggleDiags[di].IsWarning)
        {
            hasSyntaxErrors = true;
            break;
        }
    }
    bool blockToggle = isDirty || (state.ViewMode == EDualViewMode::Code && hasSyntaxErrors);
    TimeGUI::BeginDisabled(blockToggle);
    const char *toggleLabel = (state.ViewMode == EDualViewMode::Graph) ? "Code View" : "Graph View";
    const char *toggleIcon =
        (state.ViewMode == EDualViewMode::Graph) ? "Graph/CodeViewIcon" : "Graph/GraphViewIcon";
    if (EditorUtils::PrimaryIconButton(toggleLabel, toggleIcon))
    {
        EDualViewMode targetMode =
            (state.ViewMode == EDualViewMode::Code) ? EDualViewMode::Graph : EDualViewMode::Code;
        SwitchViewMode(state, targetMode);
    }
    TimeGUI::EndDisabled();
    if (blockToggle && TimeGUI::IsItemHovered(TimeGUIHoveredFlags_AllowWhenDisabled))
    {
        TimeGUI::SetTooltip(isDirty ? "Save asset before switching view"
                                    : "Fix TScript syntax errors before switching to Graph view");
    }

    OnDrawToolbar(tab, state);
    TimeGUI::Separator();

    TEVector2 avail = TimeGUI::GetContentRegionAvail();

    if (UsesMultiPaneLayout())
    {
        float32 leftWidth = avail.x * 0.22f;
        float32 centerWidth = avail.x * 0.44f;
        if (leftWidth < 210.0f)
            leftWidth = 210.0f;
        if (centerWidth < 260.0f)
            centerWidth = 260.0f;

        // Column 1: Left (ECS Tree + Variables, or Variables + Class Defaults)
        TimeGUI::BeginChild("##DualViewLeftCol", TEVector2(leftWidth, 0.0f), false);
        if (UsesECSTree())
        {
            float32 ecsH = avail.y * 0.42f;
            if (ecsH < 150.0f)
                ecsH = 150.0f;
            TimeGUI::BeginChild("##DualViewECSTree", TEVector2(0.0f, ecsH), true);
            DrawECSHierarchy(tab, state);
            TimeGUI::EndChild();

            TimeGUI::BeginChild("##DualViewVarContainer", TEVector2(0.0f, 0.0f), true);
            DrawVariableContainer(tab, state);
            TimeGUI::EndChild();
        }
        else
        {
            TimeGUI::BeginChild("##DualViewVarContainer", TEVector2(0.0f, 0.0f), true);
            DrawVariableContainer(tab, state);
            TimeGUI::EndChild();
        }
        TimeGUI::EndChild();

        TimeGUI::SameLine();

        // Column 2: Center (Top = TScript Code Editor, Bottom = Output Log)
        TimeGUI::BeginChild("##DualViewCenterCol", TEVector2(centerWidth, 0.0f), false);
        float32 codeHeight = avail.y * 0.72f;
        if (codeHeight < 180.0f)
            codeHeight = 180.0f;
        TimeGUI::BeginChild("##DualViewCodePane", TEVector2(0.0f, codeHeight), true);
        if (state.ViewMode == EDualViewMode::Graph)
            state.GraphEditor.DrawSelf();
        else
            state.CodeEditor.DrawSelf();
        TimeGUI::EndChild();

        TimeGUI::BeginChild("##DualViewOutputLog", TEVector2(0.0f, 0.0f), true);
        OnDrawMiddleBottom(tab, state);
        TimeGUI::EndChild();
        TimeGUI::EndChild();

        TimeGUI::SameLine();

        // Column 3: Right (Top = Preview Viewport, Bottom = Domain Manager / Inspector)
        TimeGUI::BeginChild("##DualViewRightCol", TEVector2(0.0f, 0.0f), false);
        if (HasPreview())
        {
            float32 previewH = avail.y * 0.48f;
            if (previewH < 180.0f)
                previewH = 180.0f;
            TimeGUI::BeginChild("##DualViewPreviewPane", TEVector2(0.0f, previewH), true);
            OnDrawPreview(tab, state);
            TimeGUI::EndChild();
        }
        TimeGUI::BeginChild("##DualViewBottomRightPane", TEVector2(0.0f, 0.0f), true);
        OnDrawBottomRight(tab, state);
        TimeGUI::EndChild();
        TimeGUI::EndChild();
        return;
    }

    // 2-pane split layout:
    // Left  = Top: UICodeEdit, Bottom: Output Log
    // Right = Top: Compact Preview Viewport (if HasPreview), Bottom: Inspector / Variable Container
    float32 leftWidth = avail.x * 0.60f;
    if (leftWidth < 260.0f)
        leftWidth = 260.0f;
    if (leftWidth > avail.x - 220.0f && avail.x > 440.0f)
        leftWidth = avail.x - 220.0f;

    TimeGUI::BeginChild("##DualViewLeftCol", TEVector2(leftWidth, 0.0f), false);
    float32 codeHeight = avail.y * 0.72f;
    if (codeHeight < 180.0f)
        codeHeight = 180.0f;
    TimeGUI::BeginChild("##DualViewCodePane", TEVector2(0.0f, codeHeight), true);
    if (state.ViewMode == EDualViewMode::Graph)
        state.GraphEditor.DrawSelf();
    else
        state.CodeEditor.DrawSelf();
    TimeGUI::EndChild();

    TimeGUI::BeginChild("##DualViewOutputLog", TEVector2(0.0f, 0.0f), true);
    DrawOutputLog(state);
    TimeGUI::EndChild();
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    TimeGUI::BeginChild("##DualViewRightCol", TEVector2(0.0f, 0.0f), false);
    if (HasPreview())
    {
        float32 previewH = avail.y * 0.38f;
        if (previewH < 160.0f)
            previewH = 160.0f;
        if (previewH > 260.0f)
            previewH = 260.0f;
        TimeGUI::BeginChild("##DualViewPreviewPane", TEVector2(0.0f, previewH), true);
        OnDrawPreview(tab, state);
        TimeGUI::EndChild();
    }
    TimeGUI::BeginChild("##DualViewBottomRightPane", TEVector2(0.0f, 0.0f), true);
    OnDrawBottomRight(tab, state);
    TimeGUI::EndChild();
    TimeGUI::EndChild();
}

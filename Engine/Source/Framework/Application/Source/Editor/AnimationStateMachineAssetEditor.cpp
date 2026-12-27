#include "PreRequisites.h"
#include "AnimationStateMachineAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Project/Project.hpp"
#include "TScriptAsset.hpp"
#include "TextureSerializer.hpp"
#include "TimeGUI.hpp"

static TEString ResolveAnimAssetPath(const TEString &path, const TEString &baseDir = "")
{
    if (path.IsEmpty())
        return "";
    if (TEFileSystem::Exists(path))
        return path;
    if (!baseDir.IsEmpty())
    {
        TEString rel = (baseDir / path).LexicallyNormal();
        if (TEFileSystem::Exists(rel))
            return rel;
    }
    TEString projDir = Project::GetProjectDirectory();
    if (!projDir.IsEmpty())
    {
        TEString projRel = (projDir / path).LexicallyNormal();
        if (TEFileSystem::Exists(projRel))
            return projRel;
    }
    TEString assetDir = Project::GetAssetDirectory();
    if (!assetDir.IsEmpty())
    {
        TEString assetRel = (assetDir / path).LexicallyNormal();
        if (TEFileSystem::Exists(assetRel))
            return assetRel;
    }
    return path;
}

AnimSMTabData &AnimationStateMachineAssetEditor::GetOrCreateAnimData(EditorTab &tab)
{
    auto *existing = m_AnimTabs.Find(tab.AssetPath);
    if (existing && *existing)
    {
        return **existing;
    }

    auto data = CreateRef<AnimSMTabData>();
    data->FSM = CreateRef<AnimationStateMachine>(tab.Title.IsEmpty() ? "AnimationStateMachine" : tab.Title);

    bool loadedFromDisk = !tab.AssetPath.IsEmpty() && AnimationStateMachine::LoadFromFile(*data->FSM, tab.AssetPath);
    if (!loadedFromDisk || data->FSM->GetStateOrder().IsEmpty())
    {
        // Seed default FSM states (Idle, Run, Jump) when creating a new/empty asset
        AnimStateNode idle;
        idle.Name = "Idle";
        idle.PlaybackSpeed = 1.0f;
        idle.Loop = true;
        data->FSM->AddState(idle);

        AnimStateNode run;
        run.Name = "Run";
        run.PlaybackSpeed = 1.2f;
        run.Loop = true;
        data->FSM->AddState(run);

        AnimStateNode jump;
        jump.Name = "Jump";
        jump.PlaybackSpeed = 1.0f;
        jump.Loop = false;
        data->FSM->AddState(jump);

        data->FSM->SetEntryState("Idle");
    }

    data->CurrentPreviewState = data->FSM->GetEntryState();
    if (data->CurrentPreviewState.IsEmpty() && !data->FSM->GetStateOrder().IsEmpty())
        data->CurrentPreviewState = data->FSM->GetStateOrder()[0];
    data->SelectedState = data->CurrentPreviewState;

    m_AnimTabs[tab.AssetPath] = TEMove(data);
    return *m_AnimTabs[tab.AssetPath];
}

bool AnimationStateMachineAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    AnimSMTabData &animData = GetOrCreateAnimData(tab);
    TEString name = tab.AssetPath.GetStem();
    TEString content;
    content += "AnimationStateMachine: " + name + "\n";
    content += "EntryState: " + (animData.FSM->GetEntryState().IsEmpty() ? TEString("Idle") : animData.FSM->GetEntryState()) + "\n";

    const auto &order = animData.FSM->GetStateOrder();
    for (size_t i = 0; i < order.Num(); ++i)
    {
        const AnimStateNode *node = animData.FSM->GetState(order[i]);
        if (!node)
            continue;
        content += "State: " + node->Name + "|" + node->AnimationAssetPath + "|" +
                   TEString::FromFloat(node->PlaybackSpeed, 2) + "|" + (node->Loop ? "true" : "false") + "\n";
    }

    content += "---TSCRIPT---\n";
    content += source;
    return TEFileSystem::WriteAllText(tab.AssetPath, content);
}

void AnimationStateMachineAssetEditor::SyncVariablesToFSM(DualViewTabState &state, AnimSMTabData &animData)
{
    if (!animData.FSM)
        return;

    for (size_t i = 0; i < state.Variables.Num(); ++i)
    {
        const auto &v = state.Variables[i];
        switch (v.Value.Type)
        {
        case EDataPropertyType::Float:
            animData.FSM->SetFloat(v.Name, v.Value.FloatVal);
            break;
        case EDataPropertyType::Int:
            animData.FSM->SetInt(v.Name, v.Value.IntVal);
            break;
        case EDataPropertyType::Bool:
            animData.FSM->SetBool(v.Name, v.Value.BoolVal);
            break;
        case EDataPropertyType::String:
            animData.FSM->SetString(v.Name, v.Value.GetStringVal());
            break;
        default:
            break;
        }
    }
}

TEString AnimationStateMachineAssetEditor::EvaluatePreviewStateFromScript(DualViewTabState &state,
                                                                          AnimSMTabData &animData, float32 dt)
{
    if (!animData.FSM)
        return animData.CurrentPreviewState;

    TEString src = state.CodeEditor.GetText();
    if (!animData.PreviewScript || animData.CompiledPreviewSource != src)
    {
        animData.CompiledPreviewSource = src;
        animData.PreviewScript.Reset();

        TEString wrapped = "SetState(__s) {\n    __ActiveState = __s;\n}\n" + src;
        TScriptAsset asset(wrapped);
        if (asset.ASTValid)
        {
            auto inst = CreateRef<TScriptInstance>();
            inst->LoadFromAsset(asset);
            inst->SetPropertyValue("__ActiveState", TScriptValue(animData.FSM->GetEntryState()));
            for (size_t i = 0; i < state.Variables.Num(); ++i)
            {
                const auto &v = state.Variables[i];
                switch (v.Value.Type)
                {
                case EDataPropertyType::Float:
                    inst->SetPropertyValue(v.Name, TScriptValue(TECast<double>(v.Value.FloatVal)));
                    break;
                case EDataPropertyType::Int:
                    inst->SetPropertyValue(v.Name, TScriptValue(TECast<double>(v.Value.IntVal)));
                    break;
                case EDataPropertyType::Bool:
                    inst->SetPropertyValue(v.Name, TScriptValue::Bool(v.Value.BoolVal));
                    break;
                case EDataPropertyType::String:
                    inst->SetPropertyValue(v.Name, TScriptValue(v.Value.GetStringVal()));
                    break;
                default:
                    break;
                }
            }
            inst->DispatchReady();
            animData.PreviewScript = inst;
        }
    }

    if (animData.PreviewScript)
    {
        for (size_t i = 0; i < state.Variables.Num(); ++i)
        {
            const auto &v = state.Variables[i];
            switch (v.Value.Type)
            {
            case EDataPropertyType::Float:
                animData.PreviewScript->SetPropertyValue(v.Name, TScriptValue(TECast<double>(v.Value.FloatVal)));
                break;
            case EDataPropertyType::Int:
                animData.PreviewScript->SetPropertyValue(v.Name, TScriptValue(TECast<double>(v.Value.IntVal)));
                break;
            case EDataPropertyType::Bool:
                animData.PreviewScript->SetPropertyValue(v.Name, TScriptValue::Bool(v.Value.BoolVal));
                break;
            case EDataPropertyType::String:
                animData.PreviewScript->SetPropertyValue(v.Name, TScriptValue(v.Value.GetStringVal()));
                break;
            default:
                break;
            }
        }
        animData.PreviewScript->DispatchUpdate(dt);
        TScriptValue activeVal = animData.PreviewScript->GetPropertyValue("__ActiveState");
        if (!activeVal.IsNil())
        {
            TEString nextState = activeVal.ToString();
            if (!nextState.IsEmpty() && animData.FSM->GetState(nextState))
                return nextState;
        }
    }

    if (animData.FSM->GetState(animData.FSM->GetEntryState()))
        return animData.FSM->GetEntryState();
    return animData.CurrentPreviewState;
}

TERef<FlipBookAnimation> AnimationStateMachineAssetEditor::GetOrLoadFlipBook(AnimSMTabData &animData,
                                                                             const TEString &path)
{
    if (path.IsEmpty())
        return nullptr;
    if (auto *cached = animData.FlipBookCache.Find(path))
        return *cached;

    TEString resolved = ResolveAnimAssetPath(path);
    auto fb = CreateRef<FlipBookAnimation>();
    if (TEFileSystem::Exists(resolved) && fb->LoadFromFile(resolved))
    {
        TEString fbDir = resolved.GetParentPath();
        for (size_t i = 0; i < fb->Frames.Num(); ++i)
        {
            if (!fb->Frames[i].TexturePath.IsEmpty())
                fb->Frames[i].TexturePath = ResolveAnimAssetPath(fb->Frames[i].TexturePath, fbDir);
        }
        animData.FlipBookCache[path] = fb;
        return fb;
    }
    animData.FlipBookCache[path] = nullptr;
    return nullptr;
}

TERef<Texture2D> AnimationStateMachineAssetEditor::GetOrLoadTexture(AnimSMTabData &animData, const TEString &path)
{
    if (path.IsEmpty())
        return nullptr;
    if (auto *cached = animData.TextureCache.Find(path))
        return *cached;

    TEString resolved = ResolveAnimAssetPath(path);
    if (TEFileSystem::Exists(resolved))
    {
        TERef<Texture2D> tex;
        if (resolved.EndsWith(".teasset", ESearchCase::IgnoreCase))
        {
            tex = CreateRef<Texture2D>();
            TextureSerializer ser(tex);
            if (!ser.Deserialize(resolved))
                tex = nullptr;
        }
        else
        {
            tex = CreateRef<Texture2D>(resolved);
        }
        animData.TextureCache[path] = tex;
        return tex;
    }
    animData.TextureCache[path] = nullptr;
    return nullptr;
}

void AnimationStateMachineAssetEditor::OnInitVariables(EditorTab &tab, DualViewTabState &state)
{
    if (state.Variables.IsEmpty())
    {
        DualViewVariable speed;
        speed.Name = "Speed";
        speed.TypeName = "float";
        speed.Value = DataPropertyValue::CreateDefaultForType("float");
        speed.Value.FloatVal = 0.0f;
        state.Variables.Add(speed);

        DualViewVariable grounded;
        grounded.Name = "IsGrounded";
        grounded.TypeName = "bool";
        grounded.Value = DataPropertyValue::CreateDefaultForType("bool");
        grounded.Value.BoolVal = true;
        state.Variables.Add(grounded);

        DualViewVariable jump;
        jump.Name = "Jump";
        jump.TypeName = "bool";
        jump.Value = DataPropertyValue::CreateDefaultForType("bool");
        jump.Value.BoolVal = false;
        state.Variables.Add(jump);
    }

    AnimSMTabData &animData = GetOrCreateAnimData(tab);
    SyncVariablesToFSM(state, animData);
    animData.CurrentPreviewState = EvaluatePreviewStateFromScript(state, animData, 0.0f);
    AppendOutputLog(state,
                    "[FSM] Ready (" + TEString::FromInt((int32)animData.FSM->GetStateOrder().Num()) + " states)");
}

void AnimationStateMachineAssetEditor::OnVariablesChanged(EditorTab &tab, DualViewTabState &state)
{
    AnimSMTabData &animData = GetOrCreateAnimData(tab);
    SyncVariablesToFSM(state, animData);

    TEString nextState = EvaluatePreviewStateFromScript(state, animData, 0.0f);
    if (!nextState.IsEmpty() && nextState != animData.CurrentPreviewState)
    {
        AppendOutputLog(state, "[FSM] " + animData.CurrentPreviewState + " -> " + nextState);
        animData.CurrentPreviewState = nextState;
        animData.PreviewTime = 0.0f;
    }
}

void AnimationStateMachineAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    AnimSMTabData &animData = GetOrCreateAnimData(tab);
    SyncVariablesToFSM(state, animData);

    // Baseline-aligned header bar
    TimeGUI::AlignTextToFramePadding();
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Preview");
    TimeGUI::SameLine();
    if (TimeGUI::Button(animData.IsPlaying ? "Pause" : "Play"))
    {
        animData.IsPlaying = !animData.IsPlaying;
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Reset"))
    {
        animData.CurrentPreviewState = animData.FSM->GetEntryState();
        animData.PreviewTime = 0.0f;
    }
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(64.0f);
    TimeGUI::DragFloat("##AnimPrevSpd", &animData.PreviewSpeed, 0.05f, 0.1f, 3.0f, "%.2fx");
    TimeGUI::Separator();

    // Always simulate live preview from TScript + parameter values
    TEString simState = EvaluatePreviewStateFromScript(state, animData, 0.016f);
    if (!simState.IsEmpty() && simState != animData.CurrentPreviewState)
    {
        AppendOutputLog(state, "[FSM] " + animData.CurrentPreviewState + " -> " + simState);
        animData.CurrentPreviewState = simState;
        animData.PreviewTime = 0.0f;
    }

    const AnimStateNode *activeNode = animData.FSM->GetState(animData.CurrentPreviewState);
    TERef<FlipBookAnimation> fb = activeNode ? GetOrLoadFlipBook(animData, activeNode->AnimationAssetPath) : nullptr;

    float32 stateSpeed = activeNode ? activeNode->PlaybackSpeed : 1.0f;
    if (animData.IsPlaying)
    {
        animData.PreviewTime += 0.016f * animData.PreviewSpeed * stateSpeed;
        float32 totalDur = (fb && fb->GetTotalDuration() > 0.0f) ? fb->GetTotalDuration() : 1.0f;
        if (animData.PreviewTime >= totalDur)
        {
            if (!activeNode || activeNode->Loop)
                animData.PreviewTime -= totalDur;
            else
                animData.PreviewTime = totalDur;
        }
    }

    // Viewport canvas filling remaining space (minimal, no bloat footer)
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    if (avail.y < 80.0f)
        avail.y = 80.0f;
    TEVector2 canvasPos = TimeGUI::GetCursorScreenPos();
    TEVector2 canvasMax(canvasPos.x + avail.x, canvasPos.y + avail.y);

    auto dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(canvasPos, canvasMax, TimeGUI::GetColorU32(TEColor(0.08f, 0.09f, 0.12f, 1.0f)), 4.0f);
    dl.AddRect(canvasPos, canvasMax, TimeGUI::GetColorU32(TEColor(0.22f, 0.26f, 0.34f, 1.0f)), 4.0f);

    // Subtle viewport grid
    uint32 gridCol = TimeGUI::GetColorU32(TEColor(0.13f, 0.15f, 0.20f, 1.0f));
    for (float32 gx = canvasPos.x + 24.0f; gx < canvasMax.x; gx += 24.0f)
        dl.AddLine(TEVector2(gx, canvasPos.y), TEVector2(gx, canvasMax.y), gridCol, 1.0f);
    for (float32 gy = canvasPos.y + 24.0f; gy < canvasMax.y; gy += 24.0f)
        dl.AddLine(TEVector2(canvasPos.x, gy), TEVector2(canvasMax.x, gy), gridCol, 1.0f);

    // Render actual FlipBook animation frame if assigned & loaded
    bool renderedFrame = false;
    if (fb && fb->GetFrameCount() > 0)
    {
        const FlipBookFrame *frame = fb->GetFrameAtTime(animData.PreviewTime);
        if (frame && !frame->TexturePath.IsEmpty())
        {
            TERef<Texture2D> tex = GetOrLoadTexture(animData, frame->TexturePath);
            if (tex && tex->GetRendererID() != 0)
            {
                float32 pad = 28.0f;
                float32 maxW = avail.x - pad * 2.0f;
                float32 maxH = avail.y - pad * 2.0f;
                float32 side = maxW < maxH ? maxW : maxH;
                if (side < 32.0f)
                    side = 32.0f;
                TEVector2 center(canvasPos.x + avail.x * 0.5f, canvasPos.y + avail.y * 0.5f);
                TEVector2 imgMin(center.x - side * 0.5f, center.y - side * 0.5f);
                TEVector2 imgMax(center.x + side * 0.5f, center.y + side * 0.5f);
                dl.AddImage((void *)(uintptr_t)tex->GetRendererID(), imgMin, imgMax,
                            TEVector2(frame->UVRect.x, frame->UVRect.y), TEVector2(frame->UVRect.z, frame->UVRect.w));
                renderedFrame = true;
            }
        }
    }

    // Minimal state overlay
    TEString stateLabel = "State: " + animData.CurrentPreviewState;
    dl.AddText(TEVector2(canvasPos.x + 10.0f, canvasPos.y + 8.0f),
               TimeGUI::GetColorU32(TEColor(0.40f, 0.92f, 1.0f, 1.0f)), stateLabel.c_str());

    if (!renderedFrame)
    {
        const char *hint = (activeNode && !activeNode->AnimationAssetPath.IsEmpty()) ? "FlipBook not found on disk"
                                                                                     : "No FlipBook assigned";
        TEVector2 textSize = TimeGUI::CalcTextSize(hint);
        TEVector2 textPos(canvasPos.x + (avail.x - textSize.x) * 0.5f, canvasPos.y + (avail.y - textSize.y) * 0.5f);
        dl.AddText(textPos, TimeGUI::GetColorU32(TEColor(0.55f, 0.60f, 0.68f, 1.0f)), hint);
    }

    TimeGUI::Dummy(avail);
}

void AnimationStateMachineAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    AnimSMTabData &animData = GetOrCreateAnimData(tab);

    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "State Manager");
    TimeGUI::Separator();

    // Compact row: [State Dropdown] [Edit] [+]
    const auto &order = animData.FSM->GetStateOrder();
    float32 availW = TimeGUI::GetContentRegionAvail().x;
    float32 buttonsW = 92.0f;
    float32 comboW = availW - buttonsW;
    if (comboW < 90.0f)
        comboW = 90.0f;

    TimeGUI::SetNextItemWidth(comboW);
    if (TimeGUI::BeginCombo("##StateDropdown", animData.SelectedState.c_str()))
    {
        for (size_t i = 0; i < order.Num(); ++i)
        {
            const TEString &stName = order[i];
            bool isSelected = (stName == animData.SelectedState);
            TEString itemLabel = (stName == animData.FSM->GetEntryState()) ? (stName + " [Entry]") : stName;
            if (TimeGUI::Selectable(itemLabel.c_str(), isSelected))
            {
                animData.SelectedState = stName;
                animData.CurrentPreviewState = stName;
                animData.PreviewTime = 0.0f;
                animData.ShowEditState = false;
            }
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Edit##EditSt"))
    {
        animData.ShowEditState = !animData.ShowEditState;
        animData.ShowAddState = false;
        animData.RenameStateBuf = animData.SelectedState;
    }
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("##AddStBtn", "UI/AddIcon"))
    {
        animData.ShowAddState = !animData.ShowAddState;
        animData.ShowEditState = false;
    }

    // Inline Add State row
    if (animData.ShowAddState)
    {
        TimeGUI::SetNextItemWidth(availW - 68.0f);
        TimeGUI::InputTextWithHint("##NewStateName", "State name...", animData.NewStateName);
        TimeGUI::SameLine();
        if (EditorUtils::SuccessIconButton("Add##ConfirmAddSt", "UI/AddIcon"))
        {
            TEString trimmed = animData.NewStateName.Trim();
            if (!trimmed.IsEmpty() && !animData.FSM->GetState(trimmed))
            {
                AnimStateNode node;
                node.Name = trimmed;
                node.PlaybackSpeed = 1.0f;
                node.Loop = true;
                animData.FSM->AddState(node);
                animData.SelectedState = trimmed;
                animData.ShowAddState = false;
                AppendOutputLog(state, "[FSM] Added state: " + trimmed);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
    }

    // Inline Edit State row (Set Entry / Remove)
    if (animData.ShowEditState)
    {
        if (EditorUtils::PrimaryIconButton("Set Entry", "UI/PlayIcon"))
        {
            animData.FSM->SetEntryState(animData.SelectedState);
            AppendOutputLog(state, "[FSM] Entry state: " + animData.SelectedState);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            animData.ShowEditState = false;
        }
        TimeGUI::SameLine();
        if (order.Num() > 1 && EditorUtils::DangerIconButton("Remove", "UI/DeleteIcon"))
        {
            TEString removed = animData.SelectedState;
            animData.FSM->RemoveState(removed);
            AppendOutputLog(state, "[FSM] Removed state: " + removed);
            if (!animData.FSM->GetStateOrder().IsEmpty())
            {
                animData.SelectedState = animData.FSM->GetStateOrder()[0];
                if (animData.CurrentPreviewState == removed)
                    animData.CurrentPreviewState = animData.SelectedState;
            }
            animData.ShowEditState = false;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    // Selected state: FlipBook picker + Speed & Loop
    const AnimStateNode *selPtr = animData.FSM->GetState(animData.SelectedState);
    if (selPtr)
    {
        AnimStateNode edited = *selPtr;
        bool nodeChanged = false;

        TimeGUI::Separator();
        if (EditorUtils::DrawAssetPathPicker("FlipBook", edited.AnimationAssetPath, "FlipBook"))
        {
            nodeChanged = true;
        }

        TimeGUI::SetNextItemWidth(90.0f);
        if (TimeGUI::DragFloat("Speed##StateSpd", &edited.PlaybackSpeed, 0.05f, 0.1f, 5.0f))
        {
            nodeChanged = true;
        }
        TimeGUI::SameLine();
        if (TimeGUI::Checkbox("Loop##StateLoop", &edited.Loop))
        {
            nodeChanged = true;
        }

        if (nodeChanged)
        {
            animData.FSM->AddState(edited);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
}

void AnimationStateMachineAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Animation/AnimSMIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(AnimationStateMachineAssetEditor);

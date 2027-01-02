#include "PreRequisites.h"
#include "AnimationStateMachine.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "FlipBookAnimation.hpp"
#include "Framebuffer.hpp"
#include "Project/Project.hpp"
#include "RenderCommand.hpp"
#include "Renderer2D.hpp"
#include "RendererAPI.hpp"
#include "TENestedViewportManager.hpp"
#include "TScriptAsset.hpp"
#include "TScriptGraphModel.hpp"
#include "TScriptInstance.hpp"
#include "Texture.hpp"
#include "TextureSerializer.hpp"
#include "TimeGUI.hpp"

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

    TEMutex PreviewMutex;
    TERef<TEViewportContext> PreviewViewport;
    TERef<Renderer2D> PreviewRenderer;
    TERef<Texture2D> CachedFrameTex;
    TEVector4 CachedFrameUV = {0.0f, 0.0f, 1.0f, 1.0f};
    uint32 PendingPreviewW = 256;
    uint32 PendingPreviewH = 180;
    bool PreviewActive = false;
    bool PreviewDrawnSinceRender = false;
    uint32 InactivePreviewTicks = 0;
    bool CachedHasFrame = false;
};

static TEMap<TEString, TERef<AnimSMTabData>> &GetAnimSMTabs()
{
    static TEMap<TEString, TERef<AnimSMTabData>> s_Tabs;
    return s_Tabs;
}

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

static AnimSMTabData &GetOrCreateAnimData(AssetEditorTabComponent &tab)
{
    TEMap<TEString, TERef<AnimSMTabData>> &tabs = GetAnimSMTabs();
    auto *existing = tabs.Find(tab.AssetPath);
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

    tabs[tab.AssetPath] = TEMove(data);
    return *tabs[tab.AssetPath];
}

static bool SaveAnimSMSource(AssetEditorTabComponent &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    AnimSMTabData &animData = GetOrCreateAnimData(tab);
    TEString name = tab.AssetPath.GetStem();
    TEString content;
    content += "AnimationStateMachine: " + name + "\n";
    content +=
        "EntryState: " + (animData.FSM->GetEntryState().IsEmpty() ? TEString("Idle") : animData.FSM->GetEntryState()) +
        "\n";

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

static void SyncVariablesToFSM(DualViewTabState &state, AnimSMTabData &animData)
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

static TEString EvaluatePreviewStateFromScript(DualViewTabState &state, AnimSMTabData &animData, float32 dt)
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

static TERef<FlipBookAnimation> GetOrLoadAnimFlipBook(AnimSMTabData &animData, const TEString &path)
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

static TERef<Texture2D> GetOrLoadAnimTexture(AnimSMTabData &animData, const TEString &path)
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

static void AnimSMOnInitVariables(AssetEditorTabComponent &tab, DualViewTabState &state)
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
    DualViewTrait::AppendOutputLog(
        state, "[FSM] Ready (" + TEString::FromInt((int32)animData.FSM->GetStateOrder().Num()) + " states)");
}

static void AnimSMOnVariablesChanged(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    AnimSMTabData &animData = GetOrCreateAnimData(tab);
    SyncVariablesToFSM(state, animData);

    TEString nextState = EvaluatePreviewStateFromScript(state, animData, 0.0f);
    if (!nextState.IsEmpty() && nextState != animData.CurrentPreviewState)
    {
        DualViewTrait::AppendOutputLog(state, "[FSM] " + animData.CurrentPreviewState + " -> " + nextState);
        animData.CurrentPreviewState = nextState;
        animData.PreviewTime = 0.0f;
    }
}

static void AnimSMOnDrawPreview(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    AnimSMTabData &animData = GetOrCreateAnimData(tab);
    SyncVariablesToFSM(state, animData);

    // Baseline-aligned header bar
    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Preview");
    if (TimeGUI::Button(animData.IsPlaying ? "Pause" : "Play"))
    {
        animData.IsPlaying = !animData.IsPlaying;
    }
    if (TimeGUI::Button("Reset"))
    {
        animData.CurrentPreviewState = animData.FSM->GetEntryState();
        animData.PreviewTime = 0.0f;
    }
    TimeGUI::DragFloat("##AnimPrevSpd", &animData.PreviewSpeed, 0.05f, 0.1f, 3.0f);
    TimeGUI::EndRow();
    TimeGUI::Separator();

    // Always simulate live preview from TScript + parameter values
    TEString simState = EvaluatePreviewStateFromScript(state, animData, 0.016f);
    if (!simState.IsEmpty() && simState != animData.CurrentPreviewState)
    {
        DualViewTrait::AppendOutputLog(state, "[FSM] " + animData.CurrentPreviewState + " -> " + simState);
        animData.CurrentPreviewState = simState;
        animData.PreviewTime = 0.0f;
    }

    const AnimStateNode *activeNode = animData.FSM->GetState(animData.CurrentPreviewState);
    TERef<FlipBookAnimation> fb =
        activeNode ? GetOrLoadAnimFlipBook(animData, activeNode->AnimationAssetPath) : nullptr;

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

    // Render actual FlipBook animation frame through Renderer2D offscreen FBO
    TERef<Texture2D> frameTex;
    TEVector4 frameUV(0.0f, 0.0f, 1.0f, 1.0f);
    bool hasFrame = false;
    if (fb && fb->GetFrameCount() > 0)
    {
        const FlipBookFrame *frame = fb->GetFrameAtTime(animData.PreviewTime);
        if (frame && !frame->TexturePath.IsEmpty())
        {
            frameTex = GetOrLoadAnimTexture(animData, frame->TexturePath);
            if (frameTex && frameTex->GetRendererID() != 0)
            {
                frameUV = frame->UVRect;
                hasFrame = true;
            }
        }
    }

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    if (avail.y < 80.0f)
        avail.y = 80.0f;

    TERef<Framebuffer> previewFB;
    {
        TELockGuard<TEMutex> lock(animData.PreviewMutex);
        animData.PreviewActive = true;
        animData.PreviewDrawnSinceRender = true;
        animData.PendingPreviewW = Max(64u, static_cast<uint32>(avail.x));
        animData.PendingPreviewH = Max(64u, static_cast<uint32>(avail.y));
        animData.CachedFrameTex = frameTex;
        animData.CachedFrameUV = frameUV;
        animData.CachedHasFrame = hasFrame;
        if (animData.PreviewViewport)
            previewFB = animData.PreviewViewport->GetFramebuffer();
    }

    const uintptr_t texId = previewFB ? previewFB->GetColorAttachmentRendererID() : 0;
    TEVector2 canvasPos(0.0f, 0.0f);
    if (texId != 0)
    {
        const bool flipY =
            (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
        const TEVector2 uv0 = flipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
        const TEVector2 uv1 = flipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
        TimeGUI::Image(TECast<TimeGUITextureID>(texId), avail, uv0, uv1);
        const TEVector4 r = TimeGUI::GetItemRect();
        canvasPos = TEVector2(r.x, r.y);
    }
    else
    {
        TimeGUI::InvisibleButton("##AnimPreviewCanvas", avail);
        const TEVector4 r = TimeGUI::GetItemRect();
        canvasPos = TEVector2(r.x, r.y);
    }

    TimeGUIDrawList dl = TimeGUI::GetDrawList();
    TEString stateLabel = "State: " + animData.CurrentPreviewState;
    dl.AddText(TEVector2(canvasPos.x + 10.0f, canvasPos.y + 8.0f), stateLabel, TEColor(0.40f, 0.92f, 1.0f, 1.0f));

    if (!hasFrame)
    {
        const char *hint = (activeNode && !activeNode->AnimationAssetPath.IsEmpty()) ? "FlipBook not found on disk"
                                                                                     : "No FlipBook assigned";
        TEVector2 textSize = TimeGUI::CalcTextSize(hint);
        TEVector2 textPos(canvasPos.x + (avail.x - textSize.x) * 0.5f, canvasPos.y + (avail.y - textSize.y) * 0.5f);
        dl.AddText(textPos, hint, TEColor(0.55f, 0.60f, 0.68f, 1.0f));
    }
}

static void AnimSMOnRender(AssetEditorTabComponent &tab)
{
    TEMap<TEString, TERef<AnimSMTabData>> &tabs = GetAnimSMTabs();
    TERef<AnimSMTabData> *found = tabs.Find(tab.AssetPath);
    if (!found || !*found)
        return;
    TERef<AnimSMTabData> animData = *found;

    uint32 vpW = 0;
    uint32 vpH = 0;
    TERef<Texture2D> frameTex;
    TEVector4 frameUV;
    bool hasFrame = false;
    bool shouldEvict = false;
    {
        TELockGuard<TEMutex> lock(animData->PreviewMutex);
        if (!animData->PreviewActive || animData->PendingPreviewW == 0 || animData->PendingPreviewH == 0)
            return;
        if (animData->PreviewDrawnSinceRender)
        {
            animData->PreviewDrawnSinceRender = false;
            animData->InactivePreviewTicks = 0;
        }
        else
        {
            if (++animData->InactivePreviewTicks >= 60u)
            {
                animData->PreviewViewport.Reset();
                animData->PreviewActive = false;
                animData->InactivePreviewTicks = 0;
                shouldEvict = true;
            }
            else
            {
                return;
            }
        }
        vpW = animData->PendingPreviewW;
        vpH = animData->PendingPreviewH;
        frameTex = animData->CachedFrameTex;
        frameUV = animData->CachedFrameUV;
        hasFrame = animData->CachedHasFrame;
    }
    const TEString vpId = "AnimSMPreview_" + tab.AssetPath;
    if (shouldEvict)
    {
        TENestedViewportManager::Get().DestroyViewport(vpId);
        return;
    }

    if (animData->PreviewViewport)
        animData->PreviewViewport->ReleaseRetiredFramebuffer();

    if (!animData->PreviewViewport)
    {
        animData->PreviewViewport = TENestedViewportManager::Get().GetViewport(vpId);
        if (!animData->PreviewViewport)
            animData->PreviewViewport = TENestedViewportManager::Get().CreateViewport(vpId, vpW, vpH);
    }
    if (animData->PreviewViewport)
        animData->PreviewViewport->Resize(vpW, vpH);
    if (!animData->PreviewRenderer)
        animData->PreviewRenderer = Renderer2D::Create();

    TERef<Framebuffer> fb = animData->PreviewViewport ? animData->PreviewViewport->GetFramebuffer() : nullptr;
    if (!fb || !animData->PreviewRenderer)
        return;

    fb->Bind();
    RenderCommand::SetViewport(0, 0, vpW, vpH);
    RenderCommand::SetClearColor(TEVector4(0.06f, 0.07f, 0.10f, 1.0f));
    RenderCommand::Clear();

    const float32 aspect = static_cast<float32>(vpW) / static_cast<float32>(vpH);
    const float32 halfH = 1.0f;
    const float32 halfW = halfH * aspect;
    const TEMatrix4 viewProj = TEMatrix4::Ortho(-halfW, halfW, -halfH, halfH, -10.0f, 10.0f);

    animData->PreviewRenderer->BeginFrame(viewProj);
    const TEColor gridCol(0.14f, 0.17f, 0.22f, 1.0f);
    for (float32 gx = -2.0f; gx <= 2.0f; gx += 0.25f)
        animData->PreviewRenderer->DrawLine(TEVector2(gx, -halfH), TEVector2(gx, halfH), 0.004f, gridCol);
    for (float32 gy = -1.0f; gy <= 1.0f; gy += 0.25f)
        animData->PreviewRenderer->DrawLine(TEVector2(-halfW, gy), TEVector2(halfW, gy), 0.004f, gridCol);

    if (hasFrame && frameTex)
    {
        const float32 quadSize = 1.35f;
        animData->PreviewRenderer->DrawQuadSubRect(TEVector2(0.0f, 0.0f), TEVector2(quadSize, quadSize), frameTex,
                                                   frameUV, TEColor::White());
    }

    animData->PreviewRenderer->EndFrame();
    fb->Unbind();
}

static void AnimSMOnDrawBottomRight(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    AnimSMTabData &animData = GetOrCreateAnimData(tab);

    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "State Manager");
    TimeGUI::Separator();

    // Compact row: [State Dropdown] [Edit] [+]
    const auto &order = animData.FSM->GetStateOrder();
    TimeGUI::BeginRow(6.0f);
    const float stateComboW = Max(96.0f, TimeGUI::GetRemainingRowWidth() - 98.0f);
    if (TimeGUI::BeginCombo("##StateDropdown", animData.SelectedState, UIDimension::Px(stateComboW)))
    {
        for (size_t i = 0; i < order.Num(); ++i)
        {
            const TEString &stName = order[i];
            bool isSelected = (stName == animData.SelectedState);
            TEString itemLabel = (stName == animData.FSM->GetEntryState()) ? (stName + " [Entry]") : stName;
            if (EditorUtils::SelectableArrowItem(itemLabel, isSelected))
            {
                animData.SelectedState = stName;
                animData.CurrentPreviewState = stName;
                animData.PreviewTime = 0.0f;
                animData.ShowEditState = false;
            }
        }
        TimeGUI::EndCombo();
    }
    if (TimeGUI::Button("Edit##EditSt"))
    {
        animData.ShowEditState = !animData.ShowEditState;
        animData.ShowAddState = false;
        animData.RenameStateBuf = animData.SelectedState;
    }
    if (EditorUtils::SuccessIconButton("##AddStBtn", "UI/AddIcon"))
    {
        animData.ShowAddState = !animData.ShowAddState;
        animData.ShowEditState = false;
    }
    TimeGUI::EndRow();

    // Inline Add State row
    if (animData.ShowAddState)
    {
        TimeGUI::BeginRow(6.0f);
        TimeGUI::InputText("##NewStateName", animData.NewStateName, "State name...");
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
                DualViewTrait::AppendOutputLog(state, "[FSM] Added state: " + trimmed);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        TimeGUI::EndRow();
    }

    // Inline Edit State row (Set Entry / Remove)
    if (animData.ShowEditState)
    {
        TimeGUI::BeginRow(6.0f);
        if (EditorUtils::PrimaryIconButton("Set Entry", "UI/PlayIcon"))
        {
            animData.FSM->SetEntryState(animData.SelectedState);
            DualViewTrait::AppendOutputLog(state, "[FSM] Entry state: " + animData.SelectedState);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            animData.ShowEditState = false;
        }
        if (order.Num() > 1 && EditorUtils::DangerIconButton("Remove", "UI/DeleteIcon"))
        {
            TEString removed = animData.SelectedState;
            animData.FSM->RemoveState(removed);
            DualViewTrait::AppendOutputLog(state, "[FSM] Removed state: " + removed);
            if (!animData.FSM->GetStateOrder().IsEmpty())
            {
                animData.SelectedState = animData.FSM->GetStateOrder()[0];
                if (animData.CurrentPreviewState == removed)
                    animData.CurrentPreviewState = animData.SelectedState;
            }
            animData.ShowEditState = false;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::EndRow();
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

        TimeGUI::BeginRow(8.0f);
        if (TimeGUI::DragFloat("Speed##StateSpd", &edited.PlaybackSpeed, 0.05f, 0.1f, 5.0f))
        {
            nodeChanged = true;
        }
        if (TimeGUI::Checkbox("Loop##StateLoop", &edited.Loop))
        {
            nodeChanged = true;
        }
        TimeGUI::EndRow();

        if (nodeChanged)
        {
            animData.FSM->AddState(edited);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
}

static AssetEditorDescriptorComponent BuildAnimSMEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "AnimationStateMachine";
    cfg.Category = "Animation";
    cfg.Description = "FSM-backed TScript animation state machine asset";
    cfg.IconKey = "Assets/Animation/AnimSMIcon";
    cfg.ReflectedClassName = "AnimationStateMachine";
    cfg.DefaultParentClassName = "AnimationStateMachine";
    cfg.HasPreview = true;
    cfg.UsesMultiPaneLayout = true;
    cfg.UsesECSTree = false;
    cfg.AllowClassDeclInCode = false;
    cfg.AllowTopLevelVarInCode = false;
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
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
    };
    cfg.SaveSourceFn = &SaveAnimSMSource;
    cfg.OnInitVariablesFn = &AnimSMOnInitVariables;
    cfg.OnVariablesChangedFn = &AnimSMOnVariablesChanged;
    cfg.OnDrawPreviewFn = &AnimSMOnDrawPreview;
    cfg.OnDrawBottomRightFn = &AnimSMOnDrawBottomRight;
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Animation/AnimSMIcon", min, max); };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnRenderFn = &AnimSMOnRender;
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        TEMap<TEString, TERef<AnimSMTabData>> &tabs = GetAnimSMTabs();
        if (TERef<AnimSMTabData> *found = tabs.Find(assetPath); found && *found)
        {
            TELockGuard<TEMutex> lock((*found)->PreviewMutex);
            (*found)->PreviewActive = false;
            (*found)->CachedFrameTex.Reset();
            (*found)->PreviewViewport.Reset();
            (*found)->PreviewRenderer.Reset();
        }
        TENestedViewportManager::Get().DestroyViewport("AnimSMPreview_" + assetPath);
        tabs.Remove(assetPath);
    };
    return desc;
}

static struct AnimSMKnownFunctionsRegistrar
{
    AnimSMKnownFunctionsRegistrar() { TScriptGraphModel::RegisterKnownFunction("SetState"); }
} s_AnimSMKnownFunctionsRegistrar;

TE_REGISTER_ASSET_EDITOR_EXT(AnimationStateMachine, BuildAnimSMEditorDesc)

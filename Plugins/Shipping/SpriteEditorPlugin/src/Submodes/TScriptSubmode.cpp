#include "TScriptSubmode.hpp"
#include "Utils/TEFileSystem.hpp"

TScriptSubmode::TScriptSubmode()
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
    PopulateReflectedCompletions();
    RefreshTemplates();
    if (!m_Templates.IsEmpty())
    {
        LoadTemplateByIndex(0);
    }
    else
    {
        m_CodeEditor.SetText(
            "// Sprite TScript\n"
            "on_init() {\n"
            "    width = 32\n"
            "    height = 32\n"
            "    total_frames = 1\n"
            "}\n\n"
            "on_draw(frame, time) {\n"
            "    clear(bg_color)\n"
            "}\n");
        CompileAndEvaluate();
    }
}

void TScriptSubmode::OnEnter(SpriteMode * /*mode*/)
{
    PopulateReflectedCompletions();
    RefreshTemplates();
    m_Dirty = true;
}

void TScriptSubmode::OnUpdate(float dt, SpriteMode * /*mode*/)
{
    if (m_Playing && !m_ShowFullSheet && m_Host.GetTotalFrames() > 1 && m_Host.GetFPS() > 0.0f)
    {
        m_AnimTime += dt;
        int32 nextFrame = TECast<int32>(m_AnimTime * m_Host.GetFPS());
        if (m_Loop)
            nextFrame = nextFrame % m_Host.GetTotalFrames();
        else
            nextFrame = Min(nextFrame, m_Host.GetTotalFrames() - 1);
        if (nextFrame != m_CurrentFrame)
        {
            m_CurrentFrame = nextFrame;
            m_Dirty = true;
        }
    }

    if (m_Dirty && m_Host.IsValid())
    {
        m_Host.EvaluateFrame(m_CurrentFrame, m_AnimTime, m_ShowFullSheet);
        m_Dirty = false;
    }
}

void TScriptSubmode::OnTimeGUIRender(SpriteEditorLayer * /*layer*/, SpriteMode * /*mode*/)
{
    const float availW = TimeGUI::GetContentRegionAvail().x;
    const float leftW = Max(260.0f, availW * 0.57f);

    TimeGUI::BeginChild("##TScriptLeftCol", TEVector2(leftW, 0), true);
    DrawToolbar();
    TimeGUI::Separator();

    const float logH = m_ShowDiagnostics ? 130.0f : 26.0f;
    const float editorH = Max(120.0f, TimeGUI::GetContentRegionAvail().y - logH - 6.0f);
    TimeGUI::BeginChild("##TScriptEditorPane", TEVector2(0, editorH), false);
    m_CodeEditor.DrawSelf();
    TimeGUI::EndChild();

    DrawDiagnosticsPane(logH);
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    TimeGUI::BeginChild("##TScriptRightCol", TEVector2(0, 0), true);
    DrawPreviewPane();
    TimeGUI::Separator();
    DrawTimelineStrip();
    TimeGUI::Separator();
    DrawVariablesPane();
    TimeGUI::EndChild();
}

void TScriptSubmode::OnExit(SpriteMode * /*mode*/) {}

bool TScriptSubmode::OnShortcut(const TEString &shortcutId, SpriteMode * /*mode*/)
{
    if (shortcutId == "Sprite.CompileTScript")
    {
        CompileAndEvaluate();
        return true;
    }
    return false;
}

bool TScriptSubmode::CompileAndEvaluate()
{
    const TEString src = m_CodeEditor.GetText();
    m_CodeEditor.ClearDiagnostics();
    m_CodeEditor.ClearErrorMarkers();

    const bool ok = m_Host.Compile(src);
    if (!ok)
    {
        const auto &errs = m_Host.GetErrors();
        TEArray<CodeDiagnostic> diags;
        for (size_t i = 0; i < errs.Num(); ++i)
        {
            CodeDiagnostic d;
            d.Line = Max(1, m_Host.GetErrorLine());
            d.Message = errs[i];
            diags.Add(d);
        }
        m_CodeEditor.SetDiagnostics(diags);
        if (!errs.IsEmpty())
            m_CodeEditor.SetErrorMarker(Max(1, m_Host.GetErrorLine()), errs[0]);
        return false;
    }

    m_CurrentFrame = Clamp(m_CurrentFrame, 0, Max(0, m_Host.GetTotalFrames() - 1));
    m_Host.EvaluateFrame(m_CurrentFrame, m_AnimTime, m_ShowFullSheet);
    m_Dirty = false;
    return true;
}

void TScriptSubmode::PopulateReflectedCompletions()
{
    TEArray<CodeCompletionItem> items;
    const TEArray<TEString> methods = SpriteTScriptHost::GetReflectedMethodNames();
    for (size_t i = 0; i < methods.Num(); ++i)
    {
        CodeCompletionItem item;
        item.Label = methods[i];
        item.InsertText = methods[i] + "()";
        item.Detail = "SpriteEditorUtils";
        item.Kind = ECodeCompletionKind::Function;
        items.Add(item);
    }
    const auto &vars = m_Host.GetVariables();
    for (size_t i = 0; i < vars.Num(); ++i)
    {
        CodeCompletionItem item;
        item.Label = vars[i].Name;
        item.InsertText = vars[i].Name;
        item.Detail = vars[i].TypeName;
        item.Kind = ECodeCompletionKind::Property;
        items.Add(item);
    }
    m_CodeEditor.SetExtraCompletions(items);
}

void TScriptSubmode::RefreshTemplates()
{
    m_Templates = SpriteTScriptHost::DiscoverTemplates();
}

void TScriptSubmode::LoadTemplateByIndex(int32 idx)
{
    if (idx < 0 || idx >= TECast<int32>(m_Templates.Num()))
        return;
    m_ActiveTemplateIdx = idx;
    TEString content = TEFileSystem::ReadAllText(m_Templates[TECast<size_t>(idx)].FilePath);
    if (!content.IsEmpty())
    {
        m_CodeEditor.SetText(content);
        CompileAndEvaluate();
    }
}

void TScriptSubmode::DrawToolbar()
{
    if (TimeGUI::Button("Compile", TEVector2(76, 26)))
        CompileAndEvaluate();
    TimeGUI::SameLine();

    TimeGUI::SetNextItemWidth(190.0f);
    if (TimeGUI::BeginCombo("##TScriptTemplate",
                            (m_ActiveTemplateIdx >= 0 && m_ActiveTemplateIdx < TECast<int32>(m_Templates.Num()))
                                ? m_Templates[TECast<size_t>(m_ActiveTemplateIdx)].DisplayName.c_str()
                                : "Templates..."))
    {
        for (int32 i = 0; i < TECast<int32>(m_Templates.Num()); ++i)
        {
            bool sel = (i == m_ActiveTemplateIdx);
            if (TimeGUI::Selectable(m_Templates[TECast<size_t>(i)].DisplayName.c_str(), sel))
                LoadTemplateByIndex(i);
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    TimeGUI::Checkbox("9-Slice", &m_ShowNineSlice);
    TimeGUI::SameLine();
    if (TimeGUI::Checkbox("Sheet", &m_ShowFullSheet))
        m_Dirty = true;
}

void TScriptSubmode::DrawDiagnosticsPane(float height)
{
    TimeGUI::BeginChild("##TScriptDiagPane", TEVector2(0, height), true);
    if (TimeGUI::Selectable(m_ShowDiagnostics ? "v Output / Diagnostics" : "> Output / Diagnostics"))
        m_ShowDiagnostics = !m_ShowDiagnostics;

    if (m_ShowDiagnostics)
    {
        const auto &errs = m_Host.GetErrors();
        if (errs.IsEmpty())
        {
            TimeGUI::TextColored(TEVector4(0.35f, 0.90f, 0.50f, 1.0f),
                                 m_Host.IsValid() ? "Compiled cleanly (0 errors)." : "Not compiled yet.");
        }
        else
        {
            for (size_t i = 0; i < errs.Num(); ++i)
                TimeGUI::TextColored(TEVector4(1.0f, 0.42f, 0.42f, 1.0f), "%s", errs[i].c_str());
        }
    }
    TimeGUI::EndChild();
}

void TScriptSubmode::DrawPreviewPane()
{
    const float previewH = Max(160.0f, TimeGUI::GetContentRegionAvail().y * 0.46f);
    TimeGUI::BeginChild("##TScriptPreviewPane", TEVector2(0, previewH), true);
    TEVector2 pos = TimeGUI::GetCursorScreenPos();
    TEVector2 size = TimeGUI::GetContentRegionAvail();

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(pos, TEVector2(pos.x + size.x, pos.y + size.y), true);
    dl.AddRectFilled(pos, TEVector2(pos.x + size.x, pos.y + size.y), TIMEGUI_COL32(20, 20, 26, 255));

    const int32 bufW = Max(1, m_Host.GetBufferWidth());
    const int32 bufH = Max(1, m_Host.GetBufferHeight());
    const float rawScale = Min((size.x - 16.0f) / TECast<float>(bufW), (size.y - 16.0f) / TECast<float>(bufH));
    const float scale = (rawScale >= 1.0f) ? Floor(rawScale) : Max(0.05f, rawScale);
    const float drawW = Max(1.0f, TECast<float>(bufW) * scale);
    const float drawH = Max(1.0f, TECast<float>(bufH) * scale);
    const TEVector2 origin(Floor(pos.x + (size.x - drawW) * 0.5f), Floor(pos.y + (size.y - drawH) * 0.5f));

    const float chk = Max(6.0f, 12.0f);
    for (float y = 0.0f; y < drawH; y += chk)
    {
        for (float x = 0.0f; x < drawW; x += chk)
        {
            const bool even = ((TECast<int32>(x / chk) + TECast<int32>(y / chk)) % 2) == 0;
            dl.AddRectFilled(TEVector2(origin.x + x, origin.y + y),
                             TEVector2(origin.x + Min(x + chk, drawW), origin.y + Min(y + chk, drawH)),
                             even ? TIMEGUI_COL32(34, 34, 42, 255) : TIMEGUI_COL32(46, 46, 56, 255));
        }
    }

    const TEArray<TEVector4> &pixels = m_Host.GetPixelBuffer();
    const bool useCrispRects = (!m_ShowFullSheet && scale >= 2.0f && (bufW * bufH) <= 16384 &&
                                pixels.Num() >= TECast<size_t>(bufW) * TECast<size_t>(bufH));
    if (useCrispRects)
    {
        for (int32 py = 0; py < bufH; ++py)
        {
            const float ry = origin.y + TECast<float>(py) * scale;
            const size_t rowBase = TECast<size_t>(py) * TECast<size_t>(bufW);
            for (int32 px = 0; px < bufW; ++px)
            {
                const TEVector4 &c = pixels[rowBase + TECast<size_t>(px)];
                if (c.w <= 0.005f)
                    continue;
                const float rx = origin.x + TECast<float>(px) * scale;
                const unsigned int col32 = TIMEGUI_COL32(
                    TECast<int32>(Clamp(c.x, 0.0f, 1.0f) * 255.0f + 0.5f),
                    TECast<int32>(Clamp(c.y, 0.0f, 1.0f) * 255.0f + 0.5f),
                    TECast<int32>(Clamp(c.z, 0.0f, 1.0f) * 255.0f + 0.5f),
                    TECast<int32>(Clamp(c.w, 0.0f, 1.0f) * 255.0f + 0.5f));
                dl.AddRectFilled(TEVector2(rx, ry), TEVector2(rx + scale, ry + scale), col32);
            }
        }
    }
    else if (TERef<Texture2D> tex = m_Host.GetOrUploadTexture())
    {
        dl.AddImage((void *)tex->GetRendererID(), origin, TEVector2(origin.x + drawW, origin.y + drawH));
    }

    if (m_ShowNineSlice && !m_ShowFullSheet)
    {
        const SpriteNineSliceMargins m = m_Host.GetNineSlice();
        const unsigned int sliceCol = TIMEGUI_COL32(250, 204, 21, 180);
        if (m.Left > 0)
        {
            float x = origin.x + TECast<float>(m.Left) * scale;
            dl.AddLine(TEVector2(x, origin.y), TEVector2(x, origin.y + drawH), sliceCol, 1.25f);
        }
        if (m.Right > 0)
        {
            float x = origin.x + drawW - TECast<float>(m.Right) * scale;
            dl.AddLine(TEVector2(x, origin.y), TEVector2(x, origin.y + drawH), sliceCol, 1.25f);
        }
        if (m.Top > 0)
        {
            float y = origin.y + TECast<float>(m.Top) * scale;
            dl.AddLine(TEVector2(origin.x, y), TEVector2(origin.x + drawW, y), sliceCol, 1.25f);
        }
        if (m.Bottom > 0)
        {
            float y = origin.y + drawH - TECast<float>(m.Bottom) * scale;
            dl.AddLine(TEVector2(origin.x, y), TEVector2(origin.x + drawW, y), sliceCol, 1.25f);
        }
    }

    dl.AddRect(origin, TEVector2(origin.x + drawW, origin.y + drawH), TIMEGUI_COL32(90, 96, 118, 255), 0.0f, 0, 1.0f);
    dl.PopClipRect();
    TimeGUI::EndChild();
}

void TScriptSubmode::DrawTimelineStrip()
{
    if (TimeGUI::Button(m_Playing ? "Pause" : "Play", TEVector2(56, 24)))
        m_Playing = !m_Playing;
    TimeGUI::SameLine();
    TimeGUI::Checkbox("Loop", &m_Loop);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(120.0f);
    int32 maxFrame = Max(0, m_Host.GetTotalFrames() - 1);
    if (TimeGUI::SliderInt("Frame", &m_CurrentFrame, 0, maxFrame))
        m_Dirty = true;
}

void TScriptSubmode::DrawVariablesPane()
{
    TimeGUI::TextColored(TEVector4(0.45f, 0.82f, 1.0f, 1.0f), "VARIABLES");

    TimeGUI::SetNextItemWidth(100.0f);
    TimeGUI::InputText("##NewVarName", m_NewVarName);
    TimeGUI::SameLine();
    const char *types[] = {"float", "int", "bool", "String", "Color", "Vector2"};
    TimeGUI::SetNextItemWidth(76.0f);
    TimeGUI::Combo("##NewVarType", &m_NewVarTypeIdx, types, 6);
    TimeGUI::SameLine();
    const char *containers[] = {"Single", "Array", "Set", "Map"};
    TimeGUI::SetNextItemWidth(72.0f);
    TimeGUI::Combo("##NewVarCont", &m_NewVarContIdx, containers, 4);
    TimeGUI::SameLine();
    if (TimeGUI::Button("+ Add", TEVector2(54, 22)) && !m_NewVarName.IsEmpty())
    {
        SpriteTScriptVariable v;
        v.Name = m_NewVarName;
        v.TypeName = types[Clamp(m_NewVarTypeIdx, 0, 5)];
        v.Container = TECast<TEContainerKind>(Clamp(m_NewVarContIdx, 0, 3));
        v.Category = "User";
        if (v.TypeName == "Color") v.Value = TScriptValue::Color(TEVector4(1, 1, 1, 1));
        else if (v.TypeName == "bool") v.Value = TScriptValue::Bool(false);
        else if (v.TypeName == "String") v.Value = TScriptValue::String("");
        else if (v.TypeName == "Vector2") v.Value = TScriptValue::Vec2(TEVector2(0, 0));
        else v.Value = TScriptValue::Number(0.0);
        m_Host.AddOrUpdateVariable(v);
        PopulateReflectedCompletions();
        m_Dirty = true;
    }

    TimeGUI::Separator();
    TimeGUI::BeginChild("##TScriptVarsScroll", TEVector2(0, 0), false);
    auto &vars = m_Host.GetVariables();
    for (int32 i = 0; i < TECast<int32>(vars.Num()); ++i)
    {
        auto &v = vars[TECast<size_t>(i)];
        TimeGUI::PushID(i);
        bool changed = false;
        if (v.TypeName == "Color")
        {
            changed = TimeGUI::ColorEdit4(v.Name.c_str(), (float *)&v.Value.vec4Val, TimeGUIColorEditFlags_AlphaBar);
        }
        else if (v.TypeName == "bool")
        {
            changed = TimeGUI::Checkbox(v.Name.c_str(), &v.Value.boolVal);
        }
        else if (v.TypeName == "int")
        {
            int32 iv = TECast<int32>(v.Value.numberVal);
            TimeGUI::SetNextItemWidth(140.0f);
            if (TimeGUI::DragInt(v.Name.c_str(), &iv, 1.0f))
            {
                v.Value.numberVal = TECast<double>(iv);
                changed = true;
            }
        }
        else if (v.TypeName == "String")
        {
            TimeGUI::SetNextItemWidth(140.0f);
            changed = TimeGUI::InputText(v.Name.c_str(), v.Value.stringVal);
        }
        else
        {
            float fv = TECast<float>(v.Value.numberVal);
            TimeGUI::SetNextItemWidth(140.0f);
            if (TimeGUI::DragFloat(v.Name.c_str(), &fv, 0.1f))
            {
                v.Value.numberVal = TECast<double>(fv);
                changed = true;
            }
        }

        if (changed)
        {
            m_Host.AddOrUpdateVariable(v);
            m_Dirty = true;
        }
        TimeGUI::PopID();
    }
    TimeGUI::EndChild();
}

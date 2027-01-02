#include "TScriptSubmode.hpp"
#include "TScriptInterpreter.hpp"
#include "Utils/TEFileSystem.hpp"

TScriptSubmode::TScriptSubmode()
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
    m_CodeEditor.SetValidationDebounceSeconds(0.35f);
    m_CodeEditor.OnTextChanged = [this](const TEString &) { m_Dirty = true; };
    m_CodeEditor.OnValidateRequested = [this](const TEString &) { CompileAndEvaluate(); };
    m_CodeEditor.OnBreakpointToggled = [](int line, bool enabled)
    { TScriptInterpreter::SetGlobalBreakpoint("SpriteTScript", line, enabled); };
    m_CodeEditor.OnLineClicked = [this](int line)
    {
        const auto &diags = m_CodeEditor.GetDiagnostics();
        for (size_t i = 0; i < diags.Num(); ++i)
        {
            if (diags[i].Line == line)
            {
                m_ShowDiagnostics = true;
                break;
            }
        }
    };
    PopulateReflectedCompletions();
    RefreshTemplates();
    if (!m_Templates.IsEmpty())
    {
        LoadTemplateByIndex(0);
    }
    else
    {
        m_CodeEditor.SetText("// Sprite TScript\n"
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
    const float availW = TimeGUI::GetAvailableRegion().x;
    const float leftW = Max(260.0f, availW * 0.57f);

    TimeGUI::BeginRow(6.0f);
    TimeGUI::BeginPanel("##TScriptLeftCol", TEVector2(leftW, 0.0f), true);
    DrawToolbar();
    TimeGUI::Separator();

    const float logH = m_ShowDiagnostics ? 130.0f : 26.0f;
    const float editorH = Max(120.0f, TimeGUI::GetAvailableRegion().y - logH - 6.0f);
    TimeGUI::BeginPanel("##TScriptEditorPane", TEVector2(0.0f, editorH), false);
    m_CodeEditor.DrawSelf();
    TimeGUI::EndPanel();

    DrawDiagnosticsPane(logH);
    TimeGUI::EndPanel();

    TimeGUI::BeginPanel("##TScriptRightCol", TEVector2(0.0f, 0.0f), true);
    DrawPreviewPane();
    TimeGUI::Separator();
    DrawTimelineStrip();
    TimeGUI::Separator();
    DrawVariablesPane();
    TimeGUI::EndPanel();
    TimeGUI::EndRow();
}

void TScriptSubmode::OnExit(SpriteMode * /*mode*/) {}

bool TScriptSubmode::OnShortcut(const TEString &shortcutId, SpriteMode * /*mode*/)
{
    if (m_CodeEditor.IsFocused() && m_CodeEditor.OnShortcut(shortcutId))
        return true;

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

void TScriptSubmode::RefreshTemplates() { m_Templates = SpriteTScriptHost::DiscoverTemplates(); }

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

static ButtonConfig MakeTScriptSemanticButton(const TEColor &tint, const TEVector2 &size)
{
    const UITheme theme = TimeGUI::GetTheme();
    ButtonConfig cfg;
    cfg.Width = UIDimension::Px(size.x);
    cfg.Height = UIDimension::Px(size.y);
    cfg.NormalBg = TEColor(tint.r * 0.24f + theme.WidgetBase.r * 0.76f, tint.g * 0.24f + theme.WidgetBase.g * 0.76f,
                           tint.b * 0.24f + theme.WidgetBase.b * 0.76f, 0.96f);
    cfg.HoveredBg = TEColor(tint.r * 0.40f + theme.WidgetHover.r * 0.60f, tint.g * 0.40f + theme.WidgetHover.g * 0.60f,
                            tint.b * 0.40f + theme.WidgetHover.b * 0.60f, 1.0f);
    cfg.ActiveBg = TEColor(tint.r * 0.56f + theme.WidgetActive.r * 0.44f, tint.g * 0.56f + theme.WidgetActive.g * 0.44f,
                           tint.b * 0.56f + theme.WidgetActive.b * 0.44f, 1.0f);
    cfg.TextColor = TEColor::White();
    return cfg;
}

void TScriptSubmode::DrawToolbar()
{
    const UITheme theme = TimeGUI::GetTheme();
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("Compile", MakeTScriptSemanticButton(theme.Accent, TEVector2(76.0f, 26.0f))))
        CompileAndEvaluate();

    TEArray<TEString> templateNames;
    for (int32 i = 0; i < TECast<int32>(m_Templates.Num()); ++i)
        templateNames.Add(m_Templates[TECast<size_t>(i)].DisplayName);

    int32 selectedIdx = m_ActiveTemplateIdx;
    if (!templateNames.IsEmpty() && TimeGUI::Combo("##TScriptTemplate", &selectedIdx, templateNames))
        LoadTemplateByIndex(selectedIdx);

    TimeGUI::Checkbox("9-Slice", &m_ShowNineSlice);
    if (TimeGUI::Checkbox("Sheet", &m_ShowFullSheet))
        m_Dirty = true;
    TimeGUI::EndRow();
}

void TScriptSubmode::DrawDiagnosticsPane(float height)
{
    TimeGUI::BeginPanel("##TScriptDiagPane", TEVector2(0.0f, height), true);
    if (TimeGUI::Selectable(m_ShowDiagnostics ? "v Output / Diagnostics" : "> Output / Diagnostics"))
        m_ShowDiagnostics = !m_ShowDiagnostics;

    if (m_ShowDiagnostics)
    {
        const UITheme theme = TimeGUI::GetTheme();
        const auto &errs = m_Host.GetErrors();
        if (errs.IsEmpty())
        {
            TimeGUI::TextColored(theme.Success,
                                 m_Host.IsValid() ? "Compiled cleanly (0 errors)." : "Not compiled yet.");
        }
        else
        {
            for (size_t i = 0; i < errs.Num(); ++i)
                TimeGUI::TextColored(theme.Error, errs[i]);
        }
    }
    TimeGUI::EndPanel();
}

void TScriptSubmode::DrawPreviewPane()
{
    const float previewH = Max(160.0f, TimeGUI::GetAvailableRegion().y * 0.46f);
    TimeGUI::BeginPanel("##TScriptPreviewPane", TEVector2(0.0f, previewH), true);
    TEVector2 avail = TimeGUI::GetAvailableRegion();
    TimeGUI::InvisibleButton("##TScriptPreviewCanvas", TEVector2(Max(1.0f, avail.x), Max(1.0f, avail.y)));
    TEVector4 rect = TimeGUI::GetItemRect();
    TEVector2 pos(rect.x, rect.y);
    TEVector2 size(Max(1.0f, rect.z), Max(1.0f, rect.w));

    TimeGUIDrawList dl = TimeGUI::GetDrawList();
    dl.PushClipRect(pos, TEVector2(pos.x + size.x, pos.y + size.y));
    dl.AddRectFilled(pos, TEVector2(pos.x + size.x, pos.y + size.y), TEColor::FromRGBA8(20, 20, 26, 255));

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
                             even ? TEColor::FromRGBA8(34, 34, 42, 255) : TEColor::FromRGBA8(46, 46, 56, 255));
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
                const TEColor col(Clamp(c.x, 0.0f, 1.0f), Clamp(c.y, 0.0f, 1.0f), Clamp(c.z, 0.0f, 1.0f),
                                  Clamp(c.w, 0.0f, 1.0f));
                dl.AddRectFilled(TEVector2(rx, ry), TEVector2(rx + scale, ry + scale), col);
            }
        }
    }
    else if (TERef<Texture2D> tex = m_Host.GetOrUploadTexture())
    {
        dl.AddImage(tex->GetRendererID(), origin, TEVector2(origin.x + drawW, origin.y + drawH));
    }

    if (m_ShowNineSlice && !m_ShowFullSheet)
    {
        const SpriteNineSliceMargins m = m_Host.GetNineSlice();
        const TEColor sliceCol = TEColor::FromRGBA8(250, 204, 21, 180);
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

    dl.AddRect(origin, TEVector2(origin.x + drawW, origin.y + drawH), TEColor::FromRGBA8(90, 96, 118, 255), 0.0f, 1.0f);
    dl.PopClipRect();
    TimeGUI::EndPanel();
}

void TScriptSubmode::DrawTimelineStrip()
{
    const UITheme theme = TimeGUI::GetTheme();
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button(m_Playing ? "Pause" : "Play",
                        MakeTScriptSemanticButton(m_Playing ? theme.Warning : theme.Success, TEVector2(56.0f, 24.0f))))
        m_Playing = !m_Playing;
    TimeGUI::Checkbox("Loop", &m_Loop);
    int32 maxFrame = Max(0, m_Host.GetTotalFrames() - 1);
    if (TimeGUI::SliderInt("Frame", &m_CurrentFrame, 0, maxFrame))
        m_Dirty = true;
    TimeGUI::EndRow();
}

void TScriptSubmode::DrawVariablesPane()
{
    TimeGUI::TextColored(TEColor(0.45f, 0.82f, 1.0f, 1.0f), "VARIABLES");

    TimeGUI::BeginRow(4.0f);
    TimeGUI::InputText("##NewVarName", m_NewVarName);
    TEArray<TEString> types = {"float", "int", "bool", "String", "Color", "Vector2"};
    TimeGUI::Combo("##NewVarType", &m_NewVarTypeIdx, types);
    TEArray<TEString> containers = {"Single", "Array", "Set", "Map"};
    TimeGUI::Combo("##NewVarCont", &m_NewVarContIdx, containers);
    if (TimeGUI::Button("+ Add", MakeTScriptSemanticButton(TimeGUI::GetTheme().Success, TEVector2(54.0f, 22.0f))) &&
        !m_NewVarName.IsEmpty())
    {
        SpriteTScriptVariable v;
        v.Name = m_NewVarName;
        v.TypeName = types[Clamp(m_NewVarTypeIdx, 0, 5)];
        v.Container = TECast<TEContainerKind>(Clamp(m_NewVarContIdx, 0, 3));
        v.Category = "User";
        if (v.TypeName == "Color")
            v.Value = TScriptValue::Color(TEVector4(1, 1, 1, 1));
        else if (v.TypeName == "bool")
            v.Value = TScriptValue::Bool(false);
        else if (v.TypeName == "String")
            v.Value = TScriptValue::String("");
        else if (v.TypeName == "Vector2")
            v.Value = TScriptValue::Vec2(TEVector2(0, 0));
        else
            v.Value = TScriptValue::Number(0.0);
        m_Host.AddOrUpdateVariable(v);
        PopulateReflectedCompletions();
        m_Dirty = true;
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();
    TimeGUI::BeginPanel("##TScriptVarsScroll", TEVector2(0.0f, 0.0f), false);
    auto &vars = m_Host.GetVariables();
    for (int32 i = 0; i < TECast<int32>(vars.Num()); ++i)
    {
        auto &v = vars[TECast<size_t>(i)];
        TimeGUI::PushID(i);
        bool changed = false;
        if (v.TypeName == "Color")
        {
            TEColor col(v.Value.vec4Val.x, v.Value.vec4Val.y, v.Value.vec4Val.z, v.Value.vec4Val.w);
            if (TimeGUI::ColorEdit4(v.Name, col))
            {
                v.Value.vec4Val = TEVector4(col.r, col.g, col.b, col.a);
                changed = true;
            }
        }
        else if (v.TypeName == "bool")
        {
            changed = TimeGUI::Checkbox(v.Name, &v.Value.boolVal);
        }
        else if (v.TypeName == "int")
        {
            int32 iv = TECast<int32>(v.Value.numberVal);
            if (TimeGUI::DragInt(v.Name, &iv, 1.0f))
            {
                v.Value.numberVal = TECast<double>(iv);
                changed = true;
            }
        }
        else if (v.TypeName == "String")
        {
            TEString buf = v.Value.AsString();
            if (TimeGUI::InputText(v.Name, buf))
            {
                v.Value.SetString(TEMove(buf));
                changed = true;
            }
        }
        else
        {
            float fv = TECast<float>(v.Value.numberVal);
            if (TimeGUI::DragFloat(v.Name, &fv, 0.1f))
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
    TimeGUI::EndPanel();
}

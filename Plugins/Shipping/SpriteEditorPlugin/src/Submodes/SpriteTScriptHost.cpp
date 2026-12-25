#include "SpriteTScriptHost.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "TScriptReflectionSync.hpp"
#include "Utils/TEFileSystem.hpp"

SpriteTScriptHost::SpriteTScriptHost()
{
    SpriteEditorUtils::EnsureRegistered();
    m_NineSlice = SpriteEditorUtils::ComputeDefaultNineSlice(32, 32, 4);
    SeedDefaultVariables();
    m_Buffer.Resize(TECast<size_t>(m_Width) * TECast<size_t>(m_Height), m_BgColor);
}

TEArray<TEString> SpriteTScriptHost::GetReflectedMethodNames()
{
    SpriteEditorUtils::EnsureRegistered();
    TEArray<TEString> names;
    if (const TEClass *cls = TEReflectionRegistry::Get().FindClass("SpriteEditorUtils"))
    {
        const auto &methods = cls->GetMethods();
        for (size_t i = 0; i < methods.Num(); ++i)
            names.Add(methods[i].Name);
    }
    return names;
}

TEArray<SpriteTScriptTemplateEntry> SpriteTScriptHost::DiscoverTemplates()
{
    TEArray<SpriteTScriptTemplateEntry> out;
    const TEArray<TEString> relDirs = {
        "Plugins/Shipping/SpriteEditorPlugin/Resources/TScriptSamples",
        "Resources/Templates/SpriteTScript"
    };

    TEString prefix = "";
    for (int32 depth = 0; depth < 7; ++depth)
    {
        for (size_t d = 0; d < relDirs.Num(); ++d)
        {
            TEString dir = prefix + relDirs[d];
            if (!TEFileSystem::Exists(dir))
                continue;
            TEArray<TEString> files = TEFileSystem::GetFiles(dir, ".tscript", false);
            for (size_t f = 0; f < files.Num(); ++f)
            {
                SpriteTScriptTemplateEntry entry;
                entry.FilePath = files[f];
                TEString base = files[f].GetStem();
                entry.Id = base;
                entry.DisplayName = base;
                entry.Category = base.StartsWith("Mannequin_") ? "Mannequin"
                               : (base.StartsWith("Icon_") ? "Icons" : "General");
                out.Add(entry);
            }
        }
        if (!out.IsEmpty())
            return out;
        prefix += "../";
    }
    return out;
}

bool SpriteTScriptHost::Compile(const TEString &source, const TEString &assetPath)
{
    m_Errors.Clear();
    m_Source = source;
    m_Valid = false;

    TScriptLexer lexer(source);
    TEArray<TScriptToken> tokens = lexer.Tokenize();

    TScriptParseOptions opts;
    opts.AllowClassDecl = false;
    opts.AllowTopLevelVar = false;
    TScriptParser parser(TEMove(tokens), opts);
    m_Program = parser.ParseProgram();
    if (parser.HasError())
    {
        m_ErrorLine = parser.GetErrorLine();
        m_Errors.Add(parser.GetError());
        return false;
    }

    TScriptReflectionSync::RegisterProgram(m_Program, assetPath);
    m_Interpreter.LoadProgram(m_Program);
    m_Interpreter.BindObject(this, "SpriteEditorUtils");

    PushVariablesToInterpreter();
    SpriteEditorUtils::SetActiveHost(this);
    if (m_Interpreter.HasFunction("on_init"))
    {
        m_Interpreter.CallFunction("on_init");
        if (m_Interpreter.HasError())
        {
            SpriteEditorUtils::SetActiveHost(nullptr);
            m_Errors.Add(m_Interpreter.GetRuntimeError());
            return false;
        }
    }
    SpriteEditorUtils::SetActiveHost(nullptr);
    PullVariablesFromInterpreter();
    m_Valid = true;
    return true;
}

bool SpriteTScriptHost::EvaluateFrame(int32 frameIdx, float timeSec, bool fullSheet)
{
    if (!m_Valid)
        return false;

    SyncHostFieldsFromVariables();
    m_Frame = Clamp(frameIdx, 0, Max(0, m_TotalFrames - 1));
    m_Time = timeSec;
    m_CellOffsetX = 0;
    m_CellOffsetY = 0;
    m_TransformStack.Clear();
    m_CurrentTransform = SpriteTScriptTransform2D{};

    if (fullSheet)
    {
        m_BufWidth = Max(4, m_Width * Max(1, m_Cols));
        m_BufHeight = Max(4, m_Height * Max(1, m_Rows));
    }
    else
    {
        m_BufWidth = Max(4, m_Width);
        m_BufHeight = Max(4, m_Height);
    }

    SpriteEditorUtils::ClearPixelBuffer(m_Buffer, m_BufWidth, m_BufHeight, m_BgColor);
    SpriteEditorUtils::SetActiveHost(this);

    auto EvalOne = [&](int32 f, float t)
    {
        m_Frame = f;
        m_Time = t;
        m_Interpreter.SetGlobal("frame", TScriptValue::Number(f));
        m_Interpreter.SetGlobal("time", TScriptValue::Number(t));
        if (m_Interpreter.HasFunction("on_draw"))
        {
            TEArray<TScriptValue> args;
            args.Add(TScriptValue::Number(f));
            args.Add(TScriptValue::Number(t));
            m_Interpreter.CallFunction("on_draw", TESpan<const TScriptValue>(args.Data(), args.Num()));
        }
    };

    if (fullSheet)
    {
        const int32 total = Max(1, m_TotalFrames);
        for (int32 f = 0; f < total; ++f)
        {
            int32 col = f % Max(1, m_Cols);
            int32 row = f / Max(1, m_Cols);
            if (row >= Max(1, m_Rows))
                break;
            SetActiveCell(col, row);
            EvalOne(f, TECast<float>(f) / Max(1.0f, m_FPS));
            ResetActiveCell();
        }
    }
    else
    {
        EvalOne(m_Frame, m_Time);
    }

    if (m_Interpreter.HasFunction("on_post_process"))
        m_Interpreter.CallFunction("on_post_process");

    SpriteEditorUtils::SetActiveHost(nullptr);

    if (m_Interpreter.HasError())
    {
        m_Errors.Add(m_Interpreter.GetRuntimeError());
        return false;
    }

    m_TextureDirty = true;
    return true;
}

TERef<Texture2D> SpriteTScriptHost::GetOrUploadTexture()
{
    if (m_BufWidth <= 0 || m_BufHeight <= 0 || m_Buffer.IsEmpty())
        return m_PreviewTexture;

    if (!m_PreviewTexture)
        m_PreviewTexture = CreateRef<Texture2D>();

    if (m_TextureDirty)
    {
        TEArray<uint8> packed;
        SpriteEditorUtils::PackRGBA8(m_Buffer, packed);
        m_PreviewTexture->SetFilterMode(TextureFilterMode::Nearest);
        m_PreviewTexture->CreateFromMemory(TECast<uint32_t>(m_BufWidth), TECast<uint32_t>(m_BufHeight), 4,
                                           packed.Data());
        m_PreviewTexture->SetFilterMode(TextureFilterMode::Nearest);
        m_PreviewTexture->UpdateGPUParameters();
        m_TextureDirty = false;
    }
    return m_PreviewTexture;
}

void SpriteTScriptHost::SeedDefaultVariables()
{
    m_Variables.Clear();
    auto AddDef = [&](const TEString &name, const TEString &type, const TEString &cat, const TScriptValue &val)
    {
        SpriteTScriptVariable v;
        v.Name = name;
        v.TypeName = type;
        v.Category = cat;
        v.Value = val;
        v.IsDefault = true;
        m_Variables.Add(v);
    };

    AddDef("width", "int", "Canvas", TScriptValue::Number(32));
    AddDef("height", "int", "Canvas", TScriptValue::Number(32));
    AddDef("total_frames", "int", "Animation", TScriptValue::Number(8));
    AddDef("fps", "float", "Animation", TScriptValue::Number(12.0));
    AddDef("seed", "int", "General", TScriptValue::Number(1337));
    AddDef("cols", "int", "Sheet", TScriptValue::Number(4));
    AddDef("rows", "int", "Sheet", TScriptValue::Number(2));
    AddDef("slice_left", "int", "9-Slice", TScriptValue::Number(4));
    AddDef("slice_right", "int", "9-Slice", TScriptValue::Number(4));
    AddDef("slice_top", "int", "9-Slice", TScriptValue::Number(4));
    AddDef("slice_bottom", "int", "9-Slice", TScriptValue::Number(4));
    AddDef("bg_color", "Color", "Style", TScriptValue::Color(TEVector4(0, 0, 0, 0)));
    AddDef("outline_color", "Color", "Style", TScriptValue::Color(TEVector4(0.08f, 0.08f, 0.12f, 1.0f)));
}

void SpriteTScriptHost::AddOrUpdateVariable(const SpriteTScriptVariable &var)
{
    for (size_t i = 0; i < m_Variables.Num(); ++i)
    {
        if (m_Variables[i].Name == var.Name)
        {
            m_Variables[i] = var;
            m_Interpreter.SetGlobal(var.Name, var.Value);
            SyncHostFieldsFromVariables();
            return;
        }
    }
    m_Variables.Add(var);
    m_Interpreter.SetGlobal(var.Name, var.Value);
    SyncHostFieldsFromVariables();
}

void SpriteTScriptHost::RemoveVariable(const TEString &name)
{
    for (size_t i = 0; i < m_Variables.Num(); ++i)
    {
        if (m_Variables[i].Name == name && !m_Variables[i].IsDefault)
        {
            m_Variables.RemoveAt(i);
            return;
        }
    }
}

void SpriteTScriptHost::Clear(const TEVector4 &col)
{
    SpriteEditorUtils::ClearPixelBuffer(m_Buffer, m_BufWidth, m_BufHeight, col);
}

void SpriteTScriptHost::SetActiveCell(int32 col, int32 row)
{
    m_CellOffsetX = Clamp(col, 0, Max(0, m_Cols - 1)) * m_Width;
    m_CellOffsetY = Clamp(row, 0, Max(0, m_Rows - 1)) * m_Height;
}

void SpriteTScriptHost::ResetActiveCell()
{
    m_CellOffsetX = 0;
    m_CellOffsetY = 0;
}

void SpriteTScriptHost::SetPixel(int32 x, int32 y, const TEVector4 &col)
{
    const int32 px = x + TECast<int32>(m_CurrentTransform.Translate.x) + m_CellOffsetX;
    const int32 py = y + TECast<int32>(m_CurrentTransform.Translate.y) + m_CellOffsetY;
    if (px < 0 || px >= m_BufWidth || py < 0 || py >= m_BufHeight)
        return;
    m_Buffer[TECast<size_t>(py) * TECast<size_t>(m_BufWidth) + TECast<size_t>(px)] = col;
}

void SpriteTScriptHost::BlendPixelAt(int32 x, int32 y, const TEVector4 &col, float opacity, int32 mode)
{
    const int32 px = x + TECast<int32>(m_CurrentTransform.Translate.x) + m_CellOffsetX;
    const int32 py = y + TECast<int32>(m_CurrentTransform.Translate.y) + m_CellOffsetY;
    if (px < 0 || px >= m_BufWidth || py < 0 || py >= m_BufHeight)
        return;
    const size_t idx = TECast<size_t>(py) * TECast<size_t>(m_BufWidth) + TECast<size_t>(px);
    m_Buffer[idx] = SpriteEditorUtils::BlendPixel(m_Buffer[idx], col, opacity, mode);
}

TEVector4 SpriteTScriptHost::GetPixel(int32 x, int32 y) const
{
    const int32 px = x + m_CellOffsetX;
    const int32 py = y + m_CellOffsetY;
    if (px < 0 || px >= m_BufWidth || py < 0 || py >= m_BufHeight)
        return TEVector4(0, 0, 0, 0);
    return m_Buffer[TECast<size_t>(py) * TECast<size_t>(m_BufWidth) + TECast<size_t>(px)];
}

void SpriteTScriptHost::DrawLine(int32 x0, int32 y0, int32 x1, int32 y1, const TEVector4 &col, int32 thickness)
{
    x0 = Clamp(x0, -m_BufWidth * 2, m_BufWidth * 3);
    y0 = Clamp(y0, -m_BufHeight * 2, m_BufHeight * 3);
    x1 = Clamp(x1, -m_BufWidth * 2, m_BufWidth * 3);
    y1 = Clamp(y1, -m_BufHeight * 2, m_BufHeight * 3);
    thickness = Clamp(thickness, 1, 64);

    int32 dx = Abs(x1 - x0);
    int32 sx = (x0 < x1) ? 1 : -1;
    int32 dy = -Abs(y1 - y0);
    int32 sy = (y0 < y1) ? 1 : -1;
    int32 err = dx + dy;
    const int32 half = thickness / 2;
    int32 maxSteps = Max(1, (m_BufWidth + m_BufHeight) * 4 + 64);
    while (maxSteps-- > 0)
    {
        for (int32 oy = -half; oy <= half; ++oy)
            for (int32 ox = -half; ox <= half; ++ox)
                SetPixel(x0 + ox, y0 + oy, col);
        if (x0 == x1 && y0 == y1)
            break;
        int32 e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void SpriteTScriptHost::DrawRect(int32 x, int32 y, int32 w, int32 h, const TEVector4 &col, bool filled)
{
    if (w <= 0 || h <= 0)
        return;
    const int32 x0 = Clamp(x, 0, m_BufWidth);
    const int32 y0 = Clamp(y, 0, m_BufHeight);
    const int32 x1 = Clamp(x + w, 0, m_BufWidth);
    const int32 y1 = Clamp(y + h, 0, m_BufHeight);
    for (int32 py = y0; py < y1; ++py)
    {
        for (int32 px = x0; px < x1; ++px)
        {
            if (filled || px == x || px == x + w - 1 || py == y || py == y + h - 1)
                SetPixel(px, py, col);
        }
    }
}

void SpriteTScriptHost::DrawRoundedRect(int32 x, int32 y, int32 w, int32 h, float r, const TEVector4 &col, bool filled)
{
    if (w <= 0 || h <= 0)
        return;
    r = Clamp(r, 0.0f, TECast<float>(Min(w, h)) * 0.5f);
    const int32 x0 = Clamp(x, 0, m_BufWidth);
    const int32 y0 = Clamp(y, 0, m_BufHeight);
    const int32 x1 = Clamp(x + w, 0, m_BufWidth);
    const int32 y1 = Clamp(y + h, 0, m_BufHeight);
    for (int32 py = y0; py < y1; ++py)
    {
        for (int32 px = x0; px < x1; ++px)
        {
            float dx = 0.0f;
            float dy = 0.0f;
            if (px < x + r) dx = (x + r) - px;
            else if (px > x + w - 1 - r) dx = px - (x + w - 1 - r);
            if (py < y + r) dy = (y + r) - py;
            else if (py > y + h - 1 - r) dy = py - (y + h - 1 - r);
            float d = Sqrt(dx * dx + dy * dy);
            if (d <= r)
            {
                if (filled || d >= r - 1.0f || px == x || px == x + w - 1 || py == y || py == y + h - 1)
                    SetPixel(px, py, col);
            }
        }
    }
}

void SpriteTScriptHost::DrawEllipse(float cx, float cy, float rx, float ry, const TEVector4 &col, bool filled)
{
    if (rx <= 0.1f || ry <= 0.1f || rx > 4096.0f || ry > 4096.0f)
        return;
    const int32 minX = Clamp(TECast<int32>(cx - rx - 1.0f), 0, m_BufWidth - 1);
    const int32 maxX = Clamp(TECast<int32>(cx + rx + 1.0f), 0, m_BufWidth - 1);
    const int32 minY = Clamp(TECast<int32>(cy - ry - 1.0f), 0, m_BufHeight - 1);
    const int32 maxY = Clamp(TECast<int32>(cy + ry + 1.0f), 0, m_BufHeight - 1);
    for (int32 py = minY; py <= maxY; ++py)
    {
        for (int32 px = minX; px <= maxX; ++px)
        {
            float nx = (TECast<float>(px) - cx) / rx;
            float ny = (TECast<float>(py) - cy) / ry;
            float dist = nx * nx + ny * ny;
            if (dist <= 1.0f && (filled || dist >= 0.72f))
                SetPixel(px, py, col);
        }
    }
}

void SpriteTScriptHost::DrawNineSlice(int32 x, int32 y, int32 w, int32 h, int32 left, int32 right, int32 top,
                                      int32 bottom, const TEVector4 &fillCol, const TEVector4 &borderCol)
{
    DrawRect(x, y, w, h, fillCol, true);
    DrawRect(x, y, w, top, borderCol, true);
    DrawRect(x, y + h - bottom, w, bottom, borderCol, true);
    DrawRect(x, y, left, h, borderCol, true);
    DrawRect(x + w - right, y, right, h, borderCol, true);
}

void SpriteTScriptHost::FloodFill(int32 sx, int32 sy, const TEVector4 &fillCol)
{
    if (m_Width <= 0 || m_Height <= 0 || sx < 0 || sx >= m_Width || sy < 0 || sy >= m_Height)
        return;

    TEVector4 target = GetPixel(sx, sy);
    if (Abs(target.x - fillCol.x) < 0.005f && Abs(target.y - fillCol.y) < 0.005f &&
        Abs(target.z - fillCol.z) < 0.005f && Abs(target.w - fillCol.w) < 0.005f)
        return;

    struct GridPt { int32 X; int32 Y; };
    const size_t totalCells = TECast<size_t>(m_Width) * TECast<size_t>(m_Height);
    TEArray<uint8> visited;
    visited.Resize(totalCells, 0);
    TEArray<GridPt> stack;
    stack.Add({sx, sy});
    visited[TECast<size_t>(sy) * TECast<size_t>(m_Width) + TECast<size_t>(sx)] = 1;
    size_t processed = 0;

    while (!stack.IsEmpty() && processed < totalCells)
    {
        GridPt pt = stack.Last();
        stack.RemoveAt(stack.Num() - 1);
        ++processed;
        TEVector4 cur = GetPixel(pt.X, pt.Y);
        if (Abs(cur.x - target.x) > 0.01f || Abs(cur.y - target.y) > 0.01f ||
            Abs(cur.z - target.z) > 0.01f || Abs(cur.w - target.w) > 0.01f)
            continue;
        SetPixel(pt.X, pt.Y, fillCol);

        const int32 nx[4] = {pt.X + 1, pt.X - 1, pt.X, pt.X};
        const int32 ny[4] = {pt.Y, pt.Y, pt.Y + 1, pt.Y - 1};
        for (int32 i = 0; i < 4; ++i)
        {
            if (nx[i] >= 0 && nx[i] < m_Width && ny[i] >= 0 && ny[i] < m_Height)
            {
                const size_t vIdx = TECast<size_t>(ny[i]) * TECast<size_t>(m_Width) + TECast<size_t>(nx[i]);
                if (!visited[vIdx])
                {
                    visited[vIdx] = 1;
                    stack.Add({nx[i], ny[i]});
                }
            }
        }
    }
}

SpriteNineSliceMargins SpriteTScriptHost::GetNineSlice() const
{
    return SpriteEditorUtils::ClampNineSlice(m_NineSlice, m_Width, m_Height);
}

TEVector4 SpriteTScriptHost::ToColor(const TScriptValue &v, const TEVector4 &fallback)
{
    if (v.IsColor() || v.IsVec4())
        return v.vec4Val;
    return fallback;
}

void SpriteTScriptHost::PushVariablesToInterpreter()
{
    for (size_t i = 0; i < m_Variables.Num(); ++i)
        m_Interpreter.SetGlobal(m_Variables[i].Name, m_Variables[i].Value);
    SyncHostFieldsFromVariables();
}

void SpriteTScriptHost::PullVariablesFromInterpreter()
{
    const auto &globals = m_Interpreter.GetGlobals();
    for (size_t i = 0; i < m_Variables.Num(); ++i)
    {
        if (const TScriptValue *g = globals.Find(m_Variables[i].Name))
            m_Variables[i].Value = *g;
    }
    SyncHostFieldsFromVariables();
}

void SpriteTScriptHost::SyncHostFieldsFromVariables()
{
    for (size_t i = 0; i < m_Variables.Num(); ++i)
    {
        const auto &v = m_Variables[i];
        if (v.Name == "width") m_Width = Clamp(TECast<int32>(v.Value.numberVal), 4, 1024);
        else if (v.Name == "height") m_Height = Clamp(TECast<int32>(v.Value.numberVal), 4, 1024);
        else if (v.Name == "total_frames") m_TotalFrames = Clamp(TECast<int32>(v.Value.numberVal), 1, 256);
        else if (v.Name == "fps") m_FPS = Clamp(TECast<float>(v.Value.numberVal), 0.1f, 120.0f);
        else if (v.Name == "seed") m_Seed = TECast<int32>(v.Value.numberVal);
        else if (v.Name == "cols") m_Cols = Clamp(TECast<int32>(v.Value.numberVal), 1, 64);
        else if (v.Name == "rows") m_Rows = Clamp(TECast<int32>(v.Value.numberVal), 1, 64);
        else if (v.Name == "slice_left") m_NineSlice.Left = Max(0, TECast<int32>(v.Value.numberVal));
        else if (v.Name == "slice_right") m_NineSlice.Right = Max(0, TECast<int32>(v.Value.numberVal));
        else if (v.Name == "slice_top") m_NineSlice.Top = Max(0, TECast<int32>(v.Value.numberVal));
        else if (v.Name == "slice_bottom") m_NineSlice.Bottom = Max(0, TECast<int32>(v.Value.numberVal));
        else if (v.Name == "bg_color") m_BgColor = ToColor(v.Value, m_BgColor);
        else if (v.Name == "outline_color") m_OutlineColor = ToColor(v.Value, m_OutlineColor);
    }
}

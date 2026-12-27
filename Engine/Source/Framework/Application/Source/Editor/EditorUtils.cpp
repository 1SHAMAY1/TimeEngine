#include "PreRequisites.h"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Project/Project.hpp"
#include "SceneSerializer.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "Texture.hpp"
#include "EditorPanel.hpp"
#include "Layers/EditorLayer.hpp"
#include "MathUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

// ── Panel helpers ────────────────────────────────────────────────────────────

TERef<IEditorPanel> EditorUtils::FindPanel(TERef<EditorLayer> editor, const TEString &id)
{
    if (!editor)
        return nullptr;
    return editor->GetPanelByID(id);
}

void EditorUtils::TogglePanel(TERef<EditorLayer> editor, const TEString &id)
{
    auto panel = FindPanel(editor, id);
    if (panel)
        panel->SetVisible(!panel->IsVisible());
}

bool EditorUtils::IsPanelVisible(TERef<EditorLayer> editor, const TEString &id)
{
    auto panel = FindPanel(editor, id);
    return panel && panel->IsVisible();
}

// ── UI helpers ────────────────────────────────────────────────────────────────

void EditorUtils::DrawSectionHeader(const TEString &label)
{
    TimeGUI::PushStyleColor(TimeGUICol_Text, TEVector4(0.85f, 0.85f, 0.85f, 1.0f));
    TimeGUI::Separator();
    TimeGUI::Text(label);
    TimeGUI::Separator();
    TimeGUI::PopStyleColor();
}

void EditorUtils::DrawCenteredText(const TEString &label)
{
    float winW = TimeGUI::GetContentRegionAvail().x;
    float textW = TimeGUI::CalcTextSize(label).x;
    if (textW < winW)
        TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + (winW - textW) * 0.5f);
    TimeGUI::TextUnformatted(label);
}

void EditorUtils::DrawHelpMarker(const TEString &text)
{
    TimeGUI::TextDisabled("(?)");
    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::SetItemTooltip(text);
    }
}

void EditorUtils::DrawBadge(const TEString &label, float r, float g, float b, float a)
{
    TEVector2 pos = TimeGUI::GetCursorScreenPos();
    TEVector2 textSz = TimeGUI::CalcTextSize(label);
    TEVector2 pad = {6.0f, 2.0f};
    TEVector2 rectMin = pos;
    TEVector2 rectMax = {pos.x + textSz.x + pad.x * 2.0f, pos.y + textSz.y + pad.y * 2.0f};

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector4 col(r, g, b, a);
    dl.AddRectFilled(rectMin, rectMax, TimeGUI::ColorConvertFloat4ToU32(col), 4.0f);
    dl.AddText({rectMin.x + pad.x, rectMin.y + pad.y}, 0xFFFFFFFF, label);
    TimeGUI::Dummy({rectMax.x - rectMin.x, rectMax.y - rectMin.y});
}

bool EditorUtils::BeginCard(const char *id, const char *header, bool autoResizeY)
{
    TimeGUI::PushStyleVar(TimeGUIStyleVar_ChildRounding, 6.0f);
    TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEVector4(0.08f, 0.10f, 0.13f, 0.92f));
    int flags = autoResizeY ? TimeGUIWindowFlags_AlwaysAutoResize : 0;
    bool open = TimeGUI::BeginChild(id, {0, 0}, false, flags);
    if (open)
    {
        TEVector2 wPos = TimeGUI::GetWindowPos();
        TEVector2 wSize = TimeGUI::GetWindowSize();
        UIIconAtlas::Get().DrawNineSlice("PanelFrame", wPos, wSize, TEVector4(10.0f, 10.0f, 10.0f, 10.0f),
                                         TEVector4(1.0f, 1.0f, 1.0f, 0.85f));
        TimeGUI::Dummy(TEVector2(0.0f, 4.0f));
        TimeGUI::Indent(8.0f);
        if (header && header[0] != '\0')
        {
            TimeGUI::TextUnformatted(header);
            TimeGUI::Separator();
        }
    }
    return open;
}

void EditorUtils::EndCard()
{
    TimeGUI::EndChild();
    TimeGUI::PopStyleColor();
    TimeGUI::PopStyleVar();
}

TEVector4 EditorUtils::SemanticSuccessTint() { return {0.42f, 1.35f, 0.52f, 1.0f}; }
TEVector4 EditorUtils::SemanticDangerTint() { return {1.45f, 0.42f, 0.42f, 1.0f}; }
TEVector4 EditorUtils::SemanticPrimaryTint() { return {0.42f, 1.22f, 1.60f, 1.0f}; }
TEVector4 EditorUtils::SemanticWarningTint() { return {1.50f, 1.15f, 0.35f, 1.0f}; }

bool EditorUtils::SuccessButton(const TEString &label, const TEVector2 &size)
{
    TimeGUI::PushButtonTint(SemanticSuccessTint());
    bool clicked = TimeGUI::Button(label, size);
    TimeGUI::PopButtonTint();
    return clicked;
}

bool EditorUtils::DangerButton(const TEString &label, const TEVector2 &size)
{
    TimeGUI::PushButtonTint(SemanticDangerTint());
    bool clicked = TimeGUI::Button(label, size);
    TimeGUI::PopButtonTint();
    return clicked;
}

bool EditorUtils::PrimaryButton(const TEString &label, const TEVector2 &size)
{
    TimeGUI::PushButtonTint(SemanticPrimaryTint());
    bool clicked = TimeGUI::Button(label, size);
    TimeGUI::PopButtonTint();
    return clicked;
}

bool EditorUtils::WarningButton(const TEString &label, const TEVector2 &size)
{
    TimeGUI::PushButtonTint(SemanticWarningTint());
    bool clicked = TimeGUI::Button(label, size);
    TimeGUI::PopButtonTint();
    return clicked;
}

bool EditorUtils::ButtonWithIcon(const TEString &label, const TEString &iconKey, const TEVector4 &tint,
                                 const TEVector2 &size, unsigned int iconTint)
{
    int hashIdx = label.Find("##");
    TEString visText =
        (hashIdx == 0) ? TEString("") : ((hashIdx > 0) ? label.Substr(0, TECast<size_t>(hashIdx)) : label);
    TEString idOnly =
        (hashIdx >= 0) ? (TEString("##") + label.Mid(TECast<size_t>(hashIdx))) : (TEString("##btn_") + label);
    if (idOnly == "##")
        idOnly = "##iconbtn";

    TEVector2 textSize = visText.IsEmpty() ? TEVector2(0.0f, 0.0f) : TimeGUI::CalcTextSize(visText);
    float btnH = (size.y > 0.0f) ? size.y : Max(24.0f, textSize.y + 8.0f);
    bool hasIcon = !iconKey.IsEmpty() && (UIIconAtlas::Get().Find(iconKey) != nullptr);
    float iconSize = Clamp(btnH - 9.0f, 12.0f, 16.0f);
    float gap = (hasIcon && !visText.IsEmpty()) ? 6.0f : 0.0f;
    float contentW = (hasIcon ? iconSize : 0.0f) + gap + textSize.x;

    float btnW = size.x;
    if (btnW < 0.0f)
    {
        btnW = Max(contentW + 16.0f, TimeGUI::GetContentRegionAvail().x);
    }
    else if (btnW == 0.0f)
    {
        btnW = contentW + (visText.IsEmpty() ? 12.0f : 20.0f);
    }
    else if (!visText.IsEmpty())
    {
        btnW = Max(btnW, contentW + 14.0f);
    }

    const bool hasTint = (tint.w > 0.0f);
    if (hasTint)
        TimeGUI::PushButtonTint(tint);
    bool clicked = TimeGUI::Button(idOnly, TEVector2(btnW, btnH));
    if (hasTint)
        TimeGUI::PopButtonTint();

    TEVector2 rMin = TimeGUI::GetItemRectMin();
    TEVector2 rMax = TimeGUI::GetItemRectMax();
    float realW = rMax.x - rMin.x;
    float realH = rMax.y - rMin.y;
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    float startX = rMin.x + Max(6.0f, (realW - contentW) * 0.5f);
    if (hasIcon)
    {
        float iconY = rMin.y + (realH - iconSize) * 0.5f;
        UIIconAtlas::Get().DrawIcon(dl, iconKey, TEVector2(startX, iconY),
                                    TEVector2(startX + iconSize, iconY + iconSize), iconTint);
        startX += iconSize + gap;
    }
    if (!visText.IsEmpty())
    {
        float textY = rMin.y + (realH - textSize.y) * 0.5f;
        dl.AddText(TEVector2(startX, textY), TIMEGUI_COL32(236, 242, 248, 255), visText);
    }
    return clicked;
}

bool EditorUtils::SuccessIconButton(const TEString &label, const TEString &iconKey, const TEVector2 &size)
{
    return ButtonWithIcon(label, iconKey, SemanticSuccessTint(), size);
}

bool EditorUtils::DangerIconButton(const TEString &label, const TEString &iconKey, const TEVector2 &size)
{
    return ButtonWithIcon(label, iconKey, SemanticDangerTint(), size);
}

bool EditorUtils::PrimaryIconButton(const TEString &label, const TEString &iconKey, const TEVector2 &size)
{
    return ButtonWithIcon(label, iconKey, SemanticPrimaryTint(), size);
}

bool EditorUtils::WarningIconButton(const TEString &label, const TEString &iconKey, const TEVector2 &size)
{
    return ButtonWithIcon(label, iconKey, SemanticWarningTint(), size);
}

void EditorUtils::DrawSaveIcon(const TEVector2 &min, const TEVector2 &max, bool isDirty, unsigned int tintColor)
{
    auto dl = TimeGUI::GetWindowDrawList();
    float w = max.x - min.x;
    float h = max.y - min.y;
    if (w <= 2.0f || h <= 2.0f)
        return;

    UIIconAtlas::Get().DrawIcon(dl, "UI/SaveIcon", min, max, tintColor);

    /* Legacy procedural SaveIcon
    unsigned int bodyColor = (tintColor == 0xFFFFFFFF) ? TIMEGUI_COL32(40, 72, 120, 255) : tintColor;
    unsigned int borderColor = TIMEGUI_COL32(75, 125, 185, 255);
    unsigned int shutterColor = TIMEGUI_COL32(195, 200, 210, 255);
    unsigned int labelColor = TIMEGUI_COL32(235, 238, 245, 255);
    unsigned int lineCol = TIMEGUI_COL32(100, 130, 170, 220);

    dl.AddRectFilled(min, max, bodyColor, 2.0f);
    dl.AddRect(min, max, borderColor, 2.0f, 0, 1.2f);
    float shutterW = w * 0.55f;
    float shutterH = h * 0.38f;
    TEVector2 shutterMin(min.x + (w - shutterW) * 0.5f, min.y);
    TEVector2 shutterMax(shutterMin.x + shutterW, min.y + shutterH);
    dl.AddRectFilled(shutterMin, shutterMax, shutterColor, 1.0f);
    float slotW = shutterW * 0.28f;
    float slotH = shutterH * 0.60f;
    TEVector2 slotMin(shutterMin.x + shutterW * 0.18f, min.y + shutterH * 0.20f);
    TEVector2 slotMax(slotMin.x + slotW, slotMin.y + slotH);
    dl.AddRectFilled(slotMin, slotMax, TIMEGUI_COL32(35, 40, 50, 255));
    float labelW = w * 0.68f;
    float labelH = h * 0.42f;
    TEVector2 labelMin(min.x + (w - labelW) * 0.5f, max.y - labelH - 1.0f);
    TEVector2 labelMax(labelMin.x + labelW, max.y - 1.0f);
    dl.AddRectFilled(labelMin, labelMax, labelColor, 1.0f);
    float lineY1 = labelMin.y + labelH * 0.35f;
    float lineY2 = labelMin.y + labelH * 0.70f;
    dl.AddLine(TEVector2(labelMin.x + 2.0f, lineY1), TEVector2(labelMax.x - 2.0f, lineY1), lineCol, 1.0f);
    dl.AddLine(TEVector2(labelMin.x + 2.0f, lineY2), TEVector2(labelMax.x - 2.0f, lineY2), lineCol, 1.0f);
    */

    // If dirty, draw bright amber asterisk / indicator badge at top-right corner
    if (isDirty)
    {
        float dotRadius = 3.5f;
        TEVector2 dotCenter(max.x - 1.0f, min.y + 1.0f);
        dl.AddCircleFilled(dotCenter, dotRadius + 1.0f, TIMEGUI_COL32(0, 0, 0, 200));
        dl.AddCircleFilled(dotCenter, dotRadius, TIMEGUI_COL32(255, 175, 25, 255));
    }
}

// ── Path / Asset helpers ──────────────────────────────────────────────────────

TEString EditorUtils::FormatFileSize(uintmax_t bytes)
{
    if (bytes >= 1024ULL * 1024ULL * 1024ULL)
    {
        double val = (double)bytes / (1024.0 * 1024.0 * 1024.0);
        return TEString::FromDouble(val, 2) + " GB";
    }
    else if (bytes >= 1024ULL * 1024ULL)
    {
        double val = (double)bytes / (1024.0 * 1024.0);
        return TEString::FromDouble(val, 2) + " MB";
    }
    else if (bytes >= 1024ULL)
    {
        double val = (double)bytes / 1024.0;
        return TEString::FromDouble(val, 2) + " KB";
    }
    else
    {
        return TEString::FromUInt64(static_cast<uint64_t>(bytes)) + " B";
    }
}

TEString EditorUtils::GetAssetTypeLabel(const TEString &path)
{
    if (AssetRegistry::MatchesAssetType(path, "Scene"))
        return "Scene";

    auto editor = AssetEditorRegistry::GetEditorForPath(path);
    if (editor)
        return editor->GetAssetType();

    return "File";
}

bool EditorUtils::IsKnownAssetExtension(const TEString &path)
{
    if (AssetRegistry::MatchesAssetType(path, "Scene"))
        return true;

    return AssetEditorRegistry::GetEditorForPath(path) != nullptr;
}

TEString EditorUtils::MakeProjectRelative(const TEString &absPath, const TEString &projectDir)
{
    TEString normAbs = absPath.Replace("\\", "/");
    TEString normProj = projectDir.Replace("\\", "/");
    if (!normProj.IsEmpty() && normProj.EndsWith("/"))
        normProj = normProj.Mid(0, normProj.Length() - 1);
    if (normAbs.StartsWith(normProj))
    {
        TEString rel = normAbs.Mid(normProj.Length());
        if (rel.StartsWith("/"))
            rel = rel.Mid(1);
        return rel;
    }
    return absPath;
}

// ── Scene / State helpers ─────────────────────────────────────────────────────

const char *EditorUtils::SceneStateLabel(TERef<EditorLayer> editor)
{
    if (!editor)
        return "Edit";
    switch (editor->GetSceneState())
    {
    case EditorLayer::SceneState::Play:
        return "Play";
    case EditorLayer::SceneState::Pause:
        return "Pause";
    default:
        return "Edit";
    }
}

bool EditorUtils::IsInPlayMode(TERef<EditorLayer> editor)
{
    if (!editor)
        return false;
    auto state = editor->GetSceneState();
    return state == EditorLayer::SceneState::Play || state == EditorLayer::SceneState::Pause;
}

bool EditorUtils::QuickSaveScene(TERef<EditorLayer> editor)
{
    if (!editor || !editor->GetActiveScene())
        return false;

    TEString scenePath = Project::GetProjectDirectory() / "Scenes" / "Untitled.teasset";

    SceneSerializer serializer(editor->GetActiveScene());
    serializer.Serialize(scenePath);
    TE_CORE_INFO("EditorUtils::QuickSaveScene -> {0}", scenePath);
    return true;
}

void EditorUtils::SetEditorThemeColors()
{
    auto &style = TimeGUI::GetStyle();
    auto &colors = style.Colors;

    // --- Style Tweaks (Modern Pro Metrics) ---
    style.WindowRounding = 6.0f;
    style.ChildRounding = 5.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 9.0f;
    style.TabRounding = 5.0f;
    style.GrabRounding = 4.0f;

    style.WindowPadding = TEVector2(10.0f, 10.0f);
    style.FramePadding = TEVector2(8.0f, 5.0f);
    style.ItemSpacing = TEVector2(8.0f, 6.0f);
    style.IndentSpacing = 18.0f;

    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.AntiAliasedLines = true;
    style.AntiAliasedFill = true;

    // --- Colors (Chrono Dark Slate with Cyan & Indigo Accents) ---
    // Deep Obsidian / Slate Backgrounds
    colors[TimeGUICol_WindowBg] = TEVector4(0.08f, 0.09f, 0.13f, 1.0f); // #141821
    colors[TimeGUICol_ChildBg] = TEVector4(0.06f, 0.07f, 0.10f, 1.0f);  // #0F131A
    colors[TimeGUICol_PopupBg] = TEVector4(0.09f, 0.11f, 0.15f, 0.98f);
    colors[TimeGUICol_MenuBarBg] = TEVector4(0.05f, 0.06f, 0.09f, 1.0f);

    // Text & Caret
    colors[TimeGUICol_Text] = TEVector4(0.93f, 0.94f, 0.97f, 1.0f);
    colors[TimeGUICol_TextDisabled] = TEVector4(0.48f, 0.52f, 0.58f, 1.0f);
    colors[TimeGUICol_InputTextCursor] = TEVector4(1.0f, 1.0f, 1.0f, 1.0f);

    // Borders (Subtle low-contrast outline)
    colors[TimeGUICol_Border] = TEVector4(0.20f, 0.22f, 0.26f, 0.65f);
    colors[TimeGUICol_BorderShadow] = TEVector4(0.0f, 0.0f, 0.0f, 0.0f);

    // Frame BG (Inputs, text boxes, checkboxes)
    colors[TimeGUICol_FrameBg] = TEVector4(0.14f, 0.15f, 0.18f, 0.90f);
    colors[TimeGUICol_FrameBgHovered] = TEVector4(0.20f, 0.22f, 0.27f, 1.0f);
    colors[TimeGUICol_FrameBgActive] = TEVector4(0.18f, 0.20f, 0.25f, 1.0f);

    // Tabs
    colors[TimeGUICol_Tab] = TEVector4(0.10f, 0.11f, 0.13f, 1.0f);
    colors[TimeGUICol_TabHovered] = TEVector4(0.22f, 0.25f, 0.32f, 1.0f);
    colors[TimeGUICol_TabSelected] = TEVector4(0.16f, 0.18f, 0.22f, 1.0f);
    colors[TimeGUICol_TabSelectedOverline] = TEVector4(0.22f, 0.74f, 0.97f, 1.0f); // Chrono Cyan overline accent
    colors[TimeGUICol_TabDimmed] = TEVector4(0.08f, 0.09f, 0.11f, 1.0f);
    colors[TimeGUICol_TabDimmedSelected] = TEVector4(0.13f, 0.14f, 0.17f, 1.0f);

    // Titles
    colors[TimeGUICol_TitleBg] = TEVector4(0.08f, 0.09f, 0.11f, 1.0f);
    colors[TimeGUICol_TitleBgActive] = TEVector4(0.11f, 0.12f, 0.15f, 1.0f);
    colors[TimeGUICol_TitleBgCollapsed] = TEVector4(0.06f, 0.07f, 0.08f, 0.75f);

    // Headers (Tree nodes, collapsing headers, selectables)
    colors[TimeGUICol_Header] = TEVector4(0.17f, 0.19f, 0.23f, 0.75f);
    colors[TimeGUICol_HeaderHovered] = TEVector4(0.24f, 0.27f, 0.34f, 0.90f);
    colors[TimeGUICol_HeaderActive] = TEVector4(0.22f, 0.26f, 0.33f, 1.0f);

    // Buttons
    colors[TimeGUICol_Button] = TEVector4(0.18f, 0.20f, 0.25f, 0.90f);
    colors[TimeGUICol_ButtonHovered] = TEVector4(0.26f, 0.30f, 0.39f, 1.0f);
    colors[TimeGUICol_ButtonActive] = TEVector4(0.35f, 0.40f, 0.55f, 1.0f);

    // Scrollbar
    colors[TimeGUICol_ScrollbarBg] = TEVector4(0.08f, 0.09f, 0.10f, 0.5f);
    colors[TimeGUICol_ScrollbarGrab] = TEVector4(0.22f, 0.24f, 0.29f, 1.0f);
    colors[TimeGUICol_ScrollbarGrabHovered] = TEVector4(0.30f, 0.34f, 0.42f, 1.0f);
    colors[TimeGUICol_ScrollbarGrabActive] = TEVector4(0.38f, 0.44f, 0.54f, 1.0f);

    // Checkmark & Sliders (Chrono Cyan accents)
    colors[TimeGUICol_CheckMark] = TEVector4(0.22f, 0.74f, 0.97f, 1.0f);
    colors[TimeGUICol_CheckboxSelectedBg] = TEVector4(0.12f, 0.15f, 0.21f, 1.0f);
    colors[TimeGUICol_SliderGrab] = TEVector4(0.22f, 0.74f, 0.97f, 0.90f);
    colors[TimeGUICol_SliderGrabActive] = TEVector4(0.49f, 0.83f, 0.99f, 1.0f);

    // Separators
    colors[TimeGUICol_Separator] = TEVector4(0.18f, 0.20f, 0.24f, 0.70f);
    colors[TimeGUICol_SeparatorHovered] = TEVector4(0.28f, 0.32f, 0.42f, 1.0f);
    colors[TimeGUICol_SeparatorActive] = TEVector4(0.39f, 0.40f, 0.95f, 1.0f);

    // Docking
    colors[TimeGUICol_DockingPreview] = TEVector4(0.39f, 0.40f, 0.95f, 0.35f);
    colors[TimeGUICol_DockingEmptyBg] = TEVector4(0.08f, 0.09f, 0.10f, 1.0f);
}

void EditorUtils::DrawInfinite2DGrid(TimeGUIDrawList &dl, const TEVector2 &viewportMin, const TEVector2 &viewportSize,
                                     const TEVector2 &cameraPos, float zoom, float primaryGridStep,
                                     float subGridDivisions)
{
    if (viewportSize.x <= 0.0f || viewportSize.y <= 0.0f || zoom <= 0.0001f)
        return;

    TEVector2 viewportMax = TEVector2(viewportMin.x + viewportSize.x, viewportMin.y + viewportSize.y);
    dl.PushClipRect(viewportMin, viewportMax, true);

    TEVector2 center = TEVector2(viewportMin.x + viewportSize.x * 0.5f, viewportMin.y + viewportSize.y * 0.5f);

    float pixelsPerUnit = (viewportSize.y * 0.5f) / zoom;
    if (pixelsPerUnit <= 0.001f)
    {
        dl.PopClipRect();
        return;
    }

    float minPixelSpacing = 40.0f;
    float step = primaryGridStep;
    while (step * pixelsPerUnit < minPixelSpacing)
        step *= subGridDivisions;
    while (step * pixelsPerUnit > minPixelSpacing * subGridDivisions)
        step /= subGridDivisions;

    float subStep = step / subGridDivisions;

    float worldHalfWidth = (viewportSize.x * 0.5f) / pixelsPerUnit;
    float worldHalfHeight = (viewportSize.y * 0.5f) / pixelsPerUnit;

    float worldMinX = cameraPos.x - worldHalfWidth;
    float worldMaxX = cameraPos.x + worldHalfWidth;
    float worldMinY = cameraPos.y - worldHalfHeight;
    float worldMaxY = cameraPos.y + worldHalfHeight;

    unsigned int subGridColor = 0x1AFFFFFF;     // Faint gray 10%
    unsigned int primaryGridColor = 0x33FFFFFF; // Crisp gray 20%
    unsigned int xAxisColor = 0x884040E0;       // Soft Red (X-Axis)
    unsigned int yAxisColor = 0x8840E040;       // Soft Green (Y-Axis)

    auto WorldToScreen = [&](const TEVector2 &world) -> TEVector2
    {
        return TEVector2(center.x + (world.x - cameraPos.x) * pixelsPerUnit,
                         center.y - (world.y - cameraPos.y) * pixelsPerUnit);
    };

    if (subStep * pixelsPerUnit > 8.0f)
    {
        float startX = Floor(worldMinX / subStep) * subStep;
        for (float x = startX; x <= worldMaxX; x += subStep)
        {
            TEVector2 p1 = WorldToScreen(TEVector2(x, worldMinY));
            dl.AddLine(TEVector2(p1.x, viewportMin.y), TEVector2(p1.x, viewportMax.y), subGridColor, 1.0f);
        }

        float startY = Floor(worldMinY / subStep) * subStep;
        for (float y = startY; y <= worldMaxY; y += subStep)
        {
            TEVector2 p1 = WorldToScreen(TEVector2(worldMinX, y));
            dl.AddLine(TEVector2(viewportMin.x, p1.y), TEVector2(viewportMax.x, p1.y), subGridColor, 1.0f);
        }
    }

    float majorStartX = Floor(worldMinX / step) * step;
    for (float x = majorStartX; x <= worldMaxX; x += step)
    {
        TEVector2 p = WorldToScreen(TEVector2(x, 0.0f));
        dl.AddLine(TEVector2(p.x, viewportMin.y), TEVector2(p.x, viewportMax.y), primaryGridColor, 1.0f);
    }

    float majorStartY = Floor(worldMinY / step) * step;
    for (float y = majorStartY; y <= worldMaxY; y += step)
    {
        TEVector2 p = WorldToScreen(TEVector2(0.0f, y));
        dl.AddLine(TEVector2(viewportMin.x, p.y), TEVector2(viewportMax.x, p.y), primaryGridColor, 1.0f);
    }

    TEVector2 origin = WorldToScreen(TEVector2(0.0f, 0.0f));

    if (origin.y >= viewportMin.y && origin.y <= viewportMax.y)
    {
        dl.AddLine(TEVector2(viewportMin.x, origin.y), TEVector2(viewportMax.x, origin.y), xAxisColor, 1.5f);
    }

    if (origin.x >= viewportMin.x && origin.x <= viewportMax.x)
    {
        dl.AddLine(TEVector2(origin.x, viewportMin.y), TEVector2(origin.x, viewportMax.y), yAxisColor, 1.5f);
    }

    dl.PopClipRect();
}

void EditorUtils::DrawTransformGizmo(TimeGUIDrawList &dl, const TEVector2 &screenPos, int gizmoType, bool isHovered,
                                     bool isDragging)
{
    float armLength = 48.0f;
    float arrowHeadSize = 8.0f;

    unsigned int redCol = isDragging ? TIMEGUI_COL32(255, 102, 102, 255)
                                     : (isHovered ? TIMEGUI_COL32(255, 68, 68, 255) : TIMEGUI_COL32(238, 51, 51, 255));
    unsigned int greenCol = isDragging ? TIMEGUI_COL32(102, 255, 102, 255)
                                       : (isHovered ? TIMEGUI_COL32(68, 255, 68, 255) : TIMEGUI_COL32(51, 238, 51, 255));
    unsigned int centerCol = TIMEGUI_COL32(255, 255, 255, 255);

    dl.AddCircleFilled(screenPos, 4.0f, centerCol);

    if (gizmoType == 1) // Translate Mode (W)
    {
        TEVector2 xEnd = TEVector2(screenPos.x + armLength, screenPos.y);
        dl.AddLine(screenPos, xEnd, redCol, 2.5f);
        dl.AddTriangleFilled(TEVector2(xEnd.x + arrowHeadSize, xEnd.y),
                             TEVector2(xEnd.x, xEnd.y - arrowHeadSize * 0.5f),
                             TEVector2(xEnd.x, xEnd.y + arrowHeadSize * 0.5f), redCol);

        TEVector2 yEnd = TEVector2(screenPos.x, screenPos.y - armLength);
        dl.AddLine(screenPos, yEnd, greenCol, 2.5f);
        dl.AddTriangleFilled(TEVector2(yEnd.x, yEnd.y - arrowHeadSize),
                             TEVector2(yEnd.x - arrowHeadSize * 0.5f, yEnd.y),
                             TEVector2(yEnd.x + arrowHeadSize * 0.5f, yEnd.y), greenCol);
    }
    else if (gizmoType == 2) // Rotate Mode (E)
    {
        dl.AddCircle(screenPos, armLength * 0.8f, isDragging ? 0xFF66CCFF : (isHovered ? 0xFF55BBFF : 0xFF44AAFF), 32,
                     2.0f);
    }
    else if (gizmoType == 3) // Scale Mode (R)
    {
        TEVector2 xEnd = TEVector2(screenPos.x + armLength, screenPos.y);
        dl.AddLine(screenPos, xEnd, redCol, 2.5f);
        dl.AddRectFilled(TEVector2(xEnd.x - 4.0f, xEnd.y - 4.0f), TEVector2(xEnd.x + 4.0f, xEnd.y + 4.0f), redCol);

        TEVector2 yEnd = TEVector2(screenPos.x, screenPos.y - armLength);
        dl.AddLine(screenPos, yEnd, greenCol, 2.5f);
        dl.AddRectFilled(TEVector2(screenPos.x - 4.0f, screenPos.y - 4.0f),
                         TEVector2(screenPos.x + 4.0f, screenPos.y + 4.0f), 0xFF4A88E8, 1.0f);
    }
}

void EditorUtils::DrawDottedLine(TimeGUIDrawList &dl, const TEVector2 &p1, const TEVector2 &p2, unsigned int colA,
                                 unsigned int colB, float segmentLength, float thickness)
{
    TEVector2 diff = p2 - p1;
    float dist = diff.Length();
    if (dist < 1.0f)
        return;

    TEVector2 dir = diff / dist;
    int numSegments = (int)(dist / segmentLength);

    for (int i = 0; i < numSegments; ++i)
    {
        TEVector2 a = p1 + dir * (float(i) * segmentLength);
        TEVector2 b = p1 + dir * (Min(float(i + 1) * segmentLength, dist));
        unsigned int col = (i % 2 == 0) ? colA : colB;
        dl.AddLine(a, b, col, thickness);
    }
}

void EditorUtils::DrawProtractorGizmo(TimeGUIDrawList &dl, const TEVector2 &center, float radius, float startAngleDeg,
                                      float currentAngleDeg, float snapStepDeg)
{
    // 1. Outer guide circles
    dl.AddCircle(center, radius, 0x66FFFFFF, 64, 1.2f);
    dl.AddCircle(center, radius * 0.65f, 0x33FFFFFF, 32, 1.0f);

    // 2. Angle tick marks (every 15° major, every 5° minor)
    for (int deg = 0; deg < 360; deg += 5)
    {
        float rad = Radians((float)deg);
        bool isMajor = (deg % 15 == 0);
        bool isCardinal = (deg % 90 == 0);
        float tickLen = isCardinal ? 12.0f : (isMajor ? 7.0f : 3.5f);
        unsigned int tickCol = isCardinal ? 0xFFFFFFFF : (isMajor ? 0xBBFFFFFF : 0x55FFFFFF);

        TEVector2 pOuter = center + TEVector2(Cos(rad), -Sin(rad)) * radius;
        TEVector2 pInner = center + TEVector2(Cos(rad), -Sin(rad)) * (radius - tickLen);
        dl.AddLine(pInner, pOuter, tickCol, isCardinal ? 2.0f : (isMajor ? 1.5f : 1.0f));
    }

    // 3. Start Angle Reference Line (Dotted High-Contrast White/Black)
    float startRad = Radians(startAngleDeg);
    TEVector2 startDir = TEVector2(Cos(startRad), -Sin(startRad));
    TEVector2 startEnd = center + startDir * (radius + 14.0f);
    DrawDottedLine(dl, center, startEnd, 0xFFFFFFFF, 0xFF000000, 4.0f, 2.0f);

    // 4. Current Angle Dynamic Ray (Bright Cyan)
    float curRad = Radians(currentAngleDeg);
    TEVector2 curDir = TEVector2(Cos(curRad), -Sin(curRad));
    TEVector2 curEnd = center + curDir * (radius + 14.0f);
    dl.AddLine(center, curEnd, 0xFF44AAFF, 2.5f);
    dl.AddCircleFilled(curEnd, 4.5f, 0xFF44AAFF);

    // 5. Translucent Pie/Arc Wedge between start and current angle
    float deltaDeg = currentAngleDeg - startAngleDeg;
    int arcSteps = Max(4, (int)(Abs(deltaDeg) / 2.5f));
    float step = Radians(deltaDeg) / (float)arcSteps;
    for (int i = 0; i < arcSteps; ++i)
    {
        float a1 = startRad + (float)i * step;
        float a2 = startRad + (float)(i + 1) * step;
        TEVector2 p1 = center + TEVector2(Cos(a1), -Sin(a1)) * (radius * 0.95f);
        TEVector2 p2 = center + TEVector2(Cos(a2), -Sin(a2)) * (radius * 0.95f);
        dl.AddTriangleFilled(center, p1, p2, 0x4444AAFF);
        dl.AddLine(p1, p2, 0xAA44AAFF, 1.5f);
    }

    // 6. Floating Angle Delta Badge
    TEString badgeText = "Rot: " + TEString::FromFloat(currentAngleDeg, 1) +
                         " deg  [Delta: " + ((deltaDeg >= 0.0f) ? "+" : "") + TEString::FromFloat(deltaDeg, 1) +
                         " deg]";
    DrawDeltaBadge(dl, curEnd + TEVector2(14.0f, -14.0f), badgeText);
}

void EditorUtils::DrawDeltaBadge(TimeGUIDrawList &dl, const TEVector2 &screenPos, const TEString &text)
{
    TEVector2 textSz = TimeGUI::CalcTextSize(text);
    TEVector2 pad = {8.0f, 4.0f};
    TEVector2 bMin = screenPos;
    TEVector2 bMax = screenPos + textSz + pad * 2.0f;

    dl.AddRectFilled(bMin, bMax, 0xEE181818, 4.0f);
    dl.AddRect(bMin, bMax, 0xFF44AAFF, 4.0f, 0, 1.2f);
    dl.AddText(bMin + pad, 0xFFFFFFFF, text);
}

static void DrawAtlasIconCentered(TimeGUIDrawList &dl, const char *key, const TEVector2 &center, float size,
                                  unsigned int color)
{
    float half = size * 0.5f;
    UIIconAtlas::Get().DrawIcon(dl, key, TEVector2(center.x - half, center.y - half),
                                TEVector2(center.x + half, center.y + half), color);
}

void EditorUtils::DrawVerticalEllipsisIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/VerticalEllipsisIcon", center, size, color);
    /* Legacy procedural VerticalEllipsisIcon
    float dotRadius = size * 0.11f;
    if (dotRadius < 1.5f)
        dotRadius = 1.5f;
    float spacing = size * 0.28f;
    dl.AddCircleFilled(TEVector2(center.x, center.y - spacing), dotRadius, color, 12);
    dl.AddCircleFilled(TEVector2(center.x, center.y), dotRadius, color, 12);
    dl.AddCircleFilled(TEVector2(center.x, center.y + spacing), dotRadius, color, 12);
    */
}

void EditorUtils::DrawPlayIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/PlayButtonIcon", center, size, color);
    /* Legacy procedural PlayIcon
    float half = size * 0.4f;
    dl.AddTriangleFilled(TEVector2(center.x - half * 0.6f, center.y - half),
                         TEVector2(center.x - half * 0.6f, center.y + half),
                         TEVector2(center.x + half * 0.9f, center.y), color);
    */
}

void EditorUtils::DrawPauseIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/PauseIcon", center, size, color);
    /* Legacy procedural PauseIcon
    float halfW = size * 0.35f;
    float halfH = size * 0.4f;
    float barW = size * 0.2f;
    dl.AddRectFilled(TEVector2(center.x - halfW, center.y - halfH),
                     TEVector2(center.x - halfW + barW, center.y + halfH), color, 1.0f);
    dl.AddRectFilled(TEVector2(center.x + halfW - barW, center.y - halfH),
                     TEVector2(center.x + halfW, center.y + halfH), color, 1.0f);
    */
}

void EditorUtils::DrawStopIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/StopIcon", center, size, color);
    /* Legacy procedural StopIcon
    float half = size * 0.35f;
    dl.AddRectFilled(TEVector2(center.x - half, center.y - half), TEVector2(center.x + half, center.y + half),
    color, 2.0f);
    */
}

void EditorUtils::DrawRewindIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/RewindIcon", center, size, color);
    /* Legacy procedural RewindIcon
    float half = size * 0.35f;
    float offset = size * 0.22f;
    dl.AddTriangleFilled(TEVector2(center.x - offset + half * 0.6f, center.y - half),
                         TEVector2(center.x - offset + half * 0.6f, center.y + half),
                         TEVector2(center.x - offset - half * 0.7f, center.y), color);
    dl.AddTriangleFilled(TEVector2(center.x + offset + half * 0.6f, center.y - half),
                         TEVector2(center.x + offset + half * 0.6f, center.y + half),
                         TEVector2(center.x + offset - half * 0.7f, center.y), color);
    */
}

void EditorUtils::DrawRestartIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/RestartIcon", center, size, color);
    /* Legacy procedural RestartIcon
    float r = size * 0.38f;
    const int numSegments = 16;
    float startAngle = -2.35619f;
    float endAngle = 1.8326f;
    float angleStep = (endAngle - startAngle) / (float)numSegments;
    for (int i = 0; i < numSegments; ++i)
    {
        float a1 = startAngle + (float)i * angleStep;
        float a2 = startAngle + (float)(i + 1) * angleStep;
        dl.AddLine(TEVector2(center.x + Cos(a1) * r, center.y + Sin(a1) * r),
                   TEVector2(center.x + Cos(a2) * r, center.y + Sin(a2) * r), color, 2.0f);
    }
    float tipAngle = endAngle;
    TEVector2 tip = TEVector2(center.x + Cos(tipAngle) * r, center.y + Sin(tipAngle) * r);
    float arr = size * 0.22f;
    dl.AddTriangleFilled(tip, TEVector2(tip.x + arr * 0.9f, tip.y - arr * 0.3f),
                         TEVector2(tip.x - arr * 0.2f, tip.y - arr * 0.9f), color);
    */
}

void EditorUtils::DrawStandaloneIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/StandaloneIcon", center, size, color);
    /* Legacy procedural StandaloneIcon
    float w = size * 0.44f;
    float h = size * 0.34f;
    TEVector2 rMin(center.x - w, center.y - h);
    TEVector2 rMax(center.x + w, center.y + h);
    dl.AddRect(rMin, rMax, color, 2.0f, 0, 1.8f);
    float titleH = h * 0.5f;
    dl.AddLine(TEVector2(rMin.x, rMin.y + titleH), TEVector2(rMax.x, rMin.y + titleH), color, 1.2f);
    float playHalf = (h - titleH) * 0.45f;
    float playCenterY = center.y + titleH * 0.25f;
    dl.AddTriangleFilled(TEVector2(center.x - playHalf * 0.6f, playCenterY - playHalf),
                         TEVector2(center.x - playHalf * 0.6f, playCenterY + playHalf),
                         TEVector2(center.x + playHalf * 0.8f, playCenterY), color);
    */
}

void EditorUtils::DrawPackageIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/PackageIcon", center, size, color);
    /* Legacy procedural PackageIcon
    float r = size * 0.44f;
    TEVector2 top(center.x, center.y - r * 0.95f);
    TEVector2 topR(center.x + r * 0.866f, center.y - r * 0.45f);
    TEVector2 topL(center.x - r * 0.866f, center.y - r * 0.45f);
    TEVector2 mid(center.x, center.y + r * 0.05f);
    TEVector2 botR(center.x + r * 0.866f, center.y + r * 0.55f);
    TEVector2 botL(center.x - r * 0.866f, center.y + r * 0.55f);
    TEVector2 bot(center.x, center.y + r * 1.05f);
    TEVector2 topFace[4] = {top, topR, mid, topL};
    dl.AddPolyline(topFace, 4, color, TimeGUIDrawFlags_Closed, 1.6f);
    TEVector2 leftFace[4] = {topL, mid, bot, botL};
    dl.AddPolyline(leftFace, 4, color, TimeGUIDrawFlags_Closed, 1.6f);
    TEVector2 rightFace[4] = {topR, mid, bot, botR};
    dl.AddPolyline(rightFace, 4, color, TimeGUIDrawFlags_Closed, 1.6f);
    dl.AddLine(top, mid, color, 1.4f);
    dl.AddLine(mid, bot, color, 1.6f);
    */
}

void EditorUtils::DrawSelectIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Transform/SelectIcon", center, size, color);
    /* Legacy procedural SelectIcon
    float half = size * 0.5f;
    TEVector2 p1 = TEVector2(center.x - half * 0.6f, center.y - half * 0.8f);
    TEVector2 p2 = TEVector2(center.x - half * 0.6f, center.y + half * 0.7f);
    TEVector2 p3 = TEVector2(center.x - half * 0.1f, center.y + half * 0.2f);
    TEVector2 p4 = TEVector2(center.x + half * 0.4f, center.y + half * 0.8f);
    TEVector2 p7 = TEVector2(center.x + half * 0.8f, center.y - half * 0.1f);
    dl.AddTriangleFilled(p1, p2, p3, color);
    dl.AddTriangleFilled(p1, p3, p7, color);
    dl.AddLine(p3, p4, color, 2.0f);
    */
}

void EditorUtils::DrawTranslateIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Transform/TranslateIcon", center, size, color);
    /* Legacy procedural TranslateIcon
    float h = size * 0.45f;
    float arr = size * 0.22f;
    dl.AddLine(TEVector2(center.x - h, center.y), TEVector2(center.x + h, center.y), color, 2.0f);
    dl.AddLine(TEVector2(center.x, center.y - h), TEVector2(center.x, center.y + h), color, 2.0f);
    dl.AddTriangleFilled(TEVector2(center.x - h - 1.0f, center.y), TEVector2(center.x - h + arr, center.y - arr * 0.6f),
                         TEVector2(center.x - h + arr, center.y + arr * 0.6f), color);
    dl.AddTriangleFilled(TEVector2(center.x + h + 1.0f, center.y), TEVector2(center.x + h - arr, center.y - arr * 0.6f),
                         TEVector2(center.x + h - arr, center.y + arr * 0.6f), color);
    dl.AddTriangleFilled(TEVector2(center.x, center.y - h - 1.0f), TEVector2(center.x - arr * 0.6f, center.y - h + arr),
                         TEVector2(center.x + arr * 0.6f, center.y - h + arr), color);
    dl.AddTriangleFilled(TEVector2(center.x, center.y + h + 1.0f), TEVector2(center.x - arr * 0.6f, center.y + h - arr),
                         TEVector2(center.x + arr * 0.6f, center.y + h - arr), color);
    */
}

void EditorUtils::DrawRotateIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Transform/RotateIcon", center, size, color);
    /* Legacy procedural RotateIcon
    float r = size * 0.38f;
    dl.AddCircle(center, r, color, 16, 2.0f);
    float arr = size * 0.22f;
    dl.AddTriangleFilled(TEVector2(center.x + r + 2.0f, center.y + 1.0f),
                         TEVector2(center.x + r - arr * 0.8f, center.y - arr * 0.6f),
                         TEVector2(center.x + r + arr * 0.4f, center.y - arr * 0.8f), color);
    */
}

void EditorUtils::DrawScaleIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Transform/ScaleIcon", center, size, color);
    /* Legacy procedural ScaleIcon
    float h = size * 0.38f;
    float box = size * 0.22f;
    dl.AddLine(TEVector2(center.x - h, center.y + h), TEVector2(center.x + h, center.y - h), color, 2.0f);
    dl.AddRectFilled(TEVector2(center.x - h - box * 0.5f, center.y + h - box * 0.5f),
                     TEVector2(center.x - h + box * 0.5f, center.y + h + box * 0.5f), color, 1.0f);
    dl.AddRectFilled(TEVector2(center.x + h - box * 0.5f, center.y - h - box * 0.5f),
                     TEVector2(center.x + h + box * 0.5f, center.y - h + box * 0.5f), color, 1.0f);
    */
}

void EditorUtils::DrawAddIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/AddIcon", center, size, color);
    /* Legacy procedural AddIcon
    float arm = size * 0.38f;
    dl.AddLine(TEVector2(center.x - arm, center.y), TEVector2(center.x + arm, center.y), color, 1.8f);
    dl.AddLine(TEVector2(center.x, center.y - arm), TEVector2(center.x, center.y + arm), color, 1.8f);
    */
}

void EditorUtils::DrawCrossIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/DeleteIcon", center, size, color);
    /* Legacy procedural CrossIcon
    float arm = size * 0.32f;
    dl.AddLine(TEVector2(center.x - arm, center.y - arm), TEVector2(center.x + arm, center.y + arm), color, 1.8f);
    dl.AddLine(TEVector2(center.x + arm, center.y - arm), TEVector2(center.x - arm, center.y + arm), color, 1.8f);
    */
}

void EditorUtils::DrawChevronLeftIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/LeftArrowIcon", center, size, color);
    /* Legacy procedural ChevronLeftIcon
    float halfH = size * 0.30f;
    float halfW = size * 0.18f;
    TEVector2 pts[3] = {TEVector2(center.x + halfW, center.y - halfH), TEVector2(center.x - halfW, center.y),
                        TEVector2(center.x + halfW, center.y + halfH)};
    dl.AddPolyline(pts, 3, color, 0, 2.0f);
    */
}

void EditorUtils::DrawChevronRightIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/RightArrowIcon", center, size, color);
    /* Legacy procedural ChevronRightIcon
    float halfH = size * 0.30f;
    float halfW = size * 0.18f;
    TEVector2 pts[3] = {TEVector2(center.x - halfW, center.y - halfH), TEVector2(center.x + halfW, center.y),
                        TEVector2(center.x - halfW, center.y + halfH)};
    dl.AddPolyline(pts, 3, color, 0, 2.0f);
    */
}

void EditorUtils::DrawVCSIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    float half = size * 0.45f;
    TEVector2 min(center.x - half, center.y - half);
    TEVector2 max(center.x + half, center.y + half);
    DrawVCSIcon(dl, min, max, false, false, color);
}

void EditorUtils::DrawVCSIcon(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max, bool isModified,
                              bool isSyncing, unsigned int tintColor)
{
    float w = max.x - min.x;
    float h = max.y - min.y;
    float radius = w * 0.12f;
    if (radius < 2.0f)
        radius = 2.0f;

    UIIconAtlas::Get().DrawIcon(dl, "UI/VCSIcon", min, max, tintColor);

    /* Legacy procedural VCSIcon
    float stroke = 1.8f;
    TEVector2 nodeA(min.x + w * 0.32f, max.y - h * 0.25f);
    TEVector2 nodeB(min.x + w * 0.32f, min.y + h * 0.25f);
    TEVector2 nodeC(min.x + w * 0.72f, min.y + h * 0.32f);
    dl.AddLine(TEVector2(nodeA.x, nodeA.y - radius), TEVector2(nodeB.x, nodeB.y + radius), tintColor, stroke);
    TEVector2 branchStart(nodeA.x, min.y + h * 0.60f);
    TEVector2 cp1(nodeA.x, min.y + h * 0.45f);
    TEVector2 cp2(nodeC.x - w * 0.10f, nodeC.y + h * 0.15f);
    dl.AddBezierCubic(branchStart, cp1, cp2, TEVector2(nodeC.x, nodeC.y + radius), tintColor, stroke, 12);
    dl.AddCircleFilled(nodeA, radius, tintColor, 12);
    dl.AddCircleFilled(nodeB, radius, tintColor, 12);
    dl.AddCircleFilled(nodeC, radius, tintColor, 12);
    dl.AddCircle(nodeA, radius * 0.5f, 0xFF1E1E1E, 12, 1.2f);
    dl.AddCircle(nodeB, radius * 0.5f, 0xFF1E1E1E, 12, 1.2f);
    dl.AddCircle(nodeC, radius * 0.5f, 0xFF1E1E1E, 12, 1.2f);
    */

    // Status Indicator Overlays
    if (isModified)
    {
        TEVector2 badgePos(min.x + w * 0.85f, min.y + h * 0.18f);
        dl.AddCircleFilled(badgePos, radius * 0.75f, 0xFF00AAFF);
        dl.AddCircle(badgePos, radius * 0.75f, 0xFFFFFFFF, 8, 1.0f);
    }

    if (isSyncing)
    {
        TEVector2 nodeC(min.x + w * 0.72f, min.y + h * 0.32f);
        dl.AddCircle(nodeC, radius * 1.6f, 0xFFFFAA00, 16, 1.5f);
    }
}

bool EditorUtils::DrawNavIconButton(const char *strID, bool isForward, bool enabled, const TEVector2 &btnSize)
{
    TimeGUI::PushID(strID);
    TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.0f, 0.0f, 0.0f, 0.0f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered,
                            enabled ? TEVector4(1.0f, 1.0f, 1.0f, 0.12f) : TEVector4(0.0f, 0.0f, 0.0f, 0.0f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonActive,
                            enabled ? TEVector4(1.0f, 1.0f, 1.0f, 0.22f) : TEVector4(0.0f, 0.0f, 0.0f, 0.0f));

    bool clicked = TimeGUI::Button("##nav", btnSize) && enabled;

    TimeGUI::PopStyleColor(3);

    TEVector2 bMin = TimeGUI::GetItemRectMin();
    TEVector2 bMax = TimeGUI::GetItemRectMax();
    TEVector2 center = TEVector2((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    unsigned int iconColor = enabled ? (TimeGUI::IsItemHovered() ? 0xFFFFFFFF : 0xDDFFFFFF)
                                     : 0x38FFFFFF; // Disabled: subtle transparent white

    if (!isForward)
        DrawChevronLeftIcon(dl, center, btnSize.y, iconColor);
    else
        DrawChevronRightIcon(dl, center, btnSize.y, iconColor);

    TimeGUI::PopID();
    return clicked;
}

// ── In-Engine Visual File Browser Dialog ───────────────────────────────────────

static bool s_FileBrowserOpen = false;
static bool s_FileBrowserOpenTrigger = false;
static EditorUtils::FileBrowserConfig s_CurrentBrowserConfig;
static TEFunction<void(const TEString &)> s_BrowserCallback = nullptr;
static TEString s_BrowserCurrentDir = "";
static TEString s_BrowserFilenameInput = "";
static TEString s_BrowserSelectedFile = "";

void EditorUtils::OpenFileBrowser(const FileBrowserConfig &config,
                                  TEFunction<void(const TEString &selectedPath)> onConfirm)
{
    s_CurrentBrowserConfig = config;
    s_BrowserCallback = onConfirm;

    if (!s_CurrentBrowserConfig.FilterExtension.empty() && !s_CurrentBrowserConfig.FilterExtension.StartsWith("."))
    {
        s_CurrentBrowserConfig.FilterExtension = "." + s_CurrentBrowserConfig.FilterExtension;
    }

    s_BrowserFilenameInput = s_CurrentBrowserConfig.DefaultFilename;

    TEString startDir = s_CurrentBrowserConfig.InitialDirectory;
    if (startDir.empty() || !TEFileSystem::Exists(startDir))
        startDir = Project::GetAssetDirectory();
    if (startDir.empty() || !TEFileSystem::Exists(startDir))
        startDir = Project::GetProjectDirectory();
    if (startDir.empty() || !TEFileSystem::Exists(startDir))
        startDir = TEFileSystem::GetCurrentWorkingDirectory();

    TEString scenesDir = startDir / "Scenes";
    if (s_CurrentBrowserConfig.Title.Contains("Scene") && TEFileSystem::Exists(scenesDir))
        s_BrowserCurrentDir = scenesDir;
    else
        s_BrowserCurrentDir = startDir;

    s_BrowserSelectedFile = "";
    s_FileBrowserOpen = true;
    s_FileBrowserOpenTrigger = true;
}

void EditorUtils::OpenFileBrowser(const TEString &title, const TEString &actionButtonText,
                                  const TEString &defaultFilename, const TEString &filterExtension,
                                  bool allowFilenameInput, TEFunction<void(const TEString &selectedPath)> onConfirm)
{
    FileBrowserConfig config;
    config.Title = title;
    config.ActionButtonText = actionButtonText;
    config.DefaultFilename = defaultFilename;
    config.FilterExtension = filterExtension;
    config.AllowFilenameInput = allowFilenameInput;
    OpenFileBrowser(config, onConfirm);
}

bool EditorUtils::IsFileBrowserOpen() { return s_FileBrowserOpen; }

void EditorUtils::DrawFileBrowserModal()
{
    if (!s_FileBrowserOpen && !s_FileBrowserOpenTrigger)
        return;

    if (s_FileBrowserOpenTrigger)
    {
        TimeGUI::OpenPopup(s_CurrentBrowserConfig.Title.c_str());
        s_FileBrowserOpenTrigger = false;
    }

    TEVector2 displaySize = TimeGUI::GetIO().DisplaySize;
    TEVector2 centerPos = TEVector2(displaySize.x * 0.5f, displaySize.y * 0.5f);
    TimeGUI::SetNextWindowPos(centerPos, TimeGUICond_Appearing, TEVector2(0.5f, 0.5f));
    TimeGUI::SetNextWindowSize(TEVector2(850.0f, 560.0f), TimeGUICond_Appearing);
    if (TimeGUI::BeginPopupModal(s_CurrentBrowserConfig.Title.c_str(), &s_FileBrowserOpen,
                                 TimeGUIWindowFlags_NoCollapse))
    {
        // 1. Top Navigation Bar
        TimeGUI::PushStyleVar(TimeGUIStyleVar_FramePadding, TEVector2(6.0f, 4.0f));

        bool canGoUp = !s_BrowserCurrentDir.empty() && s_BrowserCurrentDir != Project::GetProjectDirectory();
        if (!canGoUp)
            TimeGUI::BeginDisabled();

        if (TimeGUI::Button(" Up ##BrowserUp", TEVector2(50.0f, 26.0f)))
        {
            TEString parentDir = s_BrowserCurrentDir.GetParentPath();
            if (!parentDir.empty() && TEFileSystem::Exists(parentDir))
                s_BrowserCurrentDir = parentDir;
        }

        if (!canGoUp)
            TimeGUI::EndDisabled();

        TimeGUI::SameLine();

        TEString assetsDir = Project::GetAssetDirectory();
        if (TimeGUI::Button(" Assets ##NavAssets", TEVector2(65.0f, 26.0f)))
        {
            if (TEFileSystem::Exists(assetsDir))
                s_BrowserCurrentDir = assetsDir;
        }
        TimeGUI::SameLine();

        TEString scenesDir = assetsDir / "Scenes";
        if (TimeGUI::Button(" Scenes ##NavScenes", TEVector2(65.0f, 26.0f)))
        {
            if (TEFileSystem::Exists(scenesDir))
                s_BrowserCurrentDir = scenesDir;
        }
        TimeGUI::SameLine();

        TimeGUI::SetNextItemWidth(-1);
        TEString displayDir = EditorUtils::MakeProjectRelative(s_BrowserCurrentDir, Project::GetProjectDirectory());
        TimeGUI::InputText("##BrowserPathDisplay", displayDir, TimeGUIInputTextFlags_ReadOnly);

        TimeGUI::PopStyleVar();
        TimeGUI::Separator();

        // 2. Main Content Split: Left Navigation / Right File List
        TimeGUI::Columns(2, "##FileBrowserColumns", true);
        TimeGUI::SetColumnWidth(0, 200.0f);

        // Left Navigation
        TimeGUI::BeginChild("##BrowserQuickNav", TEVector2(0, 320.0f), true);
        TimeGUI::TextColored(TEColor(0.5f, 0.7f, 1.0f, 1.0f), "Project Folders");
        TimeGUI::Separator();

        TEString projDir = Project::GetProjectDirectory();
        if (!projDir.empty())
        {
            if (TimeGUI::Selectable(" Project Root", s_BrowserCurrentDir == projDir))
                s_BrowserCurrentDir = projDir;
            if (TimeGUI::Selectable(" Assets", s_BrowserCurrentDir == assetsDir))
                s_BrowserCurrentDir = assetsDir;
            if (TimeGUI::Selectable(" Scenes", s_BrowserCurrentDir == scenesDir))
                s_BrowserCurrentDir = scenesDir;
            TEString scriptsDir = assetsDir / "Scripts";
            if (TimeGUI::Selectable(" Scripts", s_BrowserCurrentDir == scriptsDir))
                s_BrowserCurrentDir = scriptsDir;
            TEString texturesDir = assetsDir / "Textures";
            if (TimeGUI::Selectable(" Textures", s_BrowserCurrentDir == texturesDir))
                s_BrowserCurrentDir = texturesDir;
        }
        TimeGUI::EndChild();

        TimeGUI::NextColumn();

        // Right File List
        TimeGUI::BeginChild("##BrowserItemsList", TEVector2(0, 320.0f), true);

        if (!s_BrowserCurrentDir.empty() && TEFileSystem::Exists(s_BrowserCurrentDir))
        {
            auto subdirs = TEFileSystem::GetDirectories(s_BrowserCurrentDir, false);
            for (const auto &dir : subdirs)
            {
                TEString folderName = dir.GetFilename();
                if (folderName.empty())
                    folderName = dir;

                TEString label = "[Folder]  " + folderName;
                if (TimeGUI::Selectable(label.c_str(), false, TimeGUISelectableFlags_AllowDoubleClick))
                {
                    if (TimeGUI::IsMouseDoubleClicked(0))
                    {
                        s_BrowserCurrentDir = dir;
                    }
                }
            }

            auto files = TEFileSystem::GetFiles(s_BrowserCurrentDir, "", false);
            for (const auto &file : files)
            {
                TEString ext = file.GetExtension();
                if (!s_CurrentBrowserConfig.FilterExtension.empty() &&
                    !ext.Equals(s_CurrentBrowserConfig.FilterExtension, ESearchCase::IgnoreCase))
                    continue;

                TEString fileName = file.GetFilename();
                bool isSelected = (s_BrowserSelectedFile == file);

                TEString label = "[File]    " + fileName;
                if (TimeGUI::Selectable(label.c_str(), isSelected, TimeGUISelectableFlags_AllowDoubleClick))
                {
                    s_BrowserSelectedFile = file;
                    if (s_CurrentBrowserConfig.AllowFilenameInput)
                    {
                        s_BrowserFilenameInput = file.GetStem();
                    }

                    if (TimeGUI::IsMouseDoubleClicked(0))
                    {
                        if (s_BrowserCallback)
                            s_BrowserCallback(file);
                        s_FileBrowserOpen = false;
                        TimeGUI::CloseCurrentPopup();
                    }
                }
            }
        }
        else
        {
            TimeGUI::TextDisabled("Directory not found.");
        }

        TimeGUI::EndChild();
        TimeGUI::Columns(1);
        TimeGUI::Separator();

        // 3. Bottom Controls
        TimeGUI::Spacing();
        if (s_CurrentBrowserConfig.AllowFilenameInput)
        {
            TimeGUI::Text("File Name:");
            TimeGUI::SameLine(90.0f);
            TimeGUI::SetNextItemWidth(420.0f);
            TimeGUI::InputText("##BrowserFileNameInput", s_BrowserFilenameInput);
            if (!s_CurrentBrowserConfig.FilterExtension.empty())
            {
                TimeGUI::SameLine();
                TimeGUI::TextDisabled(s_CurrentBrowserConfig.FilterExtension.c_str());
            }
        }
        else
        {
            TimeGUI::Text("Selected:");
            TimeGUI::SameLine(90.0f);
            TimeGUI::TextColored(TEColor(0.8f, 0.9f, 1.0f, 1.0f), "%s", s_BrowserSelectedFile.GetFilename().c_str());
        }

        // Action Buttons
        TimeGUI::Spacing();
        TimeGUI::SetCursorPosX(TimeGUI::GetWindowWidth() - 220.0f);

        TEString actionText =
            s_CurrentBrowserConfig.ActionButtonText.empty() ? "Select" : s_CurrentBrowserConfig.ActionButtonText;
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.18f, 0.50f, 0.85f, 0.95f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.24f, 0.60f, 0.95f, 1.0f));

        if (TimeGUI::Button(actionText.c_str(), TEVector2(95.0f, 28.0f)))
        {
            TEString chosenPath;
            if (s_CurrentBrowserConfig.AllowFilenameInput)
            {
                if (!s_BrowserFilenameInput.empty())
                {
                    TEString finalName = s_BrowserFilenameInput;
                    if (!s_CurrentBrowserConfig.FilterExtension.empty() &&
                        !finalName.EndsWith(s_CurrentBrowserConfig.FilterExtension, ESearchCase::IgnoreCase))
                    {
                        finalName += s_CurrentBrowserConfig.FilterExtension;
                    }
                    chosenPath = s_BrowserCurrentDir / finalName;
                }
            }
            else
            {
                chosenPath = s_BrowserSelectedFile;
            }

            if (!chosenPath.empty())
            {
                if (s_BrowserCallback)
                    s_BrowserCallback(chosenPath);
                s_FileBrowserOpen = false;
                TimeGUI::CloseCurrentPopup();
            }
        }

        TimeGUI::PopStyleColor(2);

        TimeGUI::SameLine();
        if (TimeGUI::Button("Cancel", TEVector2(95.0f, 28.0f)))
        {
            s_FileBrowserOpen = false;
            TimeGUI::CloseCurrentPopup();
        }

        TimeGUI::EndPopup();
    }
}

void EditorUtils::Log(const TEString &category, const TEString &message, const TEString &level, const TEVector4 &color)
{
    (void)color;
    if (level == "ERROR" || level == "CRITICAL" || level == "FATAL")
    {
        TE_CORE_ERROR("[{0}] {1}", category, message);
    }
    else if (level == "WARN" || level == "WARNING")
    {
        TE_CORE_WARN("[{0}] {1}", category, message);
    }
    else
    {
        TE_CORE_INFO("[{0}] {1}", category, message);
    }
}

namespace
{
static uint64_t s_CachedTypePickerGen = 0;
static TEArray<TETypeDescriptor> s_CachedTypeDescriptors;

static void EnsureTypePickerCache()
{
    auto &reg = TEReflectionRegistry::Get();
    static bool s_BuiltinsRegistered = false;
    if (!s_BuiltinsRegistered)
    {
        AssetRegistry::RegisterBuiltinAssetTypes();
        s_BuiltinsRegistered = true;
    }
    uint64_t gen = reg.GetGeneration();
    if (gen != s_CachedTypePickerGen)
    {
        s_CachedTypeDescriptors = reg.GetAssignableTypes(TETypeFilter_All);
        s_CachedTypePickerGen = gen;
    }
}

static TEColor GetTypeKindColor(TETypeKind kind)
{
    switch (kind)
    {
    case TETypeKind::Primitive:
        return TEColor(0.35f, 0.85f, 0.55f, 1.0f);
    case TETypeKind::Enum:
        return TEColor(0.95f, 0.75f, 0.25f, 1.0f);
    case TETypeKind::Struct:
        return TEColor(0.30f, 0.65f, 0.98f, 1.0f);
    case TETypeKind::Asset:
        return TEColor(0.85f, 0.45f, 0.95f, 1.0f);
    case TETypeKind::Class:
        return TEColor(0.25f, 0.85f, 0.95f, 1.0f);
    }
    return TEColor::White();
}

static uint64_t s_CachedAssetGen = 0;
static uint64_t s_CachedAssetRefGen = 0;
static TEString s_CachedDiskAssetDir;
static TEMap<TEString, TEArray<TEString>> s_DiskFilesByExt;
static TEMap<TEString, TEArray<TEPair<AssetHandle, TEString>>> s_CachedAssetsByType;

static void EnsureDiskAssetIndex()
{
    TEString assetDir = Project::GetAssetDirectory();
    if (assetDir == s_CachedDiskAssetDir && !s_DiskFilesByExt.IsEmpty())
        return;
    s_CachedDiskAssetDir = assetDir;
    s_DiskFilesByExt.Clear();
    s_CachedAssetsByType.Clear();

    auto indexDir = [](const TEString &dir)
    {
        if (dir.IsEmpty() || !TEFileSystem::Exists(dir))
            return;
        TEArray<TEString> allFiles = TEFileSystem::GetFiles(dir, "", true);
        for (size_t i = 0; i < allFiles.Num(); ++i)
        {
            TEString ext = allFiles[i].GetExtension().ToLower();
            if (!ext.IsEmpty())
                s_DiskFilesByExt[ext].Add(allFiles[i]);
        }
    };

    indexDir(assetDir);
    indexDir("Resources");
}

static const TEArray<TEPair<AssetHandle, TEString>> &GetCachedAssetsForType(const TEString &assetType)
{
    EnsureTypePickerCache();
    EnsureDiskAssetIndex();

    uint64_t assetGen = AssetRegistry::GetGeneration();
    uint64_t refGen = TEReflectionRegistry::Get().GetGeneration();
    if (assetGen != s_CachedAssetGen || refGen != s_CachedAssetRefGen)
    {
        s_CachedAssetsByType.Clear();
        s_CachedAssetGen = assetGen;
        s_CachedAssetRefGen = refGen;
    }

    if (auto *cached = s_CachedAssetsByType.Find(assetType))
        return *cached;

    TEArray<TEPair<AssetHandle, TEString>> queried = AssetRegistry::GetAssetsByType(assetType);
    TESet<TEString> seenPaths;
    TESet<TEString> seenTeAssetKeys;
    auto makeStemKey = [](const TEString &path) -> TEString
    {
        TEString norm = path.LexicallyNormal();
        TEString parent = norm.GetParentPath().ToLower();
        TEString stem = norm.GetStem().ToLower();
        return parent + "/" + stem;
    };

    for (size_t i = 0; i < queried.Num(); ++i)
    {
        TEString norm = queried[i].Value.LexicallyNormal();
        seenPaths.Add(norm.ToLower());
        if (norm.GetExtension().Equals(".teasset", ESearchCase::IgnoreCase))
            seenTeAssetKeys.Add(makeStemKey(norm));
    }

    // Merge unopened project assets matching registered extensions without mutating AssetRegistry handles.
    // Prefer .teasset over raw source files (e.g. .png) sharing the same directory and stem.
    TEArray<TEString> exts = TEReflectionRegistry::Get().GetExtensionsForAssetType(assetType);
    for (size_t e = 0; e < exts.Num(); ++e)
    {
        TEString lowerExt = exts[e].ToLower();
        if (!lowerExt.Equals(".teasset", ESearchCase::IgnoreCase))
            continue;
        if (const auto *files = s_DiskFilesByExt.Find(lowerExt))
        {
            for (size_t f = 0; f < files->Num(); ++f)
            {
                if (!AssetRegistry::MatchesAssetType((*files)[f], assetType))
                    continue;
                TEString norm = (*files)[f].LexicallyNormal();
                TEString lowerNorm = norm.ToLower();
                if (!seenPaths.Contains(lowerNorm))
                {
                    seenPaths.Add(lowerNorm);
                    seenTeAssetKeys.Add(makeStemKey(norm));
                    queried.Add({0, (*files)[f]});
                }
            }
        }
    }

    for (size_t e = 0; e < exts.Num(); ++e)
    {
        TEString lowerExt = exts[e].ToLower();
        if (lowerExt.Equals(".teasset", ESearchCase::IgnoreCase))
            continue;
        if (const auto *files = s_DiskFilesByExt.Find(lowerExt))
        {
            for (size_t f = 0; f < files->Num(); ++f)
            {
                TEString norm = (*files)[f].LexicallyNormal();
                TEString lowerNorm = norm.ToLower();
                if (seenPaths.Contains(lowerNorm) || seenTeAssetKeys.Contains(makeStemKey(norm)))
                    continue;
                seenPaths.Add(lowerNorm);
                queried.Add({0, (*files)[f]});
            }
        }
    }

    // Also drop any raw AssetRegistry entry superseded by a .teasset with the same directory and stem.
    if (!seenTeAssetKeys.IsEmpty())
    {
        TEArray<TEPair<AssetHandle, TEString>> deduped;
        deduped.Reserve(queried.Num());
        for (size_t i = 0; i < queried.Num(); ++i)
        {
            const TEString &p = queried[i].Value;
            if (!p.GetExtension().Equals(".teasset", ESearchCase::IgnoreCase) &&
                seenTeAssetKeys.Contains(makeStemKey(p)))
                continue;
            deduped.Add(queried[i]);
        }
        s_CachedAssetsByType[assetType] = deduped;
    }
    else
    {
        s_CachedAssetsByType[assetType] = queried;
    }
    return s_CachedAssetsByType[assetType];
}
} // namespace

TEColor EditorUtils::GetTypeColor(const TEString &typeName)
{
    if (const TETypeDescriptor *desc = TEReflectionRegistry::Get().FindDescriptor(typeName))
        return GetTypeKindColor(desc->Kind);
    return TEColor(0.7f, 0.7f, 0.7f, 1.0f);
}

bool EditorUtils::DrawTypePicker(const TEString &id, TEString &inOutTypeName, TEContainerKind *inOutContainer,
                                 uint32_t filterFlags, TEString *inOutKeyTypeName)
{
    bool changed = false;
    EnsureTypePickerCache();

    static TEString s_SearchQuery;
    TEString display = inOutTypeName.IsEmpty() ? "[Select Type]" : inOutTypeName;

    TEColor pillColor = GetTypeColor(inOutTypeName);

    TimeGUI::PushStyleColor(TimeGUICol_Text, pillColor);
    bool openCombo = TimeGUI::BeginCombo(("##TypePicker_" + id).c_str(), display.c_str());
    TimeGUI::PopStyleColor();

    if (openCombo)
    {
        TimeGUI::SetNextItemWidth(180.0f);
        TimeGUI::InputTextWithHint(("##TypeSearch_" + id).c_str(), "Search types...", s_SearchQuery);
        TimeGUI::Separator();

        auto drawCategory = [&](const char *categoryLabel, TETypeKind kind)
        {
            bool anyMatch = false;
            for (size_t i = 0; i < s_CachedTypeDescriptors.Num(); ++i)
            {
                const TETypeDescriptor &d = s_CachedTypeDescriptors[i];
                if (d.Kind != kind || !d.MatchesFilter(filterFlags))
                    continue;
                if (!s_SearchQuery.IsEmpty() && !d.Name.Contains(s_SearchQuery, ESearchCase::IgnoreCase))
                    continue;
                anyMatch = true;
                break;
            }
            if (!anyMatch)
                return;

            TimeGUI::TextColored(GetTypeKindColor(kind), "%s", categoryLabel);
            for (size_t i = 0; i < s_CachedTypeDescriptors.Num(); ++i)
            {
                const TETypeDescriptor &d = s_CachedTypeDescriptors[i];
                if (d.Kind != kind || !d.MatchesFilter(filterFlags))
                    continue;
                if (!s_SearchQuery.IsEmpty() && !d.Name.Contains(s_SearchQuery, ESearchCase::IgnoreCase))
                    continue;

                bool selected = (inOutTypeName == d.Name);
                TEString itemLabel = d.IsBitmask ? ("  " + d.DisplayName + " [Flags]") : ("  " + d.DisplayName);
                if (TimeGUI::Selectable((itemLabel + "##" + id + "_" + d.Name).c_str(), selected))
                {
                    inOutTypeName = d.Name;
                    changed = true;
                }
            }
        };

        if (filterFlags & TETypeFilter_Primitive)
            drawCategory("Primitives", TETypeKind::Primitive);
        if (filterFlags & TETypeFilter_Enum)
            drawCategory("Enums", TETypeKind::Enum);
        if (filterFlags & TETypeFilter_Struct)
            drawCategory("Structs", TETypeKind::Struct);
        if (filterFlags & TETypeFilter_Asset)
            drawCategory("Assets", TETypeKind::Asset);
        if (filterFlags & TETypeFilter_Class)
            drawCategory("Classes", TETypeKind::Class);

        TimeGUI::EndCombo();
    }

    if (inOutContainer != nullptr)
    {
        auto getContainerIcon = [](TEContainerKind kind) -> const char *
        {
            switch (kind)
            {
            case TEContainerKind::Array:
                return "UI/ArrayContainerIcon";
            case TEContainerKind::Set:
                return "UI/SetContainerIcon";
            case TEContainerKind::Map:
                return "UI/MapContainerIcon";
            case TEContainerKind::Single:
            default:
                return "UI/SingleContainerIcon";
            }
        };
        auto getContainerLabel = [](TEContainerKind kind) -> const char *
        {
            switch (kind)
            {
            case TEContainerKind::Array:
                return "Array";
            case TEContainerKind::Set:
                return "Set";
            case TEContainerKind::Map:
                return "Map";
            case TEContainerKind::Single:
            default:
                return "Single";
            }
        };

        TEString popupId = "##ContainerPopup_" + id;
        TimeGUI::SameLine();
        if (EditorUtils::ButtonWithIcon("##Cnt_" + id, getContainerIcon(*inOutContainer)))
        {
            TimeGUI::OpenPopup(popupId.c_str());
        }
        if (TimeGUI::IsItemHovered())
        {
            TEString tip = TEString("Container: ") + getContainerLabel(*inOutContainer) + " (Click to change)";
            TimeGUI::SetTooltip(tip.c_str());
        }

        if (TimeGUI::BeginPopup(popupId.c_str()))
        {
            const TEContainerKind kinds[4] = {TEContainerKind::Single, TEContainerKind::Array, TEContainerKind::Set,
                                              TEContainerKind::Map};
            for (int k = 0; k < 4; ++k)
            {
                TEContainerKind kind = kinds[k];
                const char *lbl = getContainerLabel(kind);
                if (EditorUtils::ButtonWithIcon(
                        TEString(lbl) + "##CntOpt_" + id + "_" + TEString::FromInt(k), getContainerIcon(kind),
                        (*inOutContainer == kind) ? SemanticPrimaryTint() : TEVector4(0.0f, 0.0f, 0.0f, 0.0f),
                        TEVector2(105.0f, 0.0f)))
                {
                    if (*inOutContainer != kind)
                    {
                        *inOutContainer = kind;
                        changed = true;
                    }
                    TimeGUI::CloseCurrentPopup();
                }
            }
            TimeGUI::EndPopup();
        }

        if (*inOutContainer == TEContainerKind::Map && inOutKeyTypeName != nullptr)
        {
            if (inOutKeyTypeName->IsEmpty())
                *inOutKeyTypeName = "String";
            TimeGUI::SameLine();
            TimeGUI::TextDisabled("Key:");
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(100.0f);
            if (DrawTypePicker(id + "_MapKey", *inOutKeyTypeName, nullptr,
                               TETypeFilter_Primitive | TETypeFilter_Enum | TETypeFilter_Asset, nullptr))
            {
                changed = true;
            }
        }
    }

    return changed;
}

bool EditorUtils::DrawAssetPicker(const TEString &label, AssetHandle &handle, const TEString &expectedAssetType,
                                  bool *outDirty)
{
    bool changed = false;
    TEString typeLabel = expectedAssetType.IsEmpty() ? "Asset" : expectedAssetType;
    TEString currentName = "[None - " + typeLabel + "]";
    if (handle != 0)
    {
        TEString path = AssetRegistry::GetPath(handle);
        if (!path.empty())
            currentName = path.GetStem();
        else
            currentName = typeLabel + " #" + TEString::FromUInt64(handle);
    }

    if (!label.StartsWith("##"))
    {
        TimeGUI::Text("%s", label.c_str());
        TimeGUI::SameLine();
    }
    float clearReserve = (handle != 0) ? 28.0f : 0.0f;
    TimeGUI::SetNextItemWidth(Max(60.0f, TimeGUI::GetContentRegionAvail().x - clearReserve));

    static TEString s_AssetSearch;
    if (TimeGUI::BeginCombo(("##" + label + "_AssetCombo").c_str(), currentName.c_str()))
    {
        TimeGUI::SetNextItemWidth(180.0f);
        TimeGUI::InputTextWithHint(("##AssetSearch_" + label).c_str(), "Search...", s_AssetSearch);
        TimeGUI::Separator();

        if (TimeGUI::Selectable("[None]", handle == 0))
        {
            handle = 0;
            changed = true;
        }

        const auto &assets = GetCachedAssetsForType(typeLabel);
        for (size_t i = 0; i < assets.Num(); ++i)
        {
            AssetHandle aHandle = assets[i].Key;
            const TEString &aPath = assets[i].Value;
            TEString displayName = aPath.GetStem();
            if (!s_AssetSearch.IsEmpty() && !displayName.Contains(s_AssetSearch, ESearchCase::IgnoreCase))
                continue;
            bool isSelected =
                (aHandle != 0 && handle == aHandle) ||
                (handle != 0 && AssetRegistry::GetPath(handle).LexicallyNormal() == aPath.LexicallyNormal());
            TEString itemId = displayName + "##" + TEString::FromUInt64(static_cast<uint64_t>(i)) + "_" +
                              TEString::FromUInt64(aHandle);
            if (TimeGUI::Selectable(itemId.c_str(), isSelected))
            {
                handle = (aHandle != 0) ? aHandle : AssetRegistry::RegisterPath(aPath);
                changed = true;
            }
        }
        TimeGUI::EndCombo();
    }

    // Drag & Drop target accepting any extension registered for expectedAssetType
    if (TimeGUI::BeginDragDropTarget())
    {
        if (const auto *payload = TimeGUI::AcceptDragDropPayload("TE_DND_ASSET_PATH"))
        {
            TEString assetPath = TEString((const char *)payload->Data, payload->DataSize);
            TEString ext = assetPath.GetExtension();
            bool matches = false;
            if (ext.Equals(".teasset", ESearchCase::IgnoreCase))
            {
                matches = AssetRegistry::MatchesAssetType(assetPath, typeLabel);
            }
            else
            {
                TEArray<TEString> allowed = TEReflectionRegistry::Get().GetExtensionsForAssetType(typeLabel);
                matches = (allowed.Num() == 0) && (typeLabel.IsEmpty() || typeLabel == "Asset" || typeLabel == "Any");
                for (size_t i = 0; i < allowed.Num(); ++i)
                {
                    if (ext.Equals(allowed[i], ESearchCase::IgnoreCase))
                    {
                        matches = true;
                        break;
                    }
                }
            }
            if (matches)
            {
                handle = AssetRegistry::RegisterPath(assetPath);
                changed = true;
            }
        }
        TimeGUI::EndDragDropTarget();
    }

    if (handle != 0)
    {
        TimeGUI::SameLine();
        if (TimeGUI::Button(("X##Clear_" + label).c_str()))
        {
            handle = 0;
            changed = true;
        }
    }

    if (changed && outDirty)
        *outDirty = true;

    return changed;
}

bool EditorUtils::DrawAssetPathPicker(const TEString &label, TEString &assetPath, const TEString &expectedAssetType,
                                      bool *outDirty)
{
    AssetHandle handle = assetPath.IsEmpty() ? 0 : AssetRegistry::RegisterPath(assetPath);
    bool changed = DrawAssetPicker(label, handle, expectedAssetType, outDirty);
    if (changed)
    {
        assetPath = (handle != 0) ? AssetRegistry::GetPath(handle) : TEString("");
    }
    return changed;
}

bool EditorUtils::DrawPropertyValueEditor(const TEString &label, DataPropertyValue &value, bool *outDirty)
{
    bool changed = false;

    if (value.Container == TEContainerKind::Array || value.Type == EDataPropertyType::Array)
    {
        TEString elemType = value.GetTypeName();
        auto &elems = value.EnsureArrayElements();
        if (TimeGUI::TreeNodeEx((label + " [" + TEString::FromInt(elems.Num()) + " " + elemType + "]").c_str()))
        {
            if (TimeGUI::Button(("+ Add Element##" + label).c_str()))
            {
                elems.Add(DataPropertyValue::CreateDefaultForType(elemType, TEContainerKind::Single));
                changed = true;
            }
            int removeIdx = -1;
            for (size_t i = 0; i < elems.Num(); ++i)
            {
                TEString elemLabel = "[" + TEString::FromInt(static_cast<int>(i)) + "]##" + label;
                if (DrawPropertyValueEditor(elemLabel, elems[i], outDirty))
                    changed = true;
                TimeGUI::SameLine();
                if (TimeGUI::Button(("X##Rem_" + label + "_" + TEString::FromInt(static_cast<int>(i))).c_str()))
                    removeIdx = static_cast<int>(i);
            }
            if (removeIdx >= 0)
            {
                elems.RemoveAt(static_cast<size_t>(removeIdx));
                changed = true;
            }
            TimeGUI::TreePop();
        }
        if (changed && outDirty)
            *outDirty = true;
        return changed;
    }

    if (value.Container == TEContainerKind::Map || value.Type == EDataPropertyType::Map)
    {
        TEString valType = value.GetTypeName();
        TEString keyType = value.GetKeyTypeName();
        auto &entries = value.EnsureMapEntries();
        if (TimeGUI::TreeNodeEx((label + " {" + TEString::FromInt(static_cast<int>(entries.Num())) + " " + keyType +
                                 "->" + valType + "}")
                                    .c_str()))
        {
            if (TimeGUI::Button(("+ Add Entry##" + label).c_str()))
            {
                entries.Add({DataPropertyValue::CreateDefaultForType(keyType, TEContainerKind::Single),
                             DataPropertyValue::CreateDefaultForType(valType, TEContainerKind::Single)});
                changed = true;
            }
            int removeIdx = -1;
            for (size_t i = 0; i < entries.Num(); ++i)
            {
                TEString idxStr = TEString::FromInt(static_cast<int>(i));
                if (DrawPropertyValueEditor("Key[" + idxStr + "]##mapk_" + label, entries[i].Key, outDirty))
                    changed = true;
                TimeGUI::SameLine();
                if (DrawPropertyValueEditor("Val[" + idxStr + "]##mapv_" + label, entries[i].Value, outDirty))
                    changed = true;
                TimeGUI::SameLine();
                if (TimeGUI::Button(("X##MapRem_" + label + "_" + idxStr).c_str()))
                    removeIdx = static_cast<int>(i);
            }
            if (removeIdx >= 0)
            {
                entries.RemoveAt(static_cast<size_t>(removeIdx));
                changed = true;
            }
            TimeGUI::TreePop();
        }
        if (changed && outDirty)
            *outDirty = true;
        return changed;
    }

    if (value.Container == TEContainerKind::Set || value.Type == EDataPropertyType::Set)
    {
        TEString elemType = value.GetTypeName();
        auto &elems = value.EnsureSetElements();
        if (TimeGUI::TreeNodeEx(
                (label + " {" + TEString::FromInt(static_cast<int>(elems.Num())) + " unique " + elemType + "}")
                    .c_str()))
        {
            if (TimeGUI::Button(("+ Add Item##" + label).c_str()))
            {
                elems.Add(DataPropertyValue::CreateDefaultForType(elemType, TEContainerKind::Single));
                changed = true;
            }
            int removeIdx = -1;
            for (size_t i = 0; i < elems.Num(); ++i)
            {
                TEString idxStr = TEString::FromInt(static_cast<int>(i));
                if (DrawPropertyValueEditor("[" + idxStr + "]##set_" + label, elems[i], outDirty))
                    changed = true;
                TimeGUI::SameLine();
                if (TimeGUI::Button(("X##SetRem_" + label + "_" + idxStr).c_str()))
                    removeIdx = static_cast<int>(i);
            }
            if (removeIdx >= 0)
            {
                elems.RemoveAt(static_cast<size_t>(removeIdx));
                changed = true;
            }
            TimeGUI::TreePop();
        }
        if (changed && outDirty)
            *outDirty = true;
        return changed;
    }

    switch (value.Type)
    {
    case EDataPropertyType::Int:
    {
        int v = value.IntVal;
        if (TimeGUI::DragInt(label.c_str(), &v))
        {
            value.IntVal = v;
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Int64:
    {
        int v = static_cast<int>(value.Int64Val);
        if (TimeGUI::DragInt(label.c_str(), &v))
        {
            value.Int64Val = static_cast<int64_t>(v);
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Float:
    {
        if (TimeGUI::DragFloat(label.c_str(), &value.FloatVal, 0.1f))
            changed = true;
        break;
    }
    case EDataPropertyType::Double:
    {
        float v = static_cast<float>(value.DoubleVal);
        if (TimeGUI::DragFloat(label.c_str(), &v, 0.1f))
        {
            value.DoubleVal = static_cast<double>(v);
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Bool:
    {
        if (TimeGUI::Checkbox(label.c_str(), &value.BoolVal))
            changed = true;
        break;
    }
    case EDataPropertyType::String:
    {
        TEString s = value.GetStringVal();
        if (TimeGUI::InputText(label.c_str(), s))
        {
            value.SetStringVal(s);
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Vector2:
    {
        float v[2] = {value.Vec2Val.x, value.Vec2Val.y};
        if (TimeGUI::DragFloat2(label.c_str(), v, 0.1f))
        {
            value.Vec2Val = TEVector2(v[0], v[1]);
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Vector3:
    {
        float v[3] = {value.Vec3Val.x, value.Vec3Val.y, value.Vec3Val.z};
        if (TimeGUI::DragFloat3(label.c_str(), v, 0.1f))
        {
            value.Vec3Val = TEVector(v[0], v[1], v[2]);
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Vector4:
    {
        float v[4] = {value.Vec4Val.x, value.Vec4Val.y, value.Vec4Val.z, value.Vec4Val.w};
        if (TimeGUI::DragFloat4(label.c_str(), v, 0.1f))
        {
            value.Vec4Val = TEVector4(v[0], v[1], v[2], v[3]);
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Color:
    {
        float c[4] = {value.ColorVal.r, value.ColorVal.g, value.ColorVal.b, value.ColorVal.a};
        if (TimeGUI::ColorEdit4(label.c_str(), c))
        {
            value.ColorVal = TEColor(c[0], c[1], c[2], c[3]);
            changed = true;
        }
        break;
    }
    case EDataPropertyType::AssetHandle:
    {
        if (DrawAssetPicker(label, value.HandleVal, value.GetTypeName(), outDirty))
            changed = true;
        break;
    }
    case EDataPropertyType::ObjectRef:
    {
        int v = static_cast<int>(value.HandleVal);
        if (TimeGUI::DragInt((label + " (ObjectID)").c_str(), &v))
        {
            value.HandleVal = v >= 0 ? static_cast<uint64_t>(v) : 0;
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Enum:
    {
        TEString typeName = value.GetTypeName();
        const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(typeName);
        if (en && en->Entries.Num() > 0)
        {
            if (en->IsBitmask)
            {
                TEString preview = en->FormatFlags(value.EnumVal);
                if (TimeGUI::BeginCombo(label.c_str(), preview.c_str()))
                {
                    if (TimeGUI::Selectable("None (Clear)", value.EnumVal == 0))
                    {
                        value.EnumVal = 0;
                        value.SetEnumName("None");
                        changed = true;
                    }
                    TimeGUI::Separator();
                    for (size_t i = 0; i < en->Entries.Num(); ++i)
                    {
                        const TEEnumEntry &entry = en->Entries[i];
                        if (entry.Value == 0)
                            continue;
                        bool hasFlag = (value.EnumVal & entry.Value) == entry.Value;
                        TEString checkLabel = entry.DisplayName + "##flag_" + TEString::FromInt64(entry.Value);
                        if (TimeGUI::Checkbox(checkLabel.c_str(), &hasFlag))
                        {
                            if (hasFlag)
                                value.EnumVal |= entry.Value;
                            else
                                value.EnumVal &= ~entry.Value;
                            value.SetEnumName(en->FormatFlags(value.EnumVal));
                            changed = true;
                        }
                    }
                    TimeGUI::EndCombo();
                }
            }
            else
            {
                TEString current = en->FindDisplayNameByValue(value.EnumVal);
                if (current.IsEmpty())
                    current = en->Entries[0].DisplayName;
                if (TimeGUI::BeginCombo(label.c_str(), current.c_str()))
                {
                    for (size_t i = 0; i < en->Entries.Num(); ++i)
                    {
                        const TEEnumEntry &entry = en->Entries[i];
                        bool selected = (value.EnumVal == entry.Value);
                        if (TimeGUI::Selectable(entry.DisplayName.c_str(), selected))
                        {
                            value.EnumVal = entry.Value;
                            value.SetEnumName(entry.Name);
                            changed = true;
                        }
                    }
                    TimeGUI::EndCombo();
                }
            }
        }
        else
        {
            int v = static_cast<int>(value.EnumVal);
            if (TimeGUI::DragInt(label.c_str(), &v))
            {
                value.EnumVal = static_cast<int64_t>(v);
                changed = true;
            }
        }
        break;
    }
    case EDataPropertyType::Struct:
    {
        TEString typeName = value.GetTypeName();
        auto &fields = value.EnsureStructFields();
        if (TimeGUI::TreeNodeEx((label + " (" + typeName + ")").c_str()))
        {
            if (const TEStruct *st = TEReflectionRegistry::Get().FindStruct(typeName))
            {
                for (size_t i = 0; i < st->Properties.Num(); ++i)
                {
                    const TEProperty &prop = st->Properties[i];
                    if (!fields.Find(prop.GetName()))
                        fields[prop.GetName()] =
                            DataPropertyValue::CreateDefaultForType(prop.GetTypeName(), prop.GetContainerKind());
                    if (DrawPropertyValueEditor(prop.GetName() + "##" + label + "_" + prop.GetName(),
                                                fields[prop.GetName()], outDirty))
                        changed = true;
                }
            }
            TimeGUI::TreePop();
        }
        break;
    }
    case EDataPropertyType::ClassRef:
    {
        TEString className = value.GetClassRefName();
        if (DrawTypePicker(label, className, nullptr, TETypeFilter_Class))
        {
            value.SetClassRefName(className);
            changed = true;
        }
        break;
    }
    case EDataPropertyType::Array:
    case EDataPropertyType::Map:
    case EDataPropertyType::Set:
        break;
    }

    if (changed && outDirty)
        *outDirty = true;

    return changed;
}

bool EditorUtils::DrawPropertySpecEditor(const TEString &id, TEPropertySpec &spec, TEMemberModifiers modifiers,
                                         const TEArray<TEString> *conditionCandidates,
                                         const TEArray<TEString> *onRepCandidates)
{
    bool changed = false;
    TimeGUI::PushID(id.c_str());

    // 1. Presentation
    TimeGUI::TextDisabled("Presentation");
    if (TimeGUI::InputTextWithHint("Display Name##dn", "Override display name...", spec.DisplayName))
        changed = true;
    if (TimeGUI::InputTextWithHint("Category##cat", "e.g. Combat|Stats|Health", spec.Category))
        changed = true;
    if (TimeGUI::InputTextWithHint("Tooltip##tt", "Designer hover tooltip...", spec.Tooltip))
        changed = true;

    // 2. Editability & Edit Condition
    TimeGUI::Separator();
    TimeGUI::TextDisabled("Editability & Condition");
    bool isReadOnly = (spec.Editability == TEPropertyEditability::ReadOnly);
    if (TimeGUI::Checkbox("Read Only##ro", &isReadOnly))
    {
        spec.Editability = isReadOnly ? TEPropertyEditability::ReadOnly : TEPropertyEditability::EditAnywhere;
        changed = true;
    }

    if (TimeGUI::InputTextWithHint("Edit Condition##ec", "e.g. bUseShield && !bLocked", spec.EditCondition))
    {
        if (spec.EditCondition.IsEmpty())
            spec.EditConditionHides = false;
        changed = true;
    }
    if (conditionCandidates && !conditionCandidates->IsEmpty())
    {
        if (TimeGUI::BeginCombo("Pick Condition##ecpick", "Insert bool var/func..."))
        {
            for (size_t i = 0; i < conditionCandidates->Num(); ++i)
            {
                const TEString &cand = (*conditionCandidates)[i];
                if (TimeGUI::Selectable(cand.c_str(), spec.EditCondition == cand))
                {
                    spec.EditCondition = cand;
                    changed = true;
                }
            }
            TimeGUI::EndCombo();
        }
    }
    if (!spec.EditCondition.IsEmpty())
    {
        if (TimeGUI::Checkbox("Hide When False (EditConditionHides)##ech", &spec.EditConditionHides))
            changed = true;
    }

    // 3. Persistence (mutually exclusive)
    TimeGUI::Separator();
    TimeGUI::TextDisabled("Persistence");
    const char *kPersistLabels[] = {"Default (Serialized)", "Transient", "Config"};
    int persistIdx = static_cast<int>(spec.Persistence);
    if (TimeGUI::BeginCombo("Persistence##pers", kPersistLabels[persistIdx]))
    {
        for (int p = 0; p < 3; ++p)
        {
            if (TimeGUI::Selectable(kPersistLabels[p], persistIdx == p))
            {
                spec.Persistence = static_cast<TEPropertyPersistence>(p);
                changed = true;
            }
        }
        TimeGUI::EndCombo();
    }

    // 4. Replication (hidden/disabled for static variables)
    TimeGUI::Separator();
    TimeGUI::TextDisabled("Replication");
    if (modifiers.IsStatic())
    {
        TimeGUI::TextDisabled("Static variables cannot be replicated.");
        spec.RepType = TEPropertyRepType::None;
        spec.RepMethod = TEPropertyRepMethod::Everyone;
        spec.OnRepFunc.Clear();
        spec.InitialOnly = false;
        spec.Reliability = TENetReliability::Reliable;
    }
    else
    {
        const char *kRepTypeLabels[] = {"Not Replicated", "Replicated", "OnRep Callback"};
        int repTypeIdx = static_cast<int>(spec.RepType);
        if (TimeGUI::BeginCombo("Replication Type##rt", kRepTypeLabels[repTypeIdx]))
        {
            for (int r = 0; r < 3; ++r)
            {
                if (TimeGUI::Selectable(kRepTypeLabels[r], repTypeIdx == r))
                {
                    spec.RepType = static_cast<TEPropertyRepType>(r);
                    if (spec.RepType == TEPropertyRepType::None)
                    {
                        spec.RepMethod = TEPropertyRepMethod::Everyone;
                        spec.OnRepFunc.Clear();
                        spec.InitialOnly = false;
                        spec.Reliability = TENetReliability::Reliable;
                    }
                    else if (spec.RepType == TEPropertyRepType::Replicated)
                    {
                        spec.OnRepFunc.Clear();
                    }
                    changed = true;
                }
            }
            TimeGUI::EndCombo();
        }

        if (spec.RepType == TEPropertyRepType::OnRep)
        {
            if (TimeGUI::InputTextWithHint("OnRep Function##onrep", "OnRep_MyVar", spec.OnRepFunc))
                changed = true;
            if (onRepCandidates && !onRepCandidates->IsEmpty())
            {
                if (TimeGUI::BeginCombo("Pick OnRep##onreppick", "Select callback..."))
                {
                    for (size_t i = 0; i < onRepCandidates->Num(); ++i)
                    {
                        const TEString &fn = (*onRepCandidates)[i];
                        if (TimeGUI::Selectable(fn.c_str(), spec.OnRepFunc == fn))
                        {
                            spec.OnRepFunc = fn;
                            changed = true;
                        }
                    }
                    TimeGUI::EndCombo();
                }
            }
        }

        if (spec.RepType != TEPropertyRepType::None)
        {
            const char *kMethodLabels[] = {"Everyone", "RepOwnerOnly", "SimulatedOnly", "ServerOnly"};
            int methodIdx = static_cast<int>(spec.RepMethod);
            if (TimeGUI::BeginCombo("Replication Method##rm", kMethodLabels[methodIdx]))
            {
                for (int m = 0; m < 4; ++m)
                {
                    if (TimeGUI::Selectable(kMethodLabels[m], methodIdx == m))
                    {
                        spec.RepMethod = static_cast<TEPropertyRepMethod>(m);
                        if (spec.RepMethod == TEPropertyRepMethod::ServerOnly)
                        {
                            spec.InitialOnly = false;
                            spec.Reliability = TENetReliability::Reliable;
                        }
                        changed = true;
                    }
                }
                TimeGUI::EndCombo();
            }

            if (spec.RepMethod != TEPropertyRepMethod::ServerOnly)
            {
                if (TimeGUI::Checkbox("Initial Only##init", &spec.InitialOnly))
                    changed = true;

                const char *kRelLabels[] = {"Reliable", "Unreliable"};
                int relIdx = static_cast<int>(spec.Reliability);
                if (TimeGUI::BeginCombo("Reliability##rel", kRelLabels[relIdx]))
                {
                    for (int rl = 0; rl < 2; ++rl)
                    {
                        if (TimeGUI::Selectable(kRelLabels[rl], relIdx == rl))
                        {
                            spec.Reliability = static_cast<TENetReliability>(rl);
                            changed = true;
                        }
                    }
                    TimeGUI::EndCombo();
                }
            }
        }
    }

    TEString err;
    if (!TEValidatePropertySpec(spec, modifiers, &err))
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.35f, 0.35f, 1.0f), "%s", err.c_str());
    }

    TimeGUI::PopID();
    return changed;
}

bool EditorUtils::DrawFunctionSpecEditor(const TEString &id, TEFunctionSpec &spec, TEMemberModifiers modifiers)
{
    bool changed = false;
    TimeGUI::PushID(id.c_str());

    // 1. Presentation
    TimeGUI::TextDisabled("Presentation");
    if (TimeGUI::InputTextWithHint("Display Name##fdn", "Override display name...", spec.DisplayName))
        changed = true;
    if (TimeGUI::InputTextWithHint("Category##fcat", "e.g. Combat|Actions", spec.Category))
        changed = true;
    if (TimeGUI::InputTextWithHint("Tooltip##ftt", "Function hover tooltip...", spec.Tooltip))
        changed = true;

    // 2. Execution Flow
    TimeGUI::Separator();
    TimeGUI::TextDisabled("Execution Flow");
    bool isPure = (spec.ExecFlags & TEFuncExec_Pure) != 0;
    bool isMultiOut = (spec.ExecFlags & TEFuncExec_MultiOut) != 0;
    bool isAsync = (spec.ExecFlags & TEFuncExec_Async) != 0;

    if (TimeGUI::Checkbox("Pure##fpure", &isPure))
    {
        if (isPure)
        {
            spec.ExecFlags = TEFuncExec_Pure;
            spec.Net.SetCallWire(TEFunctionCallWire::Unset);
            spec.Net.SetReliability(TENetReliability::Reliable);
        }
        else
        {
            spec.ExecFlags &= static_cast<uint8_t>(~TEFuncExec_Pure);
        }
        changed = true;
    }
    if (!isPure)
    {
        if (TimeGUI::Checkbox("MultiOut##fmulti", &isMultiOut))
        {
            if (isMultiOut)
            {
                spec.ExecFlags |= TEFuncExec_MultiOut;
                spec.Net.SetCallWire(TEFunctionCallWire::Unset);
                spec.Net.SetReliability(TENetReliability::Reliable);
            }
            else
            {
                spec.ExecFlags &= static_cast<uint8_t>(~TEFuncExec_MultiOut);
            }
            changed = true;
        }
        if (TimeGUI::Checkbox("Async##fasync", &isAsync))
        {
            if (isAsync)
            {
                spec.ExecFlags |= TEFuncExec_Async;
                spec.Net.SetCallWire(TEFunctionCallWire::Unset);
                spec.Net.SetReliability(TENetReliability::Reliable);
            }
            else
            {
                spec.ExecFlags &= static_cast<uint8_t>(~TEFuncExec_Async);
            }
            changed = true;
        }
    }

    // 3. Call Wire (RPC) — only when non-static, non-Pure, non-MultiOut, non-Async
    TimeGUI::Separator();
    TimeGUI::TextDisabled("Network Call Wire & Authority");
    const bool rpcAllowed = !modifiers.IsStatic() && (spec.ExecFlags == TEFuncExec_None);
    if (rpcAllowed)
    {
        const char *kWireLabels[] = {"(Local Call)", "Server", "Client", "Multicast"};
        int wireIdx = static_cast<int>(spec.Net.GetCallWire());
        if (TimeGUI::BeginCombo("Call Wire##fwire", kWireLabels[wireIdx]))
        {
            for (int w = 0; w < 4; ++w)
            {
                if (TimeGUI::Selectable(kWireLabels[w], wireIdx == w))
                {
                    spec.Net.SetCallWire(static_cast<TEFunctionCallWire>(w));
                    if (!spec.Net.HasCallWire())
                        spec.Net.SetReliability(TENetReliability::Reliable);
                    changed = true;
                }
            }
            TimeGUI::EndCombo();
        }

        if (spec.Net.HasCallWire())
        {
            const char *kRelLabels[] = {"Reliable", "Unreliable"};
            int relIdx = static_cast<int>(spec.Net.GetReliability());
            if (TimeGUI::BeginCombo("Reliability##frel", kRelLabels[relIdx]))
            {
                for (int rl = 0; rl < 2; ++rl)
                {
                    if (TimeGUI::Selectable(kRelLabels[rl], relIdx == rl))
                    {
                        spec.Net.SetReliability(static_cast<TENetReliability>(rl));
                        changed = true;
                    }
                }
                TimeGUI::EndCombo();
            }
        }
    }
    else
    {
        TimeGUI::TextDisabled("RPC Call Wire unavailable for static/Pure/MultiOut/Async functions.");
    }

    // 4. Authority Guard
    const char *kGuardLabels[] = {"(Unrestricted)", "ServerOnly", "LocalOnly"};
    int guardIdx = static_cast<int>(spec.Net.GetAuthorityGuard());
    if (TimeGUI::BeginCombo("Authority Guard##fguard", kGuardLabels[guardIdx]))
    {
        for (int g = 0; g < 3; ++g)
        {
            if (g == 1 && (spec.Net.IsClient() || spec.Net.IsMulticast()))
                continue;
            if (g == 2 && (spec.Net.IsServer() || spec.Net.IsMulticast()))
                continue;
            if (TimeGUI::Selectable(kGuardLabels[g], guardIdx == g))
            {
                spec.Net.SetAuthorityGuard(static_cast<TEFunctionAuthorityGuard>(g));
                changed = true;
            }
        }
        TimeGUI::EndCombo();
    }

    TEString err;
    if (!TEValidateFunctionSpec(spec, modifiers, &err))
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.35f, 0.35f, 1.0f), "%s", err.c_str());
    }

    TimeGUI::PopID();
    return changed;
}

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
namespace
{
static void EditorLog(const TEString &category, const TEString &message, const TEString &level)
{
    EditorUtils::Log(category, message, level);
}
} // namespace

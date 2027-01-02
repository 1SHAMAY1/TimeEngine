#include "PreRequisites.h"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Project/Project.hpp"
#include "SceneSerializer.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "Texture.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Layers/EditorLayer.hpp"
#include "MathUtils.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "TimeGUIToolkit.hpp"
#include "PropertyDrawers.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

// ── Panel helpers ────────────────────────────────────────────────────────────

EditorPanelComponent *EditorUtils::FindPanel(TERef<EditorLayer> /*editor*/, const TEString &id)
{
    return EditorWorld::FindPanel(id);
}

void EditorUtils::TogglePanel(TERef<EditorLayer> /*editor*/, const TEString &id) { EditorWorld::TogglePanelOpen(id); }

bool EditorUtils::IsPanelVisible(TERef<EditorLayer> /*editor*/, const TEString &id)
{
    return EditorWorld::IsPanelOpen(id);
}

// ── UI helpers ────────────────────────────────────────────────────────────────

void EditorUtils::DrawSectionHeader(const TEString &label) { TimeGUIToolkit::SectionHeader(label); }

void EditorUtils::DrawCenteredText(const TEString &label) { TimeGUI::Text(label); }

void EditorUtils::DrawHelpMarker(const TEString &text)
{
    TimeGUI::TextMuted("(?)");
    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::BeginTooltip();
        TimeGUI::Text(text);
        TimeGUI::EndTooltip();
    }
}

void EditorUtils::DrawBadge(const TEString &label, float r, float g, float b, float a)
{
    const TEVector2 textSz = TimeGUI::CalcTextSize(label);
    const TEVector2 pad(6.0f, 2.0f);
    const TEVector2 size(textSz.x + pad.x * 2.0f, textSz.y + pad.y * 2.0f);
    TimeGUI::Spacer(size);
    const TEVector4 rect = TimeGUI::GetItemRect();
    const TEVector2 rectMin(rect.x, rect.y);
    const TEVector2 rectMax(rect.x + size.x, rect.y + size.y);

    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    dl.AddRectFilled(rectMin, rectMax, TEColor(r, g, b, a), 4.0f);
    dl.AddText(TEVector2(rectMin.x + pad.x, rectMin.y + pad.y), label, TEColor(1.0f, 1.0f, 1.0f, 1.0f));
}

bool EditorUtils::BeginCard(const char *id, const char *header, bool autoResizeY, const char *description)
{
    CardConfig cfg;
    cfg.Width = UIDimension::Grow();
    cfg.Height = autoResizeY ? UIDimension::Fit() : UIDimension::Grow();
    cfg.Padding = 10.0f;
    cfg.ShowBorder = true;
    const bool open = TimeGUI::BeginCard(id ? TEString(id) : TEString("##Card"), cfg);
    if (open && header && header[0] != '\0')
        EditorUtils::SectionHeader(header, description);
    return open;
}

void EditorUtils::SectionHeader(const char *title, const char *description)
{
    if (!title || title[0] == '\0')
        return;
    const TimeGUITheme theme = TimeGUI::GetTheme();
    TimeGUI::TextColored(theme.TextPrimary, title);
    if (description && description[0] != '\0' && TimeGUI::IsItemHovered())
        TimeGUI::Tooltip(description);
    TimeGUI::Separator();
}

void EditorUtils::EndCard() { TimeGUI::EndCard(); }

static ButtonConfig MakeTintedButtonConfig(const TEVector4 &tint, const TEVector2 &size)
{
    ButtonConfig cfg;
    cfg.Width = (size.x > 0.0f) ? UIDimension::Px(size.x) : UIDimension::Fit();
    cfg.Height = (size.y > 0.0f) ? UIDimension::Px(size.y) : UIDimension::Fit();
    if (tint.w > 0.0f)
    {
        const float r = Clamp(tint.x, 0.0f, 1.0f);
        const float g = Clamp(tint.y, 0.0f, 1.0f);
        const float b = Clamp(tint.z, 0.0f, 1.0f);
        const float a = Clamp(tint.w, 0.0f, 1.0f);
        cfg.NormalBg = TEColor(r, g, b, 0.18f * a);
        cfg.HoveredBg = TEColor(r, g, b, 0.30f * a);
        cfg.ActiveBg = TEColor(r, g, b, 0.12f * a);
        cfg.BorderColor = TEColor(r, g, b, 0.56f * a);
        cfg.TextColor = TimeGUI::GetTheme().TextPrimary;
    }
    return cfg;
}

TEVector4 EditorUtils::SemanticSuccessTint()
{
    const TEColor c = TimeGUI::GetTheme().Success;
    return {c.r, c.g, c.b, 1.0f};
}

TEVector4 EditorUtils::SemanticDangerTint()
{
    const TEColor c = TimeGUI::GetTheme().Error;
    return {c.r, c.g, c.b, 1.0f};
}

TEVector4 EditorUtils::SemanticPrimaryTint()
{
    const TEColor c = TimeGUI::GetTheme().Accent;
    return {c.r, c.g, c.b, 1.0f};
}

TEVector4 EditorUtils::SemanticWarningTint()
{
    const TEColor c = TimeGUI::GetTheme().Warning;
    return {c.r, c.g, c.b, 1.0f};
}

bool EditorUtils::SuccessButton(const TEString &label, const TEVector2 &size)
{
    return TimeGUI::Button(label, MakeTintedButtonConfig(SemanticSuccessTint(), size));
}

bool EditorUtils::DangerButton(const TEString &label, const TEVector2 &size)
{
    return TimeGUI::Button(label, MakeTintedButtonConfig(SemanticDangerTint(), size));
}

bool EditorUtils::PrimaryButton(const TEString &label, const TEVector2 &size)
{
    ButtonConfig cfg;
    cfg.Primary = true;
    cfg.Width = (size.x > 0.0f) ? UIDimension::Px(size.x) : UIDimension::Fit();
    cfg.Height = (size.y > 0.0f) ? UIDimension::Px(size.y) : UIDimension::Fit();
    return TimeGUI::Button(label, cfg);
}

bool EditorUtils::WarningButton(const TEString &label, const TEVector2 &size)
{
    return TimeGUI::Button(label, MakeTintedButtonConfig(SemanticWarningTint(), size));
}

bool EditorUtils::ButtonWithIcon(const TEString &label, const TEString &iconKey, const TEVector4 &tint,
                                 const TEVector2 &size, const TEColor &iconTint)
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
        btnW = Max(contentW + 16.0f, TimeGUI::GetAvailableRegion().x);
    else if (btnW == 0.0f)
        btnW = contentW + (visText.IsEmpty() ? 12.0f : 20.0f);
    else if (!visText.IsEmpty())
        btnW = Max(btnW, contentW + 14.0f);

    bool clicked = TimeGUI::Button(idOnly, MakeTintedButtonConfig(tint, TEVector2(btnW, btnH)));

    const TEVector4 r = TimeGUI::GetItemRect();
    const float realW = r.z;
    const float realH = r.w;
    const TimeGUIDrawList dl = TimeGUI::GetDrawList();

    if (hasIcon && visText.IsEmpty())
        iconSize = Min(iconSize, Max(8.0f, realW - 4.0f));
    contentW = (hasIcon ? iconSize : 0.0f) + gap + textSize.x;
    float startX =
        r.x + (visText.IsEmpty() ? Max(0.0f, (realW - contentW) * 0.5f) : Max(6.0f, (realW - contentW) * 0.5f));
    if (hasIcon)
    {
        float iconY = r.y + (realH - iconSize) * 0.5f;
        uint32_t tintU32 = (TECast<uint32_t>(Clamp(iconTint.r, 0.0f, 1.0f) * 255.0f) << 0) |
                           (TECast<uint32_t>(Clamp(iconTint.g, 0.0f, 1.0f) * 255.0f) << 8) |
                           (TECast<uint32_t>(Clamp(iconTint.b, 0.0f, 1.0f) * 255.0f) << 16) |
                           (TECast<uint32_t>(Clamp(iconTint.a, 0.0f, 1.0f) * 255.0f) << 24);
        UIIconAtlas::Get().DrawIcon(dl, iconKey, TEVector2(startX, iconY),
                                    TEVector2(startX + iconSize, iconY + iconSize), tintU32);
        startX += iconSize + gap;
    }
    if (!visText.IsEmpty())
    {
        float textY = r.y + (realH - textSize.y) * 0.5f;
        dl.AddText(TEVector2(startX, textY), visText, TimeGUI::GetTheme().TextPrimary);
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
    auto dl = TimeGUI::GetDrawList();
    float w = max.x - min.x;
    float h = max.y - min.y;
    if (w <= 2.0f || h <= 2.0f)
        return;

    UIIconAtlas::Get().DrawIcon(dl, "UI/SaveIcon", min, max, tintColor);

    if (isDirty)
    {
        const UITheme theme = TimeGUI::GetTheme();
        const float dotRadius = 3.5f;
        const TEVector2 dotCenter(max.x - 1.0f, min.y + 1.0f);
        dl.AddCircleFilled(dotCenter, dotRadius + 1.0f, TEColor(0.0f, 0.0f, 0.0f, 0.78f));
        dl.AddCircleFilled(dotCenter, dotRadius, theme.Warning);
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

    AssetEditorDescriptorComponent *desc = AssetEditorRegistry::FindDescriptorForPath(path);
    if (desc)
        return desc->AssetType;

    return "File";
}

bool EditorUtils::IsKnownAssetExtension(const TEString &path)
{
    if (AssetRegistry::MatchesAssetType(path, "Scene"))
        return true;

    return AssetEditorRegistry::FindDescriptorForPath(path) != nullptr;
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
    UITheme theme = UITheme::Dark();
    theme.PanelBg.a = 0.98f;
    theme.PanelHeader.a = 0.96f;
    TimeGUI::SetTheme(theme);
}

void EditorUtils::DrawInfinite2DGrid(const TimeGUIDrawList &dl, const TEVector2 &viewportMin,
                                     const TEVector2 &viewportSize, const TEVector2 &cameraPos, float zoom,
                                     float primaryGridStep, float subGridDivisions)
{
    if (viewportSize.x <= 0.0f || viewportSize.y <= 0.0f || zoom <= 0.0001f)
        return;

    TEVector2 viewportMax = TEVector2(viewportMin.x + viewportSize.x, viewportMin.y + viewportSize.y);
    dl.PushClipRect(viewportMin, viewportMax);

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

    TEColor subGridColor = TEColor::FromRGBA8(255, 255, 255, 26);     // Faint gray 10%
    TEColor primaryGridColor = TEColor::FromRGBA8(255, 255, 255, 51); // Crisp gray 20%
    TEColor xAxisColor = TEColor::FromRGBA8(224, 64, 64, 136);        // Soft Red (X-Axis)
    TEColor yAxisColor = TEColor::FromRGBA8(64, 224, 64, 136);        // Soft Green (Y-Axis)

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

void EditorUtils::DrawTransformGizmo(const TimeGUIDrawList &dl, const TEVector2 &screenPos, int gizmoType,
                                     bool isHovered, bool isDragging)
{
    float armLength = 48.0f;
    float arrowHeadSize = 8.0f;

    TEColor redCol = isDragging ? TEColor(1.0f, 0.40f, 0.40f, 1.0f)
                                : (isHovered ? TEColor(1.0f, 0.27f, 0.27f, 1.0f) : TEColor(0.93f, 0.20f, 0.20f, 1.0f));
    TEColor greenCol = isDragging
                           ? TEColor(0.40f, 1.0f, 0.40f, 1.0f)
                           : (isHovered ? TEColor(0.27f, 1.0f, 0.27f, 1.0f) : TEColor(0.20f, 0.93f, 0.20f, 1.0f));
    TEColor centerCol(1.0f, 1.0f, 1.0f, 1.0f);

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
        TEColor ringCol = isDragging
                              ? TEColor(0.40f, 0.80f, 1.0f, 1.0f)
                              : (isHovered ? TEColor(0.33f, 0.73f, 1.0f, 1.0f) : TEColor(0.27f, 0.67f, 1.0f, 1.0f));
        dl.AddCircle(screenPos, armLength * 0.8f, ringCol, 32, 2.0f);
    }
    else if (gizmoType == 3) // Scale Mode (R)
    {
        TEVector2 xEnd = TEVector2(screenPos.x + armLength, screenPos.y);
        dl.AddLine(screenPos, xEnd, redCol, 2.5f);
        dl.AddRectFilled(TEVector2(xEnd.x - 4.0f, xEnd.y - 4.0f), TEVector2(xEnd.x + 4.0f, xEnd.y + 4.0f), redCol);

        TEVector2 yEnd = TEVector2(screenPos.x, screenPos.y - armLength);
        dl.AddLine(screenPos, yEnd, greenCol, 2.5f);
        dl.AddRectFilled(TEVector2(screenPos.x - 4.0f, screenPos.y - 4.0f),
                         TEVector2(screenPos.x + 4.0f, screenPos.y + 4.0f), TEColor(0.29f, 0.53f, 0.91f, 1.0f), 1.0f);
    }
}

void EditorUtils::DrawDottedLine(const TimeGUIDrawList &dl, const TEVector2 &p1, const TEVector2 &p2,
                                 const TEColor &colA, const TEColor &colB, float segmentLength, float thickness)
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
        dl.AddLine(a, b, (i % 2 == 0) ? colA : colB, thickness);
    }
}

void EditorUtils::DrawProtractorGizmo(const TimeGUIDrawList &dl, const TEVector2 &center, float radius,
                                      float startAngleDeg, float currentAngleDeg, float snapStepDeg)
{
    (void)snapStepDeg;
    // 1. Outer guide circles
    dl.AddCircle(center, radius, TEColor::FromRGBA8(255, 255, 255, 102), 64, 1.2f);
    dl.AddCircle(center, radius * 0.65f, TEColor::FromRGBA8(255, 255, 255, 51), 32, 1.0f);

    // 2. Angle tick marks (every 15° major, every 5° minor)
    for (int deg = 0; deg < 360; deg += 5)
    {
        float rad = Radians((float)deg);
        bool isMajor = (deg % 15 == 0);
        bool isCardinal = (deg % 90 == 0);
        float tickLen = isCardinal ? 12.0f : (isMajor ? 7.0f : 3.5f);
        TEColor tickCol =
            isCardinal ? TEColor::White()
                       : (isMajor ? TEColor::FromRGBA8(255, 255, 255, 187) : TEColor::FromRGBA8(255, 255, 255, 85));

        TEVector2 pOuter = center + TEVector2(Cos(rad), -Sin(rad)) * radius;
        TEVector2 pInner = center + TEVector2(Cos(rad), -Sin(rad)) * (radius - tickLen);
        dl.AddLine(pInner, pOuter, tickCol, isCardinal ? 2.0f : (isMajor ? 1.5f : 1.0f));
    }

    // 3. Start Angle Reference Line (Dotted High-Contrast White/Black)
    float startRad = Radians(startAngleDeg);
    TEVector2 startDir = TEVector2(Cos(startRad), -Sin(startRad));
    TEVector2 startEnd = center + startDir * (radius + 14.0f);
    DrawDottedLine(dl, center, startEnd, TEColor::White(), TEColor::Black(), 4.0f, 2.0f);

    // 4. Current Angle Dynamic Ray (Bright Cyan)
    float curRad = Radians(currentAngleDeg);
    TEVector2 curDir = TEVector2(Cos(curRad), -Sin(curRad));
    TEVector2 curEnd = center + curDir * (radius + 14.0f);
    const TEColor cyan = TEColor::FromRGBA8(255, 170, 68, 255);
    dl.AddLine(center, curEnd, cyan, 2.5f);
    dl.AddCircleFilled(curEnd, 4.5f, cyan);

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
        dl.AddTriangleFilled(center, p1, p2, TEColor::FromRGBA8(255, 170, 68, 68));
        dl.AddLine(p1, p2, TEColor::FromRGBA8(255, 170, 68, 170), 1.5f);
    }

    // 6. Floating Angle Delta Badge
    TEString badgeText = "Rot: " + TEString::FromFloat(currentAngleDeg, 1) +
                         " deg  [Delta: " + ((deltaDeg >= 0.0f) ? "+" : "") + TEString::FromFloat(deltaDeg, 1) +
                         " deg]";
    DrawDeltaBadge(dl, curEnd + TEVector2(14.0f, -14.0f), badgeText);
}

void EditorUtils::DrawDeltaBadge(const TimeGUIDrawList &dl, const TEVector2 &screenPos, const TEString &text)
{
    TEVector2 textSz = TimeGUI::CalcTextSize(text);
    TEVector2 pad = {8.0f, 4.0f};
    TEVector2 bMin = screenPos;
    TEVector2 bMax = screenPos + textSz + pad * 2.0f;

    dl.AddRectFilled(bMin, bMax, TEColor::FromRGBA8(24, 24, 24, 238), 4.0f);
    dl.AddRect(bMin, bMax, TEColor::FromRGBA8(255, 170, 68, 255), 4.0f, 1.2f);
    dl.AddText(bMin + pad, text, TEColor::White());
}

static void DrawAtlasIconCentered(const TimeGUIDrawList &dl, const char *key, const TEVector2 &center, float size,
                                  unsigned int color)
{
    float half = size * 0.5f;
    UIIconAtlas::Get().DrawIcon(dl, key, TEVector2(center.x - half, center.y - half),
                                TEVector2(center.x + half, center.y + half), color);
}

bool EditorUtils::SelectableArrowItem(const TEString &label, bool selected)
{
    const UITheme theme = TimeGUI::GetTheme();
    const TEString padded = "    " + label;
    const bool clicked = TimeGUI::Button(padded);
    const TEVector4 rect = TimeGUI::GetItemRect();
    if (selected && rect.z > 0.0f && rect.w > 0.0f)
    {
        const float sz = 11.0f;
        const float ix = rect.x + 4.0f;
        const float iy = rect.y + (rect.w - sz) * 0.5f;
        const uint32_t tint = (TECast<uint32_t>(Clamp(theme.Accent.r, 0.0f, 1.0f) * 255.0f) << 0) |
                              (TECast<uint32_t>(Clamp(theme.Accent.g, 0.0f, 1.0f) * 255.0f) << 8) |
                              (TECast<uint32_t>(Clamp(theme.Accent.b, 0.0f, 1.0f) * 255.0f) << 16) | (255u << 24);
        UIIconAtlas::Get().DrawIcon(TimeGUI::GetDrawList(), "UI/RightArrowIcon", TEVector2(ix, iy),
                                    TEVector2(ix + sz, iy + sz), tint);
    }
    return clicked;
}

void EditorUtils::DrawVerticalEllipsisIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size,
                                           unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/VerticalEllipsisIcon", center, size, color);
}

void EditorUtils::DrawPlayIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/PlayButtonIcon", center, size, color);
}

void EditorUtils::DrawPauseIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/PauseIcon", center, size, color);
}

void EditorUtils::DrawStopIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/StopIcon", center, size, color);
}

void EditorUtils::DrawRewindIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/RewindIcon", center, size, color);
}

void EditorUtils::DrawRestartIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Playback/RestartIcon", center, size, color);
}

void EditorUtils::DrawStandaloneIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/StandaloneIcon", center, size, color);
}

void EditorUtils::DrawPackageIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/PackageIcon", center, size, color);
}

void EditorUtils::DrawSelectIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Transform/SelectIcon", center, size, color);
}

void EditorUtils::DrawTranslateIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Transform/TranslateIcon", center, size, color);
}

void EditorUtils::DrawRotateIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Transform/RotateIcon", center, size, color);
}

void EditorUtils::DrawScaleIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "Transform/ScaleIcon", center, size, color);
}

void EditorUtils::DrawAddIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/AddIcon", center, size, color);
}

void EditorUtils::DrawCrossIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/DeleteIcon", center, size, color);
}

void EditorUtils::DrawChevronLeftIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size,
                                      unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/LeftArrowIcon", center, size, color);
}

void EditorUtils::DrawChevronRightIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size,
                                       unsigned int color)
{
    DrawAtlasIconCentered(dl, "UI/RightArrowIcon", center, size, color);
}

void EditorUtils::DrawVCSIcon(const TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color)
{
    float half = size * 0.45f;
    TEVector2 min(center.x - half, center.y - half);
    TEVector2 max(center.x + half, center.y + half);
    DrawVCSIcon(dl, min, max, false, false, color);
}

void EditorUtils::DrawVCSIcon(const TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max, bool isModified,
                              bool isSyncing, unsigned int tintColor)
{
    float w = max.x - min.x;
    float h = max.y - min.y;
    float radius = w * 0.12f;
    if (radius < 2.0f)
        radius = 2.0f;

    UIIconAtlas::Get().DrawIcon(dl, "UI/VCSIcon", min, max, tintColor);

    // Status Indicator Overlays
    if (isModified)
    {
        TEVector2 badgePos(min.x + w * 0.85f, min.y + h * 0.18f);
        dl.AddCircleFilled(badgePos, radius * 0.75f, TEColor::FromRGBA8(255, 170, 0, 255));
        dl.AddCircle(badgePos, radius * 0.75f, TEColor::White(), 8, 1.0f);
    }

    if (isSyncing)
    {
        TEVector2 nodeC(min.x + w * 0.72f, min.y + h * 0.32f);
        dl.AddCircle(nodeC, radius * 1.6f, TEColor::FromRGBA8(0, 170, 255, 255), 16, 1.5f);
    }
}

bool EditorUtils::DrawNavIconButton(const char *strID, bool isForward, bool enabled, const TEVector2 &btnSize)
{
    TimeGUI::PushID(strID);
    bool clicked = TimeGUI::Button("##nav", btnSize) && enabled;

    TEVector4 rect = TimeGUI::GetItemRect();
    TEVector2 center(rect.x + rect.z * 0.5f, rect.y + rect.w * 0.5f);
    TimeGUIDrawList dl = TimeGUI::GetDrawList();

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
        s_FileBrowserOpenTrigger = false;

    if (TimeGUI::BeginModal(s_CurrentBrowserConfig.Title, &s_FileBrowserOpen, TEVector2(850.0f, 560.0f)))
    {
        // 1. Top Navigation Bar
        TimeGUI::BeginRow(6.0f);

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

        TEString assetsDir = Project::GetAssetDirectory();
        if (TimeGUI::Button(" Assets ##NavAssets", TEVector2(65.0f, 26.0f)))
        {
            if (TEFileSystem::Exists(assetsDir))
                s_BrowserCurrentDir = assetsDir;
        }

        TEString scenesDir = assetsDir / "Scenes";
        if (TimeGUI::Button(" Scenes ##NavScenes", TEVector2(65.0f, 26.0f)))
        {
            if (TEFileSystem::Exists(scenesDir))
                s_BrowserCurrentDir = scenesDir;
        }

        TEString displayDir = EditorUtils::MakeProjectRelative(s_BrowserCurrentDir, Project::GetProjectDirectory());
        TimeGUI::BeginDisabled();
        TimeGUI::InputText("##BrowserPathDisplay", displayDir);
        TimeGUI::EndDisabled();

        TimeGUI::EndRow();
        TimeGUI::Separator();

        // 2. Main Content Split: Left Navigation / Right File List
        TimeGUI::BeginRow(8.0f);

        // Left Navigation
        TimeGUI::BeginPanel("##BrowserQuickNav", TEVector2(200.0f, 320.0f), true);
        TimeGUI::TextColored(TEColor(0.5f, 0.7f, 1.0f, 1.0f), "Project Folders");
        TimeGUI::Separator();

        TEString projDir = Project::GetProjectDirectory();
        if (!projDir.empty())
        {
            if (TimeGUI::Button(" Project Root", TEVector2(0.0f, 0.0f)))
                s_BrowserCurrentDir = projDir;
            if (TimeGUI::Button(" Assets", TEVector2(0.0f, 0.0f)))
                s_BrowserCurrentDir = assetsDir;
            if (TimeGUI::Button(" Scenes", TEVector2(0.0f, 0.0f)))
                s_BrowserCurrentDir = scenesDir;
            TEString scriptsDir = assetsDir / "Scripts";
            if (TimeGUI::Button(" Scripts", TEVector2(0.0f, 0.0f)))
                s_BrowserCurrentDir = scriptsDir;
            TEString texturesDir = assetsDir / "Textures";
            if (TimeGUI::Button(" Textures", TEVector2(0.0f, 0.0f)))
                s_BrowserCurrentDir = texturesDir;
        }
        TimeGUI::EndPanel();

        // Right File List
        TimeGUI::BeginPanel("##BrowserItemsList", TEVector2(0.0f, 320.0f), true);

        if (!s_BrowserCurrentDir.empty() && TEFileSystem::Exists(s_BrowserCurrentDir))
        {
            auto subdirs = TEFileSystem::GetDirectories(s_BrowserCurrentDir, false);
            for (const auto &dir : subdirs)
            {
                TEString folderName = dir.GetFilename();
                if (folderName.empty())
                    folderName = dir;

                TEString label = "[Folder]  " + folderName;
                if (TimeGUI::Button(label, TEVector2(0.0f, 0.0f)))
                {
                    s_BrowserCurrentDir = dir;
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

                TEString label = (isSelected ? "> [File]  " : "  [File]  ") + fileName;
                if (TimeGUI::Button(label, TEVector2(0.0f, 0.0f)))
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
                    }
                }
            }
        }
        else
        {
            TimeGUI::TextMuted("Directory not found.");
        }

        TimeGUI::EndPanel();
        TimeGUI::EndRow();
        TimeGUI::Separator();

        // 3. Bottom Controls
        TimeGUI::Spacer(4.0f);
        TimeGUI::BeginRow(8.0f);
        if (s_CurrentBrowserConfig.AllowFilenameInput)
        {
            TimeGUI::Text("File Name:");
            TimeGUI::InputText("##BrowserFileNameInput", s_BrowserFilenameInput);
            if (!s_CurrentBrowserConfig.FilterExtension.empty())
            {
                TimeGUI::TextMuted(s_CurrentBrowserConfig.FilterExtension);
            }
        }
        else
        {
            TimeGUI::Text("Selected:");
            TimeGUI::TextColored(TEColor(0.8f, 0.9f, 1.0f, 1.0f), s_BrowserSelectedFile.GetFilename());
        }
        TimeGUI::EndRow();

        // Action Buttons
        TimeGUI::Spacer(6.0f);
        TimeGUI::BeginRow(8.0f);
        TEString actionText =
            s_CurrentBrowserConfig.ActionButtonText.empty() ? "Select" : s_CurrentBrowserConfig.ActionButtonText;

        if (TimeGUI::Button(actionText, TEVector2(95.0f, 28.0f)))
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
            }
        }

        if (TimeGUI::Button("Cancel", TEVector2(95.0f, 28.0f)))
        {
            s_FileBrowserOpen = false;
        }
        TimeGUI::EndRow();

        TimeGUI::EndModal();
    }
}

static EditorModalComponent BuildFileBrowserModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "file_browser";
    m.Title = "File Browser";
    m.Priority = 180;
    m.IsOpenFn = []() { return EditorUtils::IsFileBrowserOpen(); };
    m.DrawFn = []() { EditorUtils::DrawFileBrowserModal(); };
    m.OpenForCaptureFn = [](const TEString &)
    { EditorUtils::OpenFileBrowser("Open Asset File", "Open", "", ".teasset", true, nullptr); };
    m.CloseForCaptureFn = []() { s_FileBrowserOpen = false; };
    return m;
}

TE_REGISTER_EDITOR_MODAL(FileBrowserModal, BuildFileBrowserModalDesc);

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

TEColor EditorUtils::GetTypeColor(const TEString &typeName)
{
    if (const TETypeDescriptor *desc = TEReflectionRegistry::Get().FindDescriptor(typeName))
        return GetTypeKindColor(desc->Kind);
    return TEColor(0.7f, 0.7f, 0.7f, 1.0f);
}

bool EditorUtils::DrawTypePicker(const TEString &id, TEString &inOutTypeName, TEContainerKind *inOutContainer,
                                 uint32_t filterFlags, TEString *inOutKeyTypeName, float comboWidth)
{
    TETypePickerFilter filter;
    filter.KindFlags = filterFlags;
    return DrawTypePicker(id, inOutTypeName, inOutContainer, filter, inOutKeyTypeName, comboWidth);
}

bool EditorUtils::DrawTypePicker(const TEString &id, TEString &inOutTypeName, TEContainerKind *inOutContainer,
                                 const TETypePickerFilter &filter, TEString *inOutKeyTypeName, float comboWidth)
{
    bool changed = false;
    EnsureTypePickerCache();
    const TEReflectionRegistry &reg = TEReflectionRegistry::Get();

    static TEString s_SearchQuery;
    TEString display = inOutTypeName.IsEmpty() ? "[Select Type]" : inOutTypeName;

    const bool showsContainerBtn = (inOutContainer != nullptr && filter.ContainerMask != TEContainerMask_Single);
    float resolvedW = comboWidth;
    if (resolvedW <= 0.0f)
    {
        const float rem = TimeGUI::GetRemainingRowWidth();
        const float containerReserve = showsContainerBtn ? 36.0f : 0.0f;
        resolvedW = (rem > 260.0f) ? 140.0f : Clamp(rem - containerReserve, 84.0f, 140.0f);
    }
    bool openCombo = TimeGUI::BeginCombo("##TypePicker_" + id, display, UIDimension::Px(resolvedW));

    if (openCombo)
    {
        TimeGUI::InputText("##TypeSearch_" + id, s_SearchQuery, "Search types...");
        TimeGUI::Separator();

        auto drawCategory = [&](const char *categoryLabel, TETypeKind kind)
        {
            bool anyMatch = false;
            for (size_t i = 0; i < s_CachedTypeDescriptors.Num(); ++i)
            {
                const TETypeDescriptor &d = s_CachedTypeDescriptors[i];
                if (d.Kind != kind || !filter.Matches(d, reg))
                    continue;
                if (!s_SearchQuery.IsEmpty() && !d.Name.Contains(s_SearchQuery, ESearchCase::IgnoreCase))
                    continue;
                anyMatch = true;
                break;
            }
            if (!anyMatch)
                return;

            TimeGUI::TextColored(GetTypeKindColor(kind), categoryLabel);
            for (size_t i = 0; i < s_CachedTypeDescriptors.Num(); ++i)
            {
                const TETypeDescriptor &d = s_CachedTypeDescriptors[i];
                if (d.Kind != kind || !filter.Matches(d, reg))
                    continue;
                if (!s_SearchQuery.IsEmpty() && !d.Name.Contains(s_SearchQuery, ESearchCase::IgnoreCase))
                    continue;

                bool selected = (inOutTypeName == d.Name);
                TEString itemLabel = d.IsBitmask ? (d.DisplayName + " [Flags]") : d.DisplayName;
                if (EditorUtils::SelectableArrowItem(itemLabel + "##" + id + "_" + d.Name, selected))
                {
                    inOutTypeName = d.Name;
                    changed = true;
                }
            }
        };

        if (filter.KindFlags & TETypeFilter_Primitive)
            drawCategory("Primitives", TETypeKind::Primitive);
        if (filter.KindFlags & TETypeFilter_Enum)
            drawCategory("Enums", TETypeKind::Enum);
        if (filter.KindFlags & TETypeFilter_Struct)
            drawCategory("Structs", TETypeKind::Struct);
        if (filter.KindFlags & TETypeFilter_Asset)
            drawCategory("Assets", TETypeKind::Asset);
        if (filter.KindFlags & TETypeFilter_Class)
            drawCategory("Classes", TETypeKind::Class);

        TimeGUI::EndCombo();
    }

    if (inOutContainer != nullptr)
    {
        if (!filter.AllowsContainer(*inOutContainer))
        {
            const TEContainerKind fallbackKinds[4] = {TEContainerKind::Single, TEContainerKind::Array,
                                                      TEContainerKind::Set, TEContainerKind::Map};
            for (int k = 0; k < 4; ++k)
            {
                if (filter.AllowsContainer(fallbackKinds[k]))
                {
                    *inOutContainer = fallbackKinds[k];
                    break;
                }
            }
        }

        // Hide container picker completely when only Single is permitted
        if (filter.ContainerMask == TEContainerMask_Single)
            return changed;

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
        if (EditorUtils::ButtonWithIcon("##Cnt_" + id, getContainerIcon(*inOutContainer)))
        {
            TimeGUI::OpenPopup(popupId);
        }
        if (TimeGUI::IsItemHovered())
        {
            TEString tip = TEString("Container: ") + getContainerLabel(*inOutContainer) + " (Click to change)";
            TimeGUI::SetTooltip(tip);
        }

        if (TimeGUI::BeginPopup(popupId))
        {
            const TEContainerKind kinds[4] = {TEContainerKind::Single, TEContainerKind::Array, TEContainerKind::Set,
                                              TEContainerKind::Map};
            for (int k = 0; k < 4; ++k)
            {
                TEContainerKind kind = kinds[k];
                if (!filter.AllowsContainer(kind))
                    continue;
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
                }
            }
            TimeGUI::EndPopup();
        }

        if (*inOutContainer == TEContainerKind::Map && inOutKeyTypeName != nullptr)
        {
            if (inOutKeyTypeName->IsEmpty())
                *inOutKeyTypeName = "String";
            TimeGUI::BeginRow(4.0f);
            TimeGUI::TextMuted("Key:");
            if (DrawTypePicker(id + "_MapKey", *inOutKeyTypeName, nullptr,
                               TETypeFilter_Primitive | TETypeFilter_Enum | TETypeFilter_Asset, nullptr))
            {
                changed = true;
            }
            TimeGUI::EndRow();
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

    TimeGUI::BeginRow(6.0f);
    if (!label.StartsWith("##"))
    {
        TimeGUI::Text(label);
    }

    static TEString s_AssetSearch;
    const bool showBrowse = (handle != 0);
    const float trailingReserve = showBrowse ? 60.0f : 4.0f;
    const float pickerComboW = Max(80.0f, TimeGUI::GetRemainingRowWidth() - trailingReserve);
    if (TimeGUI::BeginCombo("##" + label + "_AssetCombo", currentName, UIDimension::Px(pickerComboW)))
    {
        TimeGUI::InputText("##AssetSearch_" + label, s_AssetSearch, "Search...");
        TimeGUI::Separator();

        if (TimeGUI::Button(handle == 0 ? "> [None]" : "  [None]"))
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
            if (EditorUtils::SelectableArrowItem(itemId, isSelected))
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
        TimeGUIDragDropPayload payload = TimeGUI::AcceptDragDropPayload("TE_DND_ASSET_PATH");
        if (payload.Active && payload.Data)
        {
            TEString assetPath((const char *)payload.Data, payload.DataSize);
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
        if (EditorUtils::ButtonWithIcon("##Browse_" + label, "UI/SearchIcon", TEVector4(), TEVector2(24.0f, 24.0f)))
        {
            const TEString assetPath = AssetRegistry::GetPath(handle);
            if (!assetPath.IsEmpty())
            {
                if (EditorWorld::CanRevealAssetInPanel())
                    EditorWorld::RevealAssetInPanel(assetPath);
                else
                    PlatformUtils::RevealInExplorer(assetPath);
            }
        }
        if (TimeGUI::IsItemHovered())
        {
            TimeGUI::SetTooltip(EditorWorld::CanRevealAssetInPanel() ? "Browse in Content Browser"
                                                                     : "Reveal in File Explorer");
        }

        if (TimeGUI::Button("X##Clear_" + label, TEVector2(24.0f, 24.0f)))
        {
            handle = 0;
            changed = true;
        }
    }
    TimeGUI::EndRow();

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

// ====================================================================================
// Editor-Enhanced Reflection ContainerDrawers & DataValue-Aware KindDrawers (Tier 1 & 3)
// ====================================================================================
static bool DrawDataArrayContainer(TETypeId keyTypeId, TETypeId elemTypeId, void *addr, const TEString &displayName,
                                   const TEPropertyDrawContext &ctx)
{
    (void)keyTypeId;
    if (!addr || (ctx.Flags & TEPropertyDraw_DataValue) == 0)
        return false;

    const TEString &elemType = TEReflectionRegistry::Get().GetTypeName(elemTypeId);
    auto *elems = static_cast<TEArray<DataPropertyValue> *>(addr);
    bool changed = false;

    if (TimeGUI::TreeNode(displayName + " [" + TEString::FromInt(static_cast<int>(elems->Num())) + " " + elemType +
                          "]"))
    {
        if (TimeGUI::Button("+ Add Element##" + displayName))
        {
            elems->Add(DataPropertyValue::CreateDefaultForType(elemType, TEContainerKind::Single));
            changed = true;
        }
        int removeIdx = -1;
        for (size_t i = 0; i < elems->Num(); ++i)
        {
            ScopedRow row(4.0f, 0.0f, UIAlign::Center);
            const TEString idxStr = TEString::FromInt(static_cast<int>(i));
            const TEString elemLabel = "[" + idxStr + "]##" + displayName;
            if (EditorUtils::DrawPropertyValueEditor(elemLabel, (*elems)[i]))
                changed = true;
            if (TimeGUI::Button("X##Rem_" + displayName + "_" + idxStr))
                removeIdx = static_cast<int>(i);
        }
        if (removeIdx >= 0)
        {
            elems->RemoveAt(static_cast<size_t>(removeIdx));
            changed = true;
        }
        TimeGUI::TreePop();
    }
    return changed;
}

static bool DrawDataMapContainer(TETypeId keyTypeId, TETypeId valTypeId, void *addr, const TEString &displayName,
                                 const TEPropertyDrawContext &ctx)
{
    if (!addr || (ctx.Flags & TEPropertyDraw_DataValue) == 0)
        return false;

    auto &reg = TEReflectionRegistry::Get();
    const TEString &valType = reg.GetTypeName(valTypeId);
    const TEString keyType = (keyTypeId != TE_INVALID_TYPE_ID) ? reg.GetTypeName(keyTypeId) : TEString("String");
    auto *entries = static_cast<TEArray<TEPair<DataPropertyValue, DataPropertyValue>> *>(addr);
    bool changed = false;

    if (TimeGUI::TreeNode(displayName + " {" + TEString::FromInt(static_cast<int>(entries->Num())) + " " + keyType +
                          "->" + valType + "}"))
    {
        if (TimeGUI::Button("+ Add Entry##" + displayName))
        {
            entries->Add({DataPropertyValue::CreateDefaultForType(keyType, TEContainerKind::Single),
                          DataPropertyValue::CreateDefaultForType(valType, TEContainerKind::Single)});
            changed = true;
        }
        int removeIdx = -1;
        for (size_t i = 0; i < entries->Num(); ++i)
        {
            ScopedRow row(4.0f, 0.0f, UIAlign::Center);
            const TEString idxStr = TEString::FromInt(static_cast<int>(i));
            if (EditorUtils::DrawPropertyValueEditor("Key[" + idxStr + "]##mapk_" + displayName, (*entries)[i].Key))
                changed = true;
            if (EditorUtils::DrawPropertyValueEditor("Val[" + idxStr + "]##mapv_" + displayName, (*entries)[i].Value))
                changed = true;
            if (TimeGUI::Button("X##MapRem_" + displayName + "_" + idxStr))
                removeIdx = static_cast<int>(i);
        }
        if (removeIdx >= 0)
        {
            entries->RemoveAt(static_cast<size_t>(removeIdx));
            changed = true;
        }
        TimeGUI::TreePop();
    }
    return changed;
}

static bool DrawDataSetContainer(TETypeId keyTypeId, TETypeId elemTypeId, void *addr, const TEString &displayName,
                                 const TEPropertyDrawContext &ctx)
{
    (void)keyTypeId;
    if (!addr || (ctx.Flags & TEPropertyDraw_DataValue) == 0)
        return false;

    const TEString &elemType = TEReflectionRegistry::Get().GetTypeName(elemTypeId);
    auto *elems = static_cast<TEArray<DataPropertyValue> *>(addr);
    bool changed = false;

    if (TimeGUI::TreeNode(displayName + " {" + TEString::FromInt(static_cast<int>(elems->Num())) + " unique " +
                          elemType + "}"))
    {
        if (TimeGUI::Button("+ Add Item##" + displayName))
        {
            elems->Add(DataPropertyValue::CreateDefaultForType(elemType, TEContainerKind::Single));
            changed = true;
        }
        int removeIdx = -1;
        for (size_t i = 0; i < elems->Num(); ++i)
        {
            ScopedRow row(4.0f, 0.0f, UIAlign::Center);
            const TEString idxStr = TEString::FromInt(static_cast<int>(i));
            if (EditorUtils::DrawPropertyValueEditor("[" + idxStr + "]##set_" + displayName, (*elems)[i]))
                changed = true;
            if (TimeGUI::Button("X##SetRem_" + displayName + "_" + idxStr))
                removeIdx = static_cast<int>(i);
        }
        if (removeIdx >= 0)
        {
            elems->RemoveAt(static_cast<size_t>(removeIdx));
            changed = true;
        }
        TimeGUI::TreePop();
    }
    return changed;
}

static bool DrawEditorStructKind(TETypeId typeId, void *addr, const TEString &displayName,
                                 const TEPropertyDrawContext &ctx)
{
    auto &reg = TEReflectionRegistry::Get();
    const TEString &typeName = reg.GetTypeName(typeId);

    if ((ctx.Flags & TEPropertyDraw_DataValue) != 0)
    {
        auto *fields = static_cast<TEMap<TEString, DataPropertyValue> *>(addr);
        bool changed = false;
        if (TimeGUI::TreeNode(displayName + " (" + typeName + ")"))
        {
            if (const TEStruct *st = reg.FindStruct(typeName))
            {
                for (size_t i = 0; i < st->Properties.Num(); ++i)
                {
                    const TEProperty &prop = st->Properties[i];
                    if (!fields->Find(prop.GetName()))
                        (*fields)[prop.GetName()] =
                            DataPropertyValue::CreateDefaultForType(prop.GetTypeName(), prop.GetContainerKind());
                    if (EditorUtils::DrawPropertyValueEditor(prop.GetName() + "##" + displayName + "_" + prop.GetName(),
                                                             (*fields)[prop.GetName()]))
                        changed = true;
                }
            }
            TimeGUI::TreePop();
        }
        return changed;
    }

    const TEString cleanLabel = TEPropertyDrawerLayout::CleanDisplayLabel(displayName);
    const TEString header =
        (cleanLabel.IsEmpty() ? typeName : cleanLabel) + " (" + typeName + ")###struct_" + displayName + "_" + typeName;
    bool changed = false;
    if (TimeGUI::TreeNode(header))
    {
        changed = TEPropertyDrawerRegistry::Get().DrawReflectedStruct(typeName, addr);
        TimeGUI::TreePop();
    }
    return changed;
}

static bool DrawEditorClassKind(TETypeId typeId, void *addr, const TEString &displayName,
                                const TEPropertyDrawContext &ctx)
{
    if ((ctx.Flags & TEPropertyDraw_DataValue) != 0)
    {
        auto *className = static_cast<TEString *>(addr);
        return EditorUtils::DrawTypePicker(displayName, *className, nullptr, TETypeFilter_Class);
    }

    const TEString &typeName = TEReflectionRegistry::Get().GetTypeName(typeId);
    const TEString cleanLabel = TEPropertyDrawerLayout::CleanDisplayLabel(displayName);
    const TEString header =
        (cleanLabel.IsEmpty() ? typeName : cleanLabel) + " (" + typeName + ")###class_" + displayName + "_" + typeName;
    bool changed = false;
    if (TimeGUI::TreeNode(header))
    {
        changed = TEPropertyDrawerRegistry::Get().DrawReflectedStruct(typeName, addr);
        TimeGUI::TreePop();
    }
    return changed;
}

static bool DrawEditorAssetKind(TETypeId typeId, void *addr, const TEString &displayName,
                                const TEPropertyDrawContext &ctx)
{
    (void)ctx;
    const TEString &typeName = TEReflectionRegistry::Get().GetTypeName(typeId);
    auto *handle = static_cast<AssetHandle *>(addr);
    return EditorUtils::DrawAssetPicker(displayName, *handle, typeName);
}

static bool s_EditorPropertyDrawersRegistered = []()
{
    auto &reg = TEPropertyDrawerRegistry::Get();
    reg.RegisterContainerDrawer(TEContainerKind::Array, &DrawDataArrayContainer, 10);
    reg.RegisterContainerDrawer(TEContainerKind::Map, &DrawDataMapContainer, 10);
    reg.RegisterContainerDrawer(TEContainerKind::Set, &DrawDataSetContainer, 10);
    reg.RegisterKindDrawer(TETypeKind::Struct, &DrawEditorStructKind, 10);
    reg.RegisterKindDrawer(TETypeKind::Class, &DrawEditorClassKind, 10);
    reg.RegisterKindDrawer(TETypeKind::Asset, &DrawEditorAssetKind, 10);
    return true;
}();

bool EditorUtils::DrawPropertyValueEditor(const TEString &label, DataPropertyValue &value, bool *outDirty)
{
    const bool changed =
        TEPropertyDrawerRegistry::Get().DrawByTypeId(value.GetTypeId(), value.GetDataPtr(), label, value.Container,
                                                     value.GetKeyTypeId(), TEPropertyDraw_DataValue, sizeof(int64_t));
    if (changed && outDirty)
        *outDirty = true;
    return changed;
}

bool EditorUtils::DrawPropertySpecEditor(const TEString &id, TEPropertySpec &spec, TEMemberModifiers modifiers,
                                         const TEArray<TEString> *conditionCandidates,
                                         const TEArray<TEString> *onRepCandidates, const TEString &typeName)
{
    bool changed = false;
    TimeGUI::PushID(id.c_str());

    // 1. Presentation
    TimeGUI::TextMuted("Presentation");
    if (TimeGUI::InputText("Display Name##dn", spec.DisplayName, "Override display name..."))
        changed = true;
    if (TimeGUI::InputText("Category##cat", spec.Category, "e.g. Combat|Stats|Health"))
        changed = true;
    if (TimeGUI::InputText("Tooltip##tt", spec.Tooltip, "Designer hover tooltip..."))
        changed = true;

    // 2. Editability & Edit Condition
    TimeGUI::Separator();
    TimeGUI::TextMuted("Editability & Condition");
    bool isReadOnly = (spec.Editability == TEPropertyEditability::ReadOnly);
    if (TimeGUI::Checkbox("Read Only##ro", &isReadOnly))
    {
        spec.Editability = isReadOnly ? TEPropertyEditability::ReadOnly : TEPropertyEditability::EditAnywhere;
        changed = true;
    }

    if (TimeGUI::InputText("Edit Condition##ec", spec.EditCondition, "e.g. bUseShield && !bLocked"))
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
                if (EditorUtils::SelectableArrowItem(cand, spec.EditCondition == cand))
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
    TimeGUI::TextMuted("Persistence");
    const char *kPersistLabels[] = {"Default (Serialized)", "Transient", "Config"};
    int persistIdx = static_cast<int>(spec.Persistence);
    if (TimeGUI::BeginCombo("Persistence##pers", kPersistLabels[persistIdx]))
    {
        for (int p = 0; p < 3; ++p)
        {
            if (EditorUtils::SelectableArrowItem(kPersistLabels[p], persistIdx == p))
            {
                spec.Persistence = static_cast<TEPropertyPersistence>(p);
                changed = true;
            }
        }
        TimeGUI::EndCombo();
    }

    // 4. Replication (hidden/disabled for static variables)
    TimeGUI::Separator();
    TimeGUI::TextMuted("Replication");
    if (modifiers.IsStatic())
    {
        TimeGUI::TextMuted("Static variables cannot be replicated.");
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
                if (EditorUtils::SelectableArrowItem(kRepTypeLabels[r], repTypeIdx == r))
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
            if (TimeGUI::InputText("OnRep Function##onrep", spec.OnRepFunc, "OnRep_MyVar"))
                changed = true;
            if (onRepCandidates && !onRepCandidates->IsEmpty())
            {
                if (TimeGUI::BeginCombo("Pick OnRep##onreppick", "Select callback..."))
                {
                    for (size_t i = 0; i < onRepCandidates->Num(); ++i)
                    {
                        const TEString &fn = (*onRepCandidates)[i];
                        if (EditorUtils::SelectableArrowItem(fn, spec.OnRepFunc == fn))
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
                    if (EditorUtils::SelectableArrowItem(kMethodLabels[m], methodIdx == m))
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
                        if (EditorUtils::SelectableArrowItem(kRelLabels[rl], relIdx == rl))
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

    // 5. UI Widget Hints (Clamp / Slider / Bool Style)
    const bool isBoolType = (typeName == "Bool" || typeName == "bool");
    const bool isNumType =
        (typeName == "Int" || typeName == "Int64" || typeName == "UInt" || typeName == "UInt64" ||
         typeName == "Float" || typeName == "Double" || typeName == "int" || typeName == "int32" ||
         typeName == "int64" || typeName == "uint32" || typeName == "uint64" || typeName == "float" ||
         typeName == "float32" || typeName == "double" || typeName == "float64");
    if (typeName.IsEmpty() || isBoolType || isNumType)
    {
        TimeGUI::Separator();
        TimeGUI::TextMuted("UI Widget");
        if (typeName.IsEmpty() || isBoolType)
        {
            bool useCheckbox = (spec.BoolStyle == TEPropertyBoolStyle::Checkbox);
            if (TimeGUI::Checkbox("Use Checkbox (Default: Pill Toggle)##boolcb", &useCheckbox))
            {
                spec.BoolStyle = useCheckbox ? TEPropertyBoolStyle::Checkbox : TEPropertyBoolStyle::Toggle;
                changed = true;
            }
        }
        if (typeName.IsEmpty() || isNumType)
        {
            if (TimeGUI::Checkbox("Clamp Min##hcmin", &spec.HasClampMin))
                changed = true;
            if (spec.HasClampMin)
            {
                float cmin = static_cast<float>(spec.ClampMin);
                if (TimeGUI::DragFloat("Min Value##cminv", &cmin, 0.1f))
                {
                    spec.ClampMin = static_cast<double>(cmin);
                    changed = true;
                }
            }
            if (TimeGUI::Checkbox("Clamp Max##hcmax", &spec.HasClampMax))
                changed = true;
            if (spec.HasClampMax)
            {
                float cmax = static_cast<float>(spec.ClampMax);
                if (TimeGUI::DragFloat("Max Value##cmaxv", &cmax, 0.1f))
                {
                    spec.ClampMax = static_cast<double>(cmax);
                    changed = true;
                }
            }
            const char *kSliderLabels[] = {"None (Drag)", "Overlay", "LabelLeft", "LabelRight", "LabelAbove", "Bare"};
            int sIdx = static_cast<int>(spec.SliderType);
            if (TimeGUI::BeginCombo("Slider Type##sltype", kSliderLabels[sIdx]))
            {
                for (int sl = 0; sl < 6; ++sl)
                {
                    if (EditorUtils::SelectableArrowItem(kSliderLabels[sl], sIdx == sl))
                    {
                        spec.SliderType = static_cast<TEPropertySliderType>(sl);
                        if (spec.SliderType == TEPropertySliderType::None)
                            spec.HasExplicitThumb = false;
                        changed = true;
                    }
                }
                TimeGUI::EndCombo();
            }
            if (spec.SliderType != TEPropertySliderType::None)
            {
                const char *kThumbLabels[] = {"Pill", "Circle", "Rect", "Image"};
                int tIdx = static_cast<int>(spec.SliderThumb);
                if (TimeGUI::BeginCombo("Slider Thumb##slthumb", kThumbLabels[tIdx]))
                {
                    for (int th = 0; th < 4; ++th)
                    {
                        if (EditorUtils::SelectableArrowItem(kThumbLabels[th], tIdx == th))
                        {
                            spec.SliderThumb = static_cast<TEPropertySliderThumb>(th);
                            spec.HasExplicitThumb = true;
                            changed = true;
                        }
                    }
                    TimeGUI::EndCombo();
                }
            }
        }
    }

    TEString err;
    if (!TEValidatePropertySpec(spec, modifiers, &err, TEStringView(typeName.c_str(), typeName.Len())))
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.35f, 0.35f, 1.0f), err);
    }

    TimeGUI::PopID();
    return changed;
}

bool EditorUtils::DrawFunctionSpecEditor(const TEString &id, TEFunctionSpec &spec, TEMemberModifiers modifiers)
{
    bool changed = false;
    TimeGUI::PushID(id.c_str());

    // 1. Presentation
    TimeGUI::TextMuted("Presentation");
    if (TimeGUI::InputText("Display Name##fdn", spec.DisplayName, "Override display name..."))
        changed = true;
    if (TimeGUI::InputText("Category##fcat", spec.Category, "e.g. Combat|Actions"))
        changed = true;
    if (TimeGUI::InputText("Tooltip##ftt", spec.Tooltip, "Function hover tooltip..."))
        changed = true;

    // 2. Execution Flow
    TimeGUI::Separator();
    TimeGUI::TextMuted("Execution Flow");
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
    TimeGUI::TextMuted("Network Call Wire & Authority");
    const bool rpcAllowed = !modifiers.IsStatic() && (spec.ExecFlags == TEFuncExec_None);
    if (rpcAllowed)
    {
        const char *kWireLabels[] = {"(Local Call)", "Server", "Client", "Multicast"};
        int wireIdx = static_cast<int>(spec.Net.GetCallWire());
        if (TimeGUI::BeginCombo("Call Wire##fwire", kWireLabels[wireIdx]))
        {
            for (int w = 0; w < 4; ++w)
            {
                if (EditorUtils::SelectableArrowItem(kWireLabels[w], wireIdx == w))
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
                    if (TimeGUI::Button(TEString(relIdx == rl ? "> " : "  ") + kRelLabels[rl]))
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
        TimeGUI::TextMuted("RPC Call Wire unavailable for static/Pure/MultiOut/Async functions.");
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
            if (EditorUtils::SelectableArrowItem(kGuardLabels[g], guardIdx == g))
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
        TimeGUI::TextColored(TEColor(1.0f, 0.35f, 0.35f, 1.0f), err);
    }

    TimeGUI::PopID();
    return changed;
}

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
static void EditorLog(const TEString &category, const TEString &message, const TEString &level)
{
    EditorUtils::Log(category, message, level);
}

#include "PreRequisites.h"
#include "CurveAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "CurveUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET_EDITOR(CurveFloatAssetEditor);
TE_REGISTER_ASSET_EDITOR(CurveVectorAssetEditor);
TE_REGISTER_ASSET_EDITOR(CurveColorAssetEditor);

CurveEditorTabState &CurveAssetEditorBase::GetTabState(const TEString &assetPath) { return m_TabStates[assetPath]; }

static bool DrawReflectedEnumCombo(const char *label, const TEString &enumName, int32 &value)
{
    const TEReflectedEnum *enumInfo = TEReflectionRegistry::Get().FindEnum(enumName);
    if (!enumInfo || enumInfo->Entries.IsEmpty())
        return false;

    TEString preview =
        enumInfo->Entries[0].DisplayName.IsEmpty() ? enumInfo->Entries[0].Name : enumInfo->Entries[0].DisplayName;
    for (size_t i = 0; i < enumInfo->Entries.Num(); ++i)
    {
        if ((int32)enumInfo->Entries[i].Value == value)
        {
            preview = enumInfo->Entries[i].DisplayName.IsEmpty() ? enumInfo->Entries[i].Name
                                                                 : enumInfo->Entries[i].DisplayName;
            break;
        }
    }

    bool changed = false;
    if (TimeGUI::BeginCombo(label, preview.c_str()))
    {
        for (size_t i = 0; i < enumInfo->Entries.Num(); ++i)
        {
            const auto &entry = enumInfo->Entries[i];
            const TEString &disp = entry.DisplayName.IsEmpty() ? entry.Name : entry.DisplayName;
            bool selected = ((int32)entry.Value == value);
            if (TimeGUI::Selectable(disp.c_str(), selected))
            {
                value = (int32)entry.Value;
                changed = true;
            }
        }
        TimeGUI::EndCombo();
    }
    return changed;
}

bool CurveAssetEditorBase::DrawCurveWorkspace(EditorTab &tab, const TEString &title,
                                              TEArray<CurveChannelDesc> &channels,
                                              const TECurveColor *colorGradientPreview)
{
    CurveEditorTabState &st = GetTabState(tab.AssetPath);
    if (channels.IsEmpty())
        return false;

    if (st.SelectedChannel < 0 || st.SelectedChannel >= (int32)channels.Num())
        st.SelectedChannel = 0;

    bool modified = false;

    // 1. Top Toolbar
    TimeGUI::AlignTextToFramePadding();
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "%s", title.c_str());
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save##CurveSave", "UI/SaveIcon"))
    {
        SaveTab(tab);
    }
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add Key##CurveAddKey", "UI/AddIcon"))
    {
        TECurveFloat *active = channels[st.SelectedChannel].Curve;
        if (active)
        {
            float32 newT = 0.5f;
            if (!active->Keys.IsEmpty())
            {
                newT = Clamp(active->Keys[active->Keys.Num() - 1].Time + 0.25f, 0.0f, 1.0f);
                if (newT >= 1.0f && active->Keys.Num() >= 2)
                    newT = 0.5f * (active->Keys[0].Time + active->Keys[active->Keys.Num() - 1].Time);
            }
            active->AddKey(newT, active->Evaluate(newT), ECurveInterpMode::CubicBezier);
            st.SelectedKey = (int32)active->Keys.Num() - 1;
            modified = true;
        }
    }

    // Channel visibility toggles (for multi-channel Vector / Color curves)
    if (channels.Num() > 1)
    {
        for (size_t c = 0; c < channels.Num() && c < 4; ++c)
        {
            TimeGUI::SameLine();
            TimeGUI::PushID((int32)c + 900);
            TimeGUI::Checkbox(channels[c].Name.c_str(), &st.ChannelVisible[c]);
            TimeGUI::PopID();
        }
    }

    // Extrapolation mode on active channel (reflection-driven via TE_ENUM)
    if (TECurveFloat *active = channels[st.SelectedChannel].Curve)
    {
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(110.0f);
        int32 extrapVal = (int32)active->Extrapolation;
        if (DrawReflectedEnumCombo("##Extrap", "ECurveExtrapolation", extrapVal))
        {
            CurveUtils::SetExtrapolation(*active, (ECurveExtrapolation)extrapVal);
            modified = true;
        }
    }

    // Fit to Viewport button
    TimeGUI::SameLine();
    if (TimeGUI::Button("Fit View##CurveFit"))
    {
        st.ViewInitialized = false;
    }

    TimeGUI::Separator();

    // 2. Main Split: Left Curve Canvas + Right Keyframe Inspector
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 inspectorW = Clamp(avail.x * 0.26f, 240.0f, 340.0f);
    float32 canvasW = Max(200.0f, avail.x - inspectorW - 8.0f);

    // Compute data bounds across visible channels for Fit View / initial framing
    if (!st.ViewInitialized)
    {
        float32 dataMinT = 0.0f;
        float32 dataMaxT = 1.0f;
        float32 dataMinV = 0.0f;
        float32 dataMaxV = 1.0f;
        bool hasAny = false;
        for (size_t c = 0; c < channels.Num(); ++c)
        {
            if (c < 4 && !st.ChannelVisible[c])
                continue;
            if (!channels[c].Curve || channels[c].Curve->Keys.IsEmpty())
                continue;
            TEVector2 tRange = CurveUtils::GetTimeRange(*channels[c].Curve);
            TEVector2 vRange = CurveUtils::GetValueRange(*channels[c].Curve);
            if (!hasAny)
            {
                dataMinT = tRange.x;
                dataMaxT = tRange.y;
                dataMinV = vRange.x;
                dataMaxV = vRange.y;
                hasAny = true;
            }
            else
            {
                dataMinT = Min(dataMinT, tRange.x);
                dataMaxT = Max(dataMaxT, tRange.y);
                dataMinV = Min(dataMinV, vRange.x);
                dataMaxV = Max(dataMaxV, vRange.y);
            }
        }
        if (dataMaxT - dataMinT < 0.001f)
            dataMaxT = dataMinT + 1.0f;
        if (dataMaxV - dataMinV < 0.001f)
            dataMaxV = dataMinV + 1.0f;
        float32 padT = (dataMaxT - dataMinT) * 0.06f;
        float32 padV = (dataMaxV - dataMinV) * 0.14f;
        st.ViewMinT = dataMinT - padT;
        st.ViewMaxT = dataMaxT + padT;
        st.ViewMinV = dataMinV - padV;
        st.ViewMaxV = dataMaxV + padV;
        st.ViewInitialized = true;
    }

    float32 minT = st.ViewMinT;
    float32 maxT = st.ViewMaxT;
    float32 viewMinV = st.ViewMinV;
    float32 viewMaxV = st.ViewMaxV;

    // Left: Curve Canvas (+ Color Gradient Strip for CurveColor)
    TimeGUI::BeginChild("##CurveCanvasPane", TEVector2(canvasW, avail.y), false);
    float32 gradH = colorGradientPreview ? 32.0f : 0.0f;
    float32 plotH = Max(160.0f, avail.y - gradH - (colorGradientPreview ? 14.0f : 4.0f));

    TimeGUI::BeginChild("##CurvePlotArea", TEVector2(canvasW, plotH), true);
    TEVector2 p0 = TimeGUI::GetCursorScreenPos();
    TEVector2 sz = TimeGUI::GetContentRegionAvail();
    auto dl = TimeGUI::GetWindowDrawList();

    dl.AddRectFilled(p0, TEVector2(p0.x + sz.x, p0.y + sz.y), TimeGUI::GetColorU32(TEColor(0.06f, 0.08f, 0.11f, 1.0f)),
                     4.0f);

    // Grid lines + Time (X) and Value (Y) axes labels
    const float32 axisLeftW = 46.0f;
    const float32 axisBotH = 22.0f;
    TEVector2 plotP0(p0.x + axisLeftW, p0.y + 6.0f);
    TEVector2 plotSz(Max(40.0f, sz.x - axisLeftW - 8.0f), Max(40.0f, sz.y - axisBotH - 6.0f));

    uint32 gridCol = TimeGUI::GetColorU32(TEColor(0.15f, 0.19f, 0.25f, 0.65f));
    uint32 axisLineCol = TimeGUI::GetColorU32(TEColor(0.30f, 0.36f, 0.45f, 0.90f));
    uint32 axisTextCol = TimeGUI::GetColorU32(TEColor(0.62f, 0.70f, 0.80f, 0.95f));
    const int32 gridDivs = 6;
    for (int32 i = 0; i <= gridDivs; ++i)
    {
        float32 frac = (float32)i / (float32)gridDivs;
        float32 gx = plotP0.x + frac * plotSz.x;
        float32 gy = plotP0.y + frac * plotSz.y;
        if (i > 0 && i < gridDivs)
        {
            dl.AddLine(TEVector2(gx, plotP0.y), TEVector2(gx, plotP0.y + plotSz.y), gridCol, 1.0f);
            dl.AddLine(TEVector2(plotP0.x, gy), TEVector2(plotP0.x + plotSz.x, gy), gridCol, 1.0f);
        }
        // X-axis (Time) label
        float32 tVal = minT + frac * (maxT - minT);
        TEString tLbl = TEString::FromFloat(tVal);
        dl.AddText(TEVector2(gx - 12.0f, plotP0.y + plotSz.y + 4.0f), axisTextCol, tLbl.c_str());

        // Y-axis (Value) label
        float32 vVal = viewMaxV - frac * (viewMaxV - viewMinV);
        TEString vLbl = TEString::FromFloat(vVal);
        dl.AddText(TEVector2(p0.x + 4.0f, gy - 6.0f), axisTextCol, vLbl.c_str());
    }
    // Axis border lines (left Y-axis and bottom X-axis)
    dl.AddLine(TEVector2(plotP0.x, plotP0.y), TEVector2(plotP0.x, plotP0.y + plotSz.y), axisLineCol, 1.5f);
    dl.AddLine(TEVector2(plotP0.x, plotP0.y + plotSz.y), TEVector2(plotP0.x + plotSz.x, plotP0.y + plotSz.y),
               axisLineCol, 1.5f);

    auto toScreen = [&](float32 t, float32 v) -> TEVector2
    {
        float32 nx = (t - minT) / (maxT - minT);
        float32 ny = 1.0f - (v - viewMinV) / (viewMaxV - viewMinV);
        return TEVector2(plotP0.x + nx * plotSz.x, plotP0.y + ny * plotSz.y);
    };

    // Zero axes (Y = 0 and X = 0)
    if (viewMinV <= 0.0f && viewMaxV >= 0.0f)
    {
        TEVector2 z0 = toScreen(minT, 0.0f);
        TEVector2 z1 = toScreen(maxT, 0.0f);
        dl.AddLine(z0, z1, TimeGUI::GetColorU32(TEColor(0.32f, 0.40f, 0.50f, 0.9f)), 1.5f);
    }
    if (minT <= 0.0f && maxT >= 0.0f)
    {
        TEVector2 x0 = toScreen(0.0f, viewMinV);
        TEVector2 x1 = toScreen(0.0f, viewMaxV);
        dl.AddLine(x0, x1, TimeGUI::GetColorU32(TEColor(0.32f, 0.40f, 0.50f, 0.7f)), 1.25f);
    }

    // Draw each visible channel curve + keyframes
    const int32 kSamples = 96;
    for (size_t c = 0; c < channels.Num(); ++c)
    {
        if (c < 4 && !st.ChannelVisible[c])
            continue;
        TECurveFloat *curve = channels[c].Curve;
        if (!curve || curve->Keys.IsEmpty())
            continue;

        uint32 lineCol = TimeGUI::GetColorU32(channels[c].Color);
        TEVector2 prevPt = toScreen(minT, curve->Evaluate(minT));
        for (int32 s = 1; s <= kSamples; ++s)
        {
            float32 frac = (float32)s / (float32)kSamples;
            float32 t = minT + frac * (maxT - minT);
            TEVector2 pt = toScreen(t, curve->Evaluate(t));
            dl.AddLine(prevPt, pt, lineCol, ((int32)c == st.SelectedChannel) ? 2.5f : 1.75f);
            prevPt = pt;
        }

        for (size_t k = 0; k < curve->Keys.Num(); ++k)
        {
            const TECurveKey &key = curve->Keys[k];
            TEVector2 kp = toScreen(key.Time, key.Value);
            bool isSel = ((int32)c == st.SelectedChannel && (int32)k == st.SelectedKey);
            float32 r = isSel ? 6.0f : 4.5f;
            dl.AddCircleFilled(kp, r, isSel ? TimeGUI::GetColorU32(TEColor(1.0f, 0.92f, 0.25f, 1.0f)) : lineCol, 12);
            dl.AddCircle(kp, r + 1.0f, TimeGUI::GetColorU32(TEColor(0.05f, 0.05f, 0.08f, 1.0f)), 12, 1.5f);
        }
    }

    // Draw UE5-style interactive Bezier tangent handles for the selected key
    float32 handleDt = Max(0.08f, (maxT - minT) * 0.14f);
    TEVector2 arriveHandlePos(0.0f, 0.0f);
    TEVector2 leaveHandlePos(0.0f, 0.0f);
    bool hasTangentHandles = false;
    if (st.SelectedChannel >= 0 && st.SelectedChannel < (int32)channels.Num())
    {
        TECurveFloat *selCurve = channels[st.SelectedChannel].Curve;
        if (selCurve && st.SelectedKey >= 0 && st.SelectedKey < (int32)selCurve->Keys.Num())
        {
            const TECurveKey &sk = selCurve->Keys[st.SelectedKey];
            if (sk.InterpMode == ECurveInterpMode::CubicBezier)
            {
                hasTangentHandles = true;
                TEVector2 kp = toScreen(sk.Time, sk.Value);
                arriveHandlePos = toScreen(sk.Time - handleDt, sk.Value - sk.ArriveTangent * handleDt);
                leaveHandlePos = toScreen(sk.Time + handleDt, sk.Value + sk.LeaveTangent * handleDt);

                uint32 armCol = TimeGUI::GetColorU32(TEColor(0.95f, 0.78f, 0.25f, 0.85f));
                uint32 knobFill = TimeGUI::GetColorU32(TEColor(0.12f, 0.16f, 0.22f, 1.0f));
                uint32 knobRing = TimeGUI::GetColorU32(TEColor(1.0f, 0.92f, 0.35f, 1.0f));
                dl.AddLine(kp, arriveHandlePos, armCol, 1.75f);
                dl.AddLine(kp, leaveHandlePos, armCol, 1.75f);
                dl.AddCircleFilled(arriveHandlePos, 4.5f, knobFill, 10);
                dl.AddCircle(arriveHandlePos, 4.5f, knobRing, 10, 1.75f);
                dl.AddCircleFilled(leaveHandlePos, 4.5f, knobFill, 10);
                dl.AddCircle(leaveHandlePos, 4.5f, knobRing, 10, 1.75f);
            }
        }
    }

    // Interactive tangent handle dragging, key selection/dragging, and double-click to add key
    TimeGUI::InvisibleButton("##CurveCanvasInteract", sz);
    bool hovered = TimeGUI::IsItemHovered();
    TEVector2 mouse = TimeGUI::GetMousePos();
    if (hovered && TimeGUI::IsMouseDoubleClicked(0))
    {
        TECurveFloat *active = channels[st.SelectedChannel].Curve;
        if (active)
        {
            float32 newT = minT + Clamp((mouse.x - plotP0.x) / Max(1.0f, plotSz.x), 0.0f, 1.0f) * (maxT - minT);
            float32 newV = viewMinV + (1.0f - Clamp((mouse.y - plotP0.y) / Max(1.0f, plotSz.y), 0.0f, 1.0f)) *
                                          (viewMaxV - viewMinV);
            CurveUtils::AddKey(*active, newT, newV, ECurveInterpMode::CubicBezier);
            CurveUtils::ComputeAutoTangents(*active);
            for (size_t k = 0; k < active->Keys.Num(); ++k)
            {
                if (fabsf(active->Keys[k].Time - newT) < 0.0001f)
                {
                    st.SelectedKey = (int32)k;
                    break;
                }
            }
            modified = true;
        }
    }
    else if (hovered && TimeGUI::IsMouseClicked(0))
    {
        bool hitTangent = false;
        if (hasTangentHandles)
        {
            float32 daX = mouse.x - arriveHandlePos.x;
            float32 daY = mouse.y - arriveHandlePos.y;
            float32 dlX = mouse.x - leaveHandlePos.x;
            float32 dlY = mouse.y - leaveHandlePos.y;
            if (daX * daX + daY * daY < 144.0f)
            {
                st.DraggingTangent = 1;
                hitTangent = true;
            }
            else if (dlX * dlX + dlY * dlY < 144.0f)
            {
                st.DraggingTangent = 2;
                hitTangent = true;
            }
        }

        if (!hitTangent)
        {
            float32 bestDistSq = 144.0f; // 12px hit radius
            int32 hitC = -1;
            int32 hitK = -1;
            for (size_t c = 0; c < channels.Num(); ++c)
            {
                if (c < 4 && !st.ChannelVisible[c])
                    continue;
                TECurveFloat *curve = channels[c].Curve;
                if (!curve)
                    continue;
                for (size_t k = 0; k < curve->Keys.Num(); ++k)
                {
                    TEVector2 kp = toScreen(curve->Keys[k].Time, curve->Keys[k].Value);
                    float32 dx = mouse.x - kp.x;
                    float32 dy = mouse.y - kp.y;
                    float32 d2 = dx * dx + dy * dy;
                    if (d2 < bestDistSq)
                    {
                        bestDistSq = d2;
                        hitC = (int32)c;
                        hitK = (int32)k;
                    }
                }
            }
            if (hitC >= 0 && hitK >= 0)
            {
                st.SelectedChannel = hitC;
                st.SelectedKey = hitK;
                st.DraggingChannel = hitC;
                st.DraggingKey = hitK;
            }
        }
    }

    if (st.DraggingTangent != 0)
    {
        if (TimeGUI::IsMouseDown(0) && st.SelectedChannel >= 0 && st.SelectedChannel < (int32)channels.Num())
        {
            TECurveFloat *curve = channels[st.SelectedChannel].Curve;
            if (curve && st.SelectedKey >= 0 && st.SelectedKey < (int32)curve->Keys.Num())
            {
                TECurveKey &sk = curve->Keys[st.SelectedKey];
                float32 mouseT = minT + ((mouse.x - plotP0.x) / Max(1.0f, plotSz.x)) * (maxT - minT);
                float32 mouseV =
                    viewMinV + (1.0f - ((mouse.y - plotP0.y) / Max(1.0f, plotSz.y))) * (viewMaxV - viewMinV);
                float32 dt = mouseT - sk.Time;
                float32 dv = mouseV - sk.Value;
                if (st.DraggingTangent == 1)
                {
                    float32 safeDt = Min(-0.01f, dt);
                    float32 slope = dv / safeDt;
                    sk.ArriveTangent = slope;
                    if (sk.TangentMode == ECurveTangentMode::Auto)
                        sk.TangentMode = ECurveTangentMode::Aligned;
                    if (sk.TangentMode == ECurveTangentMode::Aligned)
                        sk.LeaveTangent = slope;
                }
                else
                {
                    float32 safeDt = Max(0.01f, dt);
                    float32 slope = dv / safeDt;
                    sk.LeaveTangent = slope;
                    if (sk.TangentMode == ECurveTangentMode::Auto)
                        sk.TangentMode = ECurveTangentMode::Aligned;
                    if (sk.TangentMode == ECurveTangentMode::Aligned)
                        sk.ArriveTangent = slope;
                }
                modified = true;
            }
        }
        else
        {
            st.DraggingTangent = 0;
        }
    }
    else if (st.DraggingChannel >= 0 && st.DraggingKey >= 0)
    {
        if (TimeGUI::IsMouseDown(0) && st.DraggingChannel < (int32)channels.Num())
        {
            TECurveFloat *curve = channels[st.DraggingChannel].Curve;
            if (curve && st.DraggingKey < (int32)curve->Keys.Num())
            {
                float32 newT = minT + Clamp((mouse.x - plotP0.x) / Max(1.0f, plotSz.x), 0.0f, 1.0f) * (maxT - minT);
                float32 newV = viewMinV + (1.0f - Clamp((mouse.y - plotP0.y) / Max(1.0f, plotSz.y), 0.0f, 1.0f)) *
                                              (viewMaxV - viewMinV);
                curve->Keys[st.DraggingKey].Time = newT;
                curve->Keys[st.DraggingKey].Value = newV;
                CurveUtils::ComputeAutoTangents(*curve);
                modified = true;
            }
        }
        else
        {
            if (st.DraggingChannel < (int32)channels.Num() && channels[st.DraggingChannel].Curve)
            {
                channels[st.DraggingChannel].Curve->SortKeys();
                CurveUtils::ComputeAutoTangents(*channels[st.DraggingChannel].Curve);
            }
            st.DraggingChannel = -1;
            st.DraggingKey = -1;
        }
    }
    TimeGUI::EndChild();

    // Optional live RGBA color gradient strip for CurveColor
    if (colorGradientPreview)
    {
        TimeGUI::Spacing();
        TimeGUI::BeginChild("##ColorGradientStrip", TEVector2(canvasW, gradH), true);
        TEVector2 gp0 = TimeGUI::GetCursorScreenPos();
        TEVector2 gsz = TimeGUI::GetContentRegionAvail();
        auto gdl = TimeGUI::GetWindowDrawList();
        const int32 kSlices = 64;
        float32 sliceW = gsz.x / (float32)kSlices;
        for (int32 i = 0; i < kSlices; ++i)
        {
            float32 t = minT + ((float32)i + 0.5f) / (float32)kSlices * (maxT - minT);
            TEColor col = colorGradientPreview->Evaluate(t);
            col.r = Clamp(col.r, 0.0f, 1.0f);
            col.g = Clamp(col.g, 0.0f, 1.0f);
            col.b = Clamp(col.b, 0.0f, 1.0f);
            col.a = Clamp(col.a, 0.0f, 1.0f);
            gdl.AddRectFilled(TEVector2(gp0.x + i * sliceW, gp0.y),
                              TEVector2(gp0.x + (i + 1) * sliceW + 1.0f, gp0.y + gsz.y), TimeGUI::GetColorU32(col),
                              0.0f);
        }
        TimeGUI::EndChild();
    }
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    // 3. Right: Keyframe Inspector
    TimeGUI::BeginChild("##CurveInspectorPane", TEVector2(inspectorW, avail.y), true);
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Keyframe Inspector");
    TimeGUI::Separator();

    if (channels.Num() > 1)
    {
        if (TimeGUI::BeginCombo("Channel", channels[st.SelectedChannel].Name.c_str()))
        {
            for (size_t c = 0; c < channels.Num(); ++c)
            {
                if (TimeGUI::Selectable(channels[c].Name.c_str(), (int32)c == st.SelectedChannel))
                {
                    st.SelectedChannel = (int32)c;
                    st.SelectedKey = 0;
                }
            }
            TimeGUI::EndCombo();
        }
    }

    TECurveFloat *active = channels[st.SelectedChannel].Curve;
    if (active && !active->Keys.IsEmpty())
    {
        if (st.SelectedKey < 0 || st.SelectedKey >= (int32)active->Keys.Num())
            st.SelectedKey = 0;

        TECurveKey &key = active->Keys[st.SelectedKey];
        if (TimeGUI::DragFloat("Time", &key.Time, 0.01f))
            modified = true;
        if (TimeGUI::DragFloat("Value", &key.Value, 0.01f))
            modified = true;
        if (TimeGUI::DragFloat("Arrive Tangent", &key.ArriveTangent, 0.05f))
            modified = true;
        if (TimeGUI::DragFloat("Leave Tangent", &key.LeaveTangent, 0.05f))
            modified = true;

        int32 interpVal = (int32)key.InterpMode;
        if (DrawReflectedEnumCombo("Interp Mode", "ECurveInterpMode", interpVal))
        {
            key.InterpMode = (ECurveInterpMode)interpVal;
            CurveUtils::ComputeAutoTangents(*active);
            modified = true;
        }

        if (key.InterpMode == ECurveInterpMode::CubicBezier)
        {
            int32 tangentVal = (int32)key.TangentMode;
            if (DrawReflectedEnumCombo("Tangent Mode", "ECurveTangentMode", tangentVal))
            {
                key.TangentMode = (ECurveTangentMode)tangentVal;
                CurveUtils::ComputeAutoTangents(*active);
                modified = true;
            }
        }

        if (active->Keys.Num() > 1 && EditorUtils::DangerIconButton("Delete Key##DelKey", "UI/DeleteIcon"))
        {
            active->Keys.RemoveAt((size_t)st.SelectedKey);
            st.SelectedKey = Max(0, st.SelectedKey - 1);
            modified = true;
        }

        TimeGUI::Separator();
        TimeGUI::TextDisabled("Keys (%zu)", active->Keys.Num());
        for (size_t k = 0; k < active->Keys.Num(); ++k)
        {
            TimeGUI::PushID((int32)k + 3000);
            TEString row = "Key " + TEString::FromInt((int32)k) + "  (t=" + TEString::FromFloat(active->Keys[k].Time) +
                           ", v=" + TEString::FromFloat(active->Keys[k].Value) + ")";
            if (TimeGUI::Selectable(row.c_str(), (int32)k == st.SelectedKey))
                st.SelectedKey = (int32)k;
            TimeGUI::PopID();
        }
    }
    else
    {
        TimeGUI::TextDisabled("No keyframes. Click Add Key.");
    }

    TimeGUI::EndChild();

    if (modified)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    return modified;
}

// ============================================================================
// CurveFloatAssetEditor
// ============================================================================
TEString CurveFloatAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "CurveFloat: " + name +
           "\n"
           "Key: 0.0 | 0.0 | 0.0 | 1.5 | CubicBezier\n"
           "Key: 0.5 | 0.75 | 0.5 | 0.5 | CubicBezier\n"
           "Key: 1.0 | 1.0 | 0.0 | 0.0 | CubicBezier\n";
}

void CurveFloatAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    CurveFloatAsset *asset = world.GetData<CurveFloatAsset>(tab.LoadedAssetHandle);
    if (!asset)
    {
        bool loaded = !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath) &&
                      AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "CurveFloat") !=
                          NullAssetHandle;
        asset = world.GetData<CurveFloatAsset>(tab.LoadedAssetHandle);
        if (!loaded || !asset || asset->CurveData.Curve.IsEmpty())
        {
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "CurveFloat",
                                           tab.AssetPath.IsEmpty() ? "CurveFloat" : tab.AssetPath.GetStem(),
                                           tab.AssetPath);
            asset = world.GetData<CurveFloatAsset>(tab.LoadedAssetHandle);
        }
    }
    if (!asset)
        return;

    TEArray<CurveChannelDesc> channels;
    channels.Add({"Value", TEColor(0.25f, 0.85f, 1.0f, 1.0f), &asset->CurveData.Curve});
    DrawCurveWorkspace(tab, "CurveFloat: " + asset->CurveData.Name, channels);
}

bool CurveFloatAssetEditor::SaveTab(EditorTab &tab)
{
    if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
        return false;
    if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

// ============================================================================
// CurveVectorAssetEditor
// ============================================================================
TEString CurveVectorAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "CurveVector: " + name +
           "\n"
           "Key: 0.0 | 0.0 | 0.0 | 0.0\n"
           "Key: 1.0 | 1.0 | 1.0 | 1.0\n";
}

void CurveVectorAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    CurveVectorAsset *asset = world.GetData<CurveVectorAsset>(tab.LoadedAssetHandle);
    if (!asset)
    {
        bool loaded = !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath) &&
                      AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "CurveVector") !=
                          NullAssetHandle;
        asset = world.GetData<CurveVectorAsset>(tab.LoadedAssetHandle);
        if (!loaded || !asset || asset->CurveData.Curve.X.IsEmpty())
        {
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "CurveVector",
                                           tab.AssetPath.IsEmpty() ? "CurveVector" : tab.AssetPath.GetStem(),
                                           tab.AssetPath);
            asset = world.GetData<CurveVectorAsset>(tab.LoadedAssetHandle);
        }
    }
    if (!asset)
        return;

    TEArray<CurveChannelDesc> channels;
    channels.Add({"X", TEColor(0.95f, 0.30f, 0.30f, 1.0f), &asset->CurveData.Curve.X});
    channels.Add({"Y", TEColor(0.30f, 0.92f, 0.40f, 1.0f), &asset->CurveData.Curve.Y});
    channels.Add({"Z", TEColor(0.35f, 0.60f, 1.0f, 1.0f), &asset->CurveData.Curve.Z});
    DrawCurveWorkspace(tab, "CurveVector: " + asset->CurveData.Name, channels);
}

bool CurveVectorAssetEditor::SaveTab(EditorTab &tab)
{
    if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
        return false;
    if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

// ============================================================================
// CurveColorAssetEditor
// ============================================================================
TEString CurveColorAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "CurveColor: " + name +
           "\n"
           "Key: 0.0 | 1.0 | 0.8 | 0.2 | 1.0\n"
           "Key: 1.0 | 1.0 | 0.1 | 0.1 | 0.0\n";
}

void CurveColorAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    CurveColorAsset *asset = world.GetData<CurveColorAsset>(tab.LoadedAssetHandle);
    if (!asset)
    {
        bool loaded = !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath) &&
                      AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "CurveColor") !=
                          NullAssetHandle;
        asset = world.GetData<CurveColorAsset>(tab.LoadedAssetHandle);
        if (!loaded || !asset || asset->CurveData.Curve.R.IsEmpty())
        {
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "CurveColor",
                                           tab.AssetPath.IsEmpty() ? "CurveColor" : tab.AssetPath.GetStem(),
                                           tab.AssetPath);
            asset = world.GetData<CurveColorAsset>(tab.LoadedAssetHandle);
        }
    }
    if (!asset)
        return;

    TEArray<CurveChannelDesc> channels;
    channels.Add({"R", TEColor(0.95f, 0.30f, 0.30f, 1.0f), &asset->CurveData.Curve.R});
    channels.Add({"G", TEColor(0.30f, 0.92f, 0.40f, 1.0f), &asset->CurveData.Curve.G});
    channels.Add({"B", TEColor(0.35f, 0.60f, 1.0f, 1.0f), &asset->CurveData.Curve.B});
    channels.Add({"A", TEColor(0.88f, 0.88f, 0.92f, 1.0f), &asset->CurveData.Curve.A});
    DrawCurveWorkspace(tab, "CurveColor: " + asset->CurveData.Name, channels, &asset->CurveData.Curve);
}

bool CurveColorAssetEditor::SaveTab(EditorTab &tab)
{
    if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
        return false;
    if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

void CurveFloatAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/CurveFloatIcon", min, max);
}

void CurveVectorAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/CurveVectorIcon", min, max);
}

void CurveColorAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/CurveColorIcon", min, max);
}

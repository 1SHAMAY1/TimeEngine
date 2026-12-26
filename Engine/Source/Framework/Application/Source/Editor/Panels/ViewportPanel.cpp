#include "PreRequisites.h"
#include "Editor/Panels/ViewportPanel.hpp"
#include "Log.h"
#include "Scene.hpp"
#include "TransformComponent.hpp"
#include "EditorSaveManager.hpp"
#include "EditorUtils.hpp"
#include "ViewportContextMenu.hpp"
#include "GameplayUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Layers/ProfilingLayer.hpp"
#include "Framebuffer.hpp"
#include "RendererAPI.hpp"
#include "TimeGUI.hpp"
#include "UIWidget.hpp"
#include "InputRouter.hpp"
#include "Editor/Viewport/IViewportClient.hpp"
#include "StickyNoteComponent.hpp"
#include "EditorMode.hpp"
#include "Editor/DragDrop/DragDropManager.hpp"
#include "TScriptAutoComplete.hpp"
#include "AssetManager.hpp"
#include "RendererContext.hpp"

static float s_CurrentSnap = 1.0f;

void ViewportPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    TEString sceneTitle = "Viewport";
    auto activeScene = editor->GetActiveScene();
    if (activeScene && !activeScene->GetName().empty())
    {
        sceneTitle = activeScene->GetName();
        if (sceneTitle.EndsWith(".teasset"))
            sceneTitle = sceneTitle.Left(sceneTitle.Length() - 8);
    }
    TEString windowTitle = sceneTitle + "###Viewport";

    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(0.0f, 0.0f));
    TimeGUI::Begin(windowTitle.c_str(), nullptr,
                   TimeGUIWindowFlags_NoScrollbar | TimeGUIWindowFlags_NoScrollWithMouse | TimeGUIWindowFlags_NoMove);
    TimeGUI::PopStyleVar();

    editor->SetViewportFocused(TimeGUI::IsWindowFocused());
    editor->SetViewportHovered(TimeGUI::IsWindowHovered());

    TEVector2 viewportPanelSize = TimeGUI::GetContentRegionAvail();
    editor->SetViewportPos(TimeGUI::GetCursorScreenPos());

    auto fb = editor->GetFramebuffer();
    bool hasValidTexture = false;
    if (viewportPanelSize.x > 0.0f && viewportPanelSize.y > 0.0f)
    {
        editor->SetPendingViewportSize(viewportPanelSize);
    }

    if (fb)
    {
        uintptr_t textureID = fb->GetColorAttachmentRendererID();
        if (textureID != 0 && viewportPanelSize.x > 0.0f && viewportPanelSize.y > 0.0f)
        {
            bool flipY =
                (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
            TEVector2 uv0 = flipY ? TEVector2(0, 1) : TEVector2(0, 0);
            TEVector2 uv1 = flipY ? TEVector2(1, 0) : TEVector2(1, 1);
            TimeGUI::Image((TimeGUI::TimeGUITextureID)textureID, TEVector2(viewportPanelSize.x, viewportPanelSize.y),
                           uv0, uv1);
            DragDropManager::ExecuteTarget(DragDropTargetContext::Viewport, nullptr, editor);
            hasValidTexture = true;
        }
    }

    if (!hasValidTexture && viewportPanelSize.x > 0.0f && viewportPanelSize.y > 0.0f)
    {
        TimeGUI::Dummy(viewportPanelSize);
    }

    // Viewport Screen Bounds & Infinite 2D Grid
    TEVector2 vpMin = TimeGUI::GetItemRectMin();
    TEVector2 vpSize = TimeGUI::GetItemRectSize();
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    editor->SetViewportPos(vpMin);

    TERef<IViewportClient> viewportClient = editor->GetActiveViewportClient();
    const bool wantsGrid = viewportClient ? viewportClient->WantsEditorGrid() : true;
    const bool wantsGizmos = viewportClient ? viewportClient->WantsEditorGizmos() : true;
    const bool wantsOverlays = viewportClient ? viewportClient->WantsEditorOverlays() : true;
    const bool isGameplayViewport = viewportClient ? viewportClient->IsGameplayViewport() : false;

    // Publish InputSurface bounds to InputRouter
    InputSurface surface;
    surface.Min = vpMin;
    surface.Size = vpSize;
    surface.IsHovered = editor->IsViewportHovered();
    surface.IsFocused = editor->IsViewportFocused();
    surface.IsGameplayActive = isGameplayViewport;
    InputRouter::Get().SetActiveSurface(surface);
    surface = InputRouter::Get().GetActiveSurface();

    if (viewportClient && editor->IsViewportHovered() && TimeGUI::IsMouseClicked(0) && !TimeGUI::IsAnyItemHovered())
    {
        viewportClient->OnViewportClicked(surface);
    }

    TEVector camPos = editor->GetCameraPosition();
    float camZoom = editor->GetCameraZoom();

    if (vpSize.x > 0.0f && vpSize.y > 0.0f)
    {
        if (hasValidTexture)
        {
            if (wantsGrid)
            {
                EditorUtils::DrawInfinite2DGrid(dl, vpMin, vpSize, TEVector2(camPos.x, camPos.y), camZoom);
            }
        }
        else
        {
            dl.AddRectFilled(vpMin, vpMin + vpSize, 0xFF181818);
        }

        if (wantsOverlays)
        {
            if (EditorMode *activeMode = EditorModeRegistry::GetActiveMode())
            {
                activeMode->OnViewportOverlayRender(editor.get(), vpMin, vpSize);
            }
        }
    }

    bool isGizmoHovered = false;
    const bool isTilemapPainterActive =
        (EditorModeRegistry::GetActiveMode() && EditorModeRegistry::GetActiveMode()->GetName() == "Tilemap Painter");

    // ── Interactive Transform Gizmo for Selected Entity ───────────────────────
    if (wantsGizmos && !isTilemapPainterActive && activeScene && editor->GetGizmoType() != EditorLayer::GizmoType::None)
    {
        const auto &selected = editor->GetSelectedEntities();
        if (!selected.empty())
        {
            Entity primaryEntity = *selected.begin();
            auto &em = activeScene->GetEntityManager();
            auto *tc = em.GetComponent<TransformComponent>(primaryEntity);
            if (tc)
            {
                TEMatrix4 worldMat = GameplayUtils::ResolveWorldTransform(em, primaryEntity);
                TEVector2 worldPos(worldMat[3][0], worldMat[3][1]);
                TEVector2 screenPos = vpMin + GameplayUtils::WorldToViewportPixel(
                                                  worldPos, vpSize, TEVector2(camPos.x, camPos.y), camZoom);

                int gizmoMode = 0;
                if (editor->GetGizmoType() == EditorLayer::GizmoType::Translate)
                    gizmoMode = 1;
                else if (editor->GetGizmoType() == EditorLayer::GizmoType::Rotate)
                    gizmoMode = 2;
                else if (editor->GetGizmoType() == EditorLayer::GizmoType::Scale)
                    gizmoMode = 3;

                if (gizmoMode > 0)
                {
                    static int s_ActiveGizmoAxis = -1; // 0 = Center, 1 = X, 2 = Y
                    static bool s_IsGizmoDragging = false;
                    static TEVector2 s_DragStartMouse = {0, 0};
                    static TEVector s_DragStartPos = {0, 0, 0};
                    static float s_DragStartRot = 0.0f;
                    static TEVector s_DragStartScale = {1, 1, 1};

                    TEVector2 mousePos = TimeGUI::GetMousePos();
                    float armLen = 48.0f;
                    float hitRadius = 14.0f;

                    bool hoveredCenter = (mousePos - screenPos).Length() <= 10.0f;
                    bool hoveredX = (mousePos.x >= screenPos.x && mousePos.x <= screenPos.x + armLen + 10.0f &&
                                     Abs(mousePos.y - screenPos.y) <= hitRadius);
                    bool hoveredY = (mousePos.y <= screenPos.y && mousePos.y >= screenPos.y - armLen - 10.0f &&
                                     Abs(mousePos.x - screenPos.x) <= hitRadius);
                    isGizmoHovered = hoveredCenter || hoveredX || hoveredY;

                    editor->SetGizmoDragging(s_IsGizmoDragging || isGizmoHovered);

                    if (editor->IsViewportHovered() && TimeGUI::IsMouseClicked(0) && isGizmoHovered &&
                        !TimeGUI::IsAnyItemHovered())
                    {
                        s_IsGizmoDragging = true;
                        s_DragStartMouse = mousePos;
                        s_DragStartPos = tc->Transform.Position;
                        s_DragStartRot = tc->Transform.Rotation.Roll;
                        s_DragStartScale = tc->Transform.Scale.Scale;
                        if (hoveredCenter)
                            s_ActiveGizmoAxis = 0;
                        else if (hoveredX)
                            s_ActiveGizmoAxis = 1;
                        else if (hoveredY)
                            s_ActiveGizmoAxis = 2;
                    }

                    if (s_IsGizmoDragging)
                    {
                        if (TimeGUI::IsMouseDown(0))
                        {
                            float aspect = (vpSize.y > 0) ? vpSize.x / vpSize.y : 1.0f;
                            float worldPerPixelX = (aspect * camZoom * 2.0f) / (vpSize.x > 0 ? vpSize.x : 1.0f);
                            float worldPerPixelY = (camZoom * 2.0f) / (vpSize.y > 0 ? vpSize.y : 1.0f);

                            TEVector2 mouseDelta = mousePos - s_DragStartMouse;
                            float worldDeltaX = mouseDelta.x * worldPerPixelX;
                            float worldDeltaY = -mouseDelta.y * worldPerPixelY;

                            float localDeltaX = worldDeltaX;
                            float localDeltaY = worldDeltaY;

                            if (tc->Parent != 0 && em.IsValid(tc->Parent))
                            {
                                TEMatrix4 pMat =
                                    GameplayUtils::ResolveWorldTransform(em, Entity(tc->Parent, &em));
                                float pRot = Atan2(pMat[0][1], pMat[0][0]);
                                float pScaleX = Sqrt(pMat[0][0] * pMat[0][0] + pMat[0][1] * pMat[0][1]);
                                float pScaleY = Sqrt(pMat[1][0] * pMat[1][0] + pMat[1][1] * pMat[1][1]);
                                if (pScaleX < 0.0001f)
                                    pScaleX = 1.0f;
                                if (pScaleY < 0.0001f)
                                    pScaleY = 1.0f;

                                float cosA = Cos(-pRot);
                                float sinA = Sin(-pRot);
                                localDeltaX = (worldDeltaX * cosA - worldDeltaY * sinA) / pScaleX;
                                localDeltaY = (worldDeltaX * sinA + worldDeltaY * cosA) / pScaleY;
                            }

                            bool snapEnabled = (s_CurrentSnap > 0.0f) || TimeGUI::GetIO().KeyCtrl;

                            if (gizmoMode == 1) // Translate
                            {
                                float targetX = s_DragStartPos.x;
                                float targetY = s_DragStartPos.y;

                                if (s_ActiveGizmoAxis == 0 || s_ActiveGizmoAxis == 1)
                                    targetX += localDeltaX;
                                if (s_ActiveGizmoAxis == 0 || s_ActiveGizmoAxis == 2)
                                    targetY += localDeltaY;

                                if (snapEnabled && s_CurrentSnap > 0.0f)
                                {
                                    targetX = Round(targetX / s_CurrentSnap) * s_CurrentSnap;
                                    targetY = Round(targetY / s_CurrentSnap) * s_CurrentSnap;
                                }

                                tc->Transform.Position.x = targetX;
                                tc->Transform.Position.y = targetY;

                                // Dotted line & delta badge from start to current position
                                TEVector2 startScreen = vpMin + GameplayUtils::WorldToViewportPixel(
                                                                    TEVector2(s_DragStartPos.x, s_DragStartPos.y),
                                                                    vpSize, TEVector2(camPos.x, camPos.y), camZoom);
                                EditorUtils::DrawDottedLine(dl, startScreen, screenPos, 0xFFFFFFFF, 0xFF000000, 5.0f,
                                                            2.0f);

                                float dX = targetX - s_DragStartPos.x;
                                float dY = targetY - s_DragStartPos.y;
                                float dist = Sqrt(dX * dX + dY * dY);
                                TEString badge = "dX: " + TEString::FromFloat(dX, 2) +
                                                 "  dY: " + TEString::FromFloat(dY, 2) +
                                                 "  (Dist: " + TEString::FromFloat(dist, 2) + ")";
                                EditorUtils::DrawDeltaBadge(dl, screenPos + TEVector2(16.0f, 16.0f), badge);
                            }
                            else if (gizmoMode == 2) // Rotate (2D Planar Z-Axis / Roll)
                            {
                                TEVector2 pivotToStart = s_DragStartMouse - screenPos;
                                TEVector2 pivotToCur = mousePos - screenPos;
                                float angleDeltaDeg = 0.0f;
                                if (pivotToStart.Length() > 4.0f && pivotToCur.Length() > 4.0f)
                                {
                                    float aStart = Atan2(-pivotToStart.y, pivotToStart.x);
                                    float aCur = Atan2(-pivotToCur.y, pivotToCur.x);
                                    angleDeltaDeg = Degrees(aCur - aStart);
                                }
                                else
                                {
                                    angleDeltaDeg = (mouseDelta.x - mouseDelta.y) * 0.5f;
                                }

                                float targetRot = s_DragStartRot + angleDeltaDeg;
                                float snapStep = 15.0f;
                                if (snapEnabled)
                                {
                                    targetRot = Round(targetRot / snapStep) * snapStep;
                                }

                                tc->Transform.Rotation.Roll = targetRot;

                                // Render Circular Protractor Overlay
                                EditorUtils::DrawProtractorGizmo(dl, screenPos, 68.0f, s_DragStartRot, targetRot,
                                                                 snapStep);
                            }
                            else if (gizmoMode == 3) // Scale
                            {
                                float scaleFactor = 0.02f;
                                float targetScaleX = s_DragStartScale.x;
                                float targetScaleY = s_DragStartScale.y;

                                if (s_ActiveGizmoAxis == 0 || s_ActiveGizmoAxis == 1)
                                    targetScaleX = Max(0.01f, s_DragStartScale.x + mouseDelta.x * scaleFactor);
                                if (s_ActiveGizmoAxis == 0 || s_ActiveGizmoAxis == 2)
                                    targetScaleY = Max(0.01f, s_DragStartScale.y - mouseDelta.y * scaleFactor);

                                float snapScaleStep = 0.1f;
                                if (snapEnabled)
                                {
                                    targetScaleX = Round(targetScaleX / snapScaleStep) * snapScaleStep;
                                    targetScaleY = Round(targetScaleY / snapScaleStep) * snapScaleStep;
                                }

                                tc->Transform.Scale.Scale.x = targetScaleX;
                                tc->Transform.Scale.Scale.y = targetScaleY;

                                EditorUtils::DrawDottedLine(dl, s_DragStartMouse, mousePos, 0xFFFFFFFF, 0xFF000000,
                                                            4.0f, 2.0f);
                                TEString badge = "Sx: " + TEString::FromFloat(targetScaleX, 2) +
                                                 "x  Sy: " + TEString::FromFloat(targetScaleY, 2) + "x";
                                EditorUtils::DrawDeltaBadge(dl, mousePos + TEVector2(16.0f, 16.0f), badge);
                            }

                            if (editor && editor->GetActiveScene())
                            {
                                editor->GetActiveScene()->MarkDirty(true);
                            }
                        }
                        else
                        {
                            s_IsGizmoDragging = false;
                            s_ActiveGizmoAxis = -1;
                            editor->SetGizmoDragging(false);
                        }
                    }

                    EditorUtils::DrawTransformGizmo(dl, screenPos, gizmoMode, isGizmoHovered, s_IsGizmoDragging);
                }
            }
        }
    }

    // ── Render Sticky Notes in Viewport ──────────────────────────────────────
    if (activeScene)
    {
        auto &em = activeScene->GetEntityManager();
        TEArray<EntityID> entities;
        entities.Reserve(em.GetAliveCount());
        em.ForEachAliveEntity([&](EntityID id) { entities.Add(id); });
        for (EntityID id : entities)
        {
            Entity entity(id, &em);
            auto *note = em.GetComponent<StickyNoteComponent>(entity);
            auto *tc = em.GetComponent<TransformComponent>(entity);
            if (!note || !tc)
                continue;

            TEVector2 worldPos(tc->Transform.Position.x, tc->Transform.Position.y);
            TEVector2 noteScreenPos =
                vpMin + GameplayUtils::WorldToViewportPixel(worldPos, vpSize, TEVector2(camPos.x, camPos.y), camZoom);

            uint32_t headerColor = 0xFF42A5F5; // Default Blue
            uint32_t bodyColor = 0xEE1E293B;

            switch (note->ColorTheme)
            {
            case EStickyNoteColor::Yellow:
                headerColor = 0xFFF9A825;
                bodyColor = 0xEE332A15;
                break;
            case EStickyNoteColor::Green:
                headerColor = 0xFF43A047;
                bodyColor = 0xEE142E1B;
                break;
            case EStickyNoteColor::Pink:
                headerColor = 0xFFE91E63;
                bodyColor = 0xEE381424;
                break;
            case EStickyNoteColor::Dark:
                headerColor = 0xFF475569;
                bodyColor = 0xEE1E293B;
                break;
            case EStickyNoteColor::Custom:
            {
                uint32_t r = static_cast<uint32_t>(Clamp(note->CustomColor.r * 255.0f, 0.0f, 255.0f));
                uint32_t g = static_cast<uint32_t>(Clamp(note->CustomColor.g * 255.0f, 0.0f, 255.0f));
                uint32_t b = static_cast<uint32_t>(Clamp(note->CustomColor.b * 255.0f, 0.0f, 255.0f));
                headerColor = 0xFF000000 | (b << 16) | (g << 8) | r;
                bodyColor = 0xEE000000 | ((b / 3) << 16) | ((g / 3) << 8) | (r / 3);
                break;
            }
            case EStickyNoteColor::Blue:
            default:
                headerColor = 0xFF1E88E5;
                bodyColor = 0xEE102A43;
                break;
            }

            float noteW = note->IsCollapsed ? 140.0f : ((note->Size.x >= 60.0f) ? note->Size.x : 220.0f);
            float noteH = note->IsCollapsed ? 26.0f : ((note->Size.y >= 40.0f) ? note->Size.y : 130.0f);

            bool isSelected = editor->GetSelectedEntities().find(entity) != editor->GetSelectedEntities().end();

            // Draw note card background & header
            dl.AddRectFilled(noteScreenPos, noteScreenPos + TEVector2(noteW, noteH), bodyColor, 6.0f);
            dl.AddRectFilled(noteScreenPos, noteScreenPos + TEVector2(noteW, 24.0f), headerColor, 6.0f);
            dl.AddRect(noteScreenPos, noteScreenPos + TEVector2(noteW, noteH), isSelected ? 0xFFFFFFFF : headerColor,
                       6.0f, 0, isSelected ? 2.0f : 1.5f);

            // Note title
            dl.AddText(noteScreenPos + TEVector2(8.0f, 4.0f), 0xFFFFFFFF, note->Title.c_str());

            // Note body text (if expanded) with boundary text wrapping
            if (!note->IsCollapsed && !note->Content.IsEmpty())
            {
                dl.PushClipRect(noteScreenPos + TEVector2(6.0f, 26.0f),
                                noteScreenPos + TEVector2(noteW - 6.0f, noteH - 6.0f), true);

                float wrapWidth = noteW - 16.0f;
                float lineHeight = 16.0f;
                float currentY = noteScreenPos.y + 30.0f;

                TEArray<TEString> paragraphs = note->Content.Split("\n");
                for (const auto &para : paragraphs)
                {
                    if (currentY + lineHeight > noteScreenPos.y + noteH)
                        break;

                    if (para.IsEmpty())
                    {
                        currentY += lineHeight * 0.7f;
                        continue;
                    }

                    TEArray<TEString> words = para.Split(" ");
                    TEString currentLine = "";

                    for (const auto &w : words)
                    {
                        TEString testLine = currentLine.IsEmpty() ? w : (currentLine + " " + w);
                        TEVector2 textSize = TimeGUI::CalcTextSize(testLine);
                        if (textSize.x > wrapWidth && !currentLine.IsEmpty())
                        {
                            dl.AddText(TEVector2(noteScreenPos.x + 8.0f, currentY), 0xFFE2E8F0, currentLine.c_str());
                            currentY += lineHeight;
                            if (currentY + lineHeight > noteScreenPos.y + noteH)
                                break;
                            currentLine = w;
                        }
                        else
                        {
                            currentLine = testLine;
                        }
                    }

                    if (!currentLine.IsEmpty() && currentY + lineHeight <= noteScreenPos.y + noteH)
                    {
                        dl.AddText(TEVector2(noteScreenPos.x + 8.0f, currentY), 0xFFE2E8F0, currentLine.c_str());
                        currentY += lineHeight;
                    }
                }

                dl.PopClipRect();

                // Interactive resize grip in bottom-right corner when selected
                if (isSelected)
                {
                    TEVector2 br = noteScreenPos + TEVector2(noteW, noteH);
                    dl.AddLine(TEVector2(br.x - 10.0f, br.y - 2.0f), TEVector2(br.x - 2.0f, br.y - 10.0f), 0xFFCCCCCC,
                               1.5f);
                    dl.AddLine(TEVector2(br.x - 6.0f, br.y - 2.0f), TEVector2(br.x - 2.0f, br.y - 6.0f), 0xFFCCCCCC,
                               1.5f);

                    TEVector2 mPos = TimeGUI::GetMousePos();
                    bool isOverGrip =
                        (mPos.x >= br.x - 12.0f && mPos.x <= br.x && mPos.y >= br.y - 12.0f && mPos.y <= br.y);
                    static EntityID s_ResizingNoteID = 0;

                    if (isOverGrip && TimeGUI::IsMouseClicked(0))
                    {
                        s_ResizingNoteID = id;
                    }

                    if (s_ResizingNoteID == id)
                    {
                        if (TimeGUI::IsMouseDown(0))
                        {
                            float newW = mPos.x - noteScreenPos.x;
                            float newH = mPos.y - noteScreenPos.y;
                            note->Size.x = (newW >= 80.0f) ? newW : 80.0f;
                            note->Size.y = (newH >= 50.0f) ? newH : 50.0f;
                        }
                        else
                        {
                            s_ResizingNoteID = 0;
                        }
                    }
                }
            }
        }
    }

    EditorMode *activeMode = EditorModeRegistry::GetActiveMode();
    const bool modeWantsSplitView = (activeMode && activeMode->WantsViewportSplitView());
    const float leftInset = (activeMode && vpSize.x > 100.0f) ? activeMode->GetViewportLeftInset(vpSize.x) : 0.0f;

    TEVector2 mousePos = TimeGUI::GetMousePos();
    TEVector2 overlayPosLeft = TEVector2(vpMin.x + leftInset + 12.0f, vpMin.y + 12.0f);

    // Dynamically calculate left pill width strictly from registered items
    auto topLeftItems =
        ViewportOverlayRegistry::GetItems(ViewportOverlayCorner::TopLeft, ViewportOverlayAlignment::Left);
    float pillLeftWidth = 8.0f; // Padding
    for (const auto &item : topLeftItems)
    {
        pillLeftWidth += (item.label.IsEmpty() ? 28.0f : (TimeGUI::CalcTextSize(item.label.c_str()).x + 16.0f)) + 4.0f;
    }
    if (pillLeftWidth < 40.0f)
        pillLeftWidth = 40.0f;

    float pillHeight = 32.0f;
    bool isOverLeftPill = (mousePos.x >= overlayPosLeft.x && mousePos.x <= overlayPosLeft.x + pillLeftWidth &&
                           mousePos.y >= overlayPosLeft.y && mousePos.y <= overlayPosLeft.y + pillHeight);

    float pillRightWidth = 260.0f;
    TEVector2 overlayPosRight = TEVector2(vpMin.x + vpSize.x - pillRightWidth - 12.0f, vpMin.y + 12.0f);
    bool isOverRightPill =
        !modeWantsSplitView && (mousePos.x >= overlayPosRight.x && mousePos.x <= overlayPosRight.x + pillRightWidth &&
                                mousePos.y >= overlayPosRight.y && mousePos.y <= overlayPosRight.y + pillHeight);

    bool isOverOverlayUI = isOverLeftPill || isOverRightPill;

    // ── Left-Click Entity Selection Raycast ───────────────────────────────────
    if (wantsGizmos && !isTilemapPainterActive && editor->IsViewportHovered() && !editor->IsGizmoDragging() &&
        !isGizmoHovered && !isOverOverlayUI && TimeGUI::IsMouseClicked(0))
    {
        if (mousePos.x >= vpMin.x && mousePos.x <= vpMin.x + vpSize.x && mousePos.y >= vpMin.y &&
            mousePos.y <= vpMin.y + vpSize.y)
        {
            TEVector2 pixelPos = mousePos - vpMin;
            TEVector2 worldMouse =
                GameplayUtils::ViewportPixelToWorld(pixelPos, vpSize, TEVector2(camPos.x, camPos.y), camZoom);

            Entity hitEntity;

            // Prioritize clicking directly on Sticky Note cards in screen-space
            activeScene->GetEntityManager().ForEachAliveEntity(
                [&](EntityID id)
                {
                    if (hitEntity.IsValid())
                        return;
                    Entity e(id, &activeScene->GetEntityManager());
                    auto *sn = e.GetComponent<StickyNoteComponent>();
                    auto *snTc = e.GetComponent<TransformComponent>();
                    if (sn && snTc)
                    {
                        TEVector2 snWorldPos(snTc->Transform.Position.x, snTc->Transform.Position.y);
                        TEVector2 snScreen = vpMin + GameplayUtils::WorldToViewportPixel(
                                                         snWorldPos, vpSize, TEVector2(camPos.x, camPos.y), camZoom);
                        float snW = sn->IsCollapsed ? 140.0f : ((sn->Size.x >= 60.0f) ? sn->Size.x : 220.0f);
                        float snH = sn->IsCollapsed ? 26.0f : ((sn->Size.y >= 40.0f) ? sn->Size.y : 130.0f);

                        if (mousePos.x >= snScreen.x && mousePos.x <= snScreen.x + snW && mousePos.y >= snScreen.y &&
                            mousePos.y <= snScreen.y + snH)
                        {
                            hitEntity = e;
                        }
                    }
                });

            if (!hitEntity.IsValid())
            {
                hitEntity = GameplayUtils::PickEntity(*activeScene, worldMouse);
            }

            TE_CORE_INFO("[Viewport Click] Pixel=({0}, {1}), World=({2}, {3}), Hit={4}", pixelPos.x, pixelPos.y,
                         worldMouse.x, worldMouse.y, hitEntity.IsValid() ? (uint64_t)hitEntity : 0);

            if (hitEntity.IsValid())
            {
                bool control = TimeGUI::GetIO().KeyCtrl;
                editor->SelectEntity(hitEntity, false, control);
            }
            else
            {
                editor->ClearSelection();
            }
        }
    }

    // ── Right-Click to Spawn ViewportContextMenu Layer ────────────────────────
    if (wantsOverlays && editor->IsViewportHovered() && !isOverOverlayUI && TimeGUI::IsMouseClicked(1))
    {
        if (mousePos.x >= vpMin.x && mousePos.x <= vpMin.x + vpSize.x && mousePos.y >= vpMin.y &&
            mousePos.y <= vpMin.y + vpSize.y)
        {
            ViewportContextMenu::OpenAt(mousePos, editor->GetHoveredEntity());
        }
    }

    // ── Group 1: Top-Left Overlay Pill (Driven cleanly by ViewportOverlayRegistry) ──
    if (wantsOverlays && !topLeftItems.IsEmpty())
    {
        dl.AddRectFilled(overlayPosLeft, TEVector2(overlayPosLeft.x + pillLeftWidth, overlayPosLeft.y + pillHeight),
                         0xD013161C, 6.0f);
        dl.AddRect(overlayPosLeft, TEVector2(overlayPosLeft.x + pillLeftWidth, overlayPosLeft.y + pillHeight),
                   0x90283040, 6.0f, 0, 1.0f);

        TimeGUI::SetCursorScreenPos(TEVector2(overlayPosLeft.x + 4.0f, overlayPosLeft.y + 3.0f));
        TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameRounding, 4.0f);
        TimeGUI::PushStyleVar(TimeGUIStyleVar_ItemSpacing, TEVector2(4.0f, 0.0f));
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.16f, 0.19f, 0.25f, 0.90f));
        TimeGUI::PushStyleColor(TimeGUICol_Border, TEVector4(0.25f, 0.30f, 0.40f, 0.8f));

        for (size_t i = 0; i < topLeftItems.Num(); ++i)
        {
            const auto &item = topLeftItems[i];
            if (item.onCustomRender)
            {
                item.onCustomRender();
            }
            else if (item.ownerOverlay)
            {
                item.ownerOverlay->OnRenderCustom(item.id, editor);
            }
            if (i + 1 < topLeftItems.Num())
                TimeGUI::SameLine();
        }

        TimeGUI::PopStyleColor(2);
        TimeGUI::PopStyleVar(2);
    }

    // ── Group 2: Right-Side Transform Vector Icons & Snapping Pill (Top-Right)
    if (wantsOverlays && !modeWantsSplitView && overlayPosRight.x > overlayPosLeft.x + pillLeftWidth + 10.0f)
    {
        dl.AddRectFilled(overlayPosRight, TEVector2(overlayPosRight.x + pillRightWidth, overlayPosRight.y + pillHeight),
                         0xD013161C, 6.0f);
        dl.AddRect(overlayPosRight, TEVector2(overlayPosRight.x + pillRightWidth, overlayPosRight.y + pillHeight),
                   0x90283040, 6.0f, 0, 1.0f);

        TimeGUI::SetCursorScreenPos(TEVector2(overlayPosRight.x + 4.0f, overlayPosRight.y + 3.0f));

        TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameRounding, 4.0f);
        TimeGUI::PushStyleVar(TimeGUIStyleVar_ItemSpacing, TEVector2(3.0f, 0.0f));
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.16f, 0.19f, 0.25f, 0.90f));
        TimeGUI::PushStyleColor(TimeGUICol_Border, TEVector4(0.25f, 0.30f, 0.40f, 0.8f));

        float btnW = 28.0f;
        float btnH = 26.0f;

        // 1. Select Tool (Arrow Icon)
        bool isSelect = (editor->GetGizmoType() == EditorLayer::GizmoType::None);
        if (isSelect)
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.24f, 0.48f, 0.85f, 0.95f));
        if (TimeGUI::Button("##VpToolSelect", TEVector2(btnW, btnH)))
            editor->SetGizmoType(EditorLayer::GizmoType::None);
        TEVector2 bMin1 = TimeGUI::GetItemRectMin();
        TEVector2 bCenter1 = TEVector2(bMin1.x + btnW * 0.5f, bMin1.y + btnH * 0.5f);
        EditorUtils::DrawSelectIcon(dl, bCenter1, 16.0f, 0xFFFFFFFF);
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Select Tool (Q)");
        if (isSelect)
            TimeGUI::PopStyleColor();

        TimeGUI::SameLine();

        // 2. Translate Tool (4-way Arrow Icon)
        bool isTranslate = (editor->GetGizmoType() == EditorLayer::GizmoType::Translate);
        if (isTranslate)
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.24f, 0.48f, 0.85f, 0.95f));
        if (TimeGUI::Button("##VpToolTranslate", TEVector2(btnW, btnH)))
            editor->SetGizmoType(EditorLayer::GizmoType::Translate);
        TEVector2 bMin2 = TimeGUI::GetItemRectMin();
        TEVector2 bCenter2 = TEVector2(bMin2.x + btnW * 0.5f, bMin2.y + btnH * 0.5f);
        EditorUtils::DrawTranslateIcon(dl, bCenter2, 16.0f, 0xFFFFFFFF);
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Move / Translate (W)");
        if (isTranslate)
            TimeGUI::PopStyleColor();

        TimeGUI::SameLine();

        // 3. Rotate Tool (Arc Icon)
        bool isRotate = (editor->GetGizmoType() == EditorLayer::GizmoType::Rotate);
        if (isRotate)
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.24f, 0.48f, 0.85f, 0.95f));
        if (TimeGUI::Button("##VpToolRotate", TEVector2(btnW, btnH)))
            editor->SetGizmoType(EditorLayer::GizmoType::Rotate);
        TEVector2 bMin3 = TimeGUI::GetItemRectMin();
        TEVector2 bCenter3 = TEVector2(bMin3.x + btnW * 0.5f, bMin3.y + btnH * 0.5f);
        EditorUtils::DrawRotateIcon(dl, bCenter3, 16.0f, 0xFFFFFFFF);
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Rotate (E)");
        if (isRotate)
            TimeGUI::PopStyleColor();

        TimeGUI::SameLine();

        // 4. Scale Tool (Diagonal Box Icon)
        bool isScale = (editor->GetGizmoType() == EditorLayer::GizmoType::Scale);
        if (isScale)
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.24f, 0.48f, 0.85f, 0.95f));
        if (TimeGUI::Button("##VpToolScale", TEVector2(btnW, btnH)))
            editor->SetGizmoType(EditorLayer::GizmoType::Scale);
        TEVector2 bMin4 = TimeGUI::GetItemRectMin();
        TEVector2 bCenter4 = TEVector2(bMin4.x + btnW * 0.5f, bMin4.y + btnH * 0.5f);
        EditorUtils::DrawScaleIcon(dl, bCenter4, 16.0f, 0xFFFFFFFF);
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Scale (R)");
        if (isScale)
            TimeGUI::PopStyleColor();

        TimeGUI::SameLine(0, 6);

        // 5. Snapping Pill Button with Right-Click / Left-Click 3x4 Grid Selection
        TEString snapLabel = (s_CurrentSnap <= 0.0f) ? "No Snap" : (TEString::FromFloat(s_CurrentSnap, 1));
        if (s_CurrentSnap == 1.0f || s_CurrentSnap == 2.0f || s_CurrentSnap == 5.0f || s_CurrentSnap == 10.0f ||
            s_CurrentSnap == 20.0f || s_CurrentSnap == 25.0f || s_CurrentSnap == 50.0f || s_CurrentSnap == 100.0f)
        {
            snapLabel = TEString::FromInt((int)s_CurrentSnap);
        }

        TEString btnSnapText = " " + snapLabel + "px ##VpSnapBtn";
        if (TimeGUI::Button(btnSnapText, TEVector2(72.0f, btnH)))
        {
            TimeGUI::OpenPopup("SnappingGridPopup");
        }
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Grid Snapping (Click / Right-Click to Change)");

        if (TimeGUI::BeginPopupContextItem("SnappingGridPopup"))
        {
            TimeGUI::Spacing();
            TimeGUI::TextColored(TEVector4(0.35f, 0.70f, 1.0f, 1.0f), "Grid Snap Increments");
            TimeGUI::Separator();
            TimeGUI::Spacing();

            const float snapValues[12] = {0.0f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 25.0f, 50.0f, 100.0f};
            const char *snapLabels[12] = {"No Snap", "0.1", "0.2", "0.5", "1.0", "2.0",
                                          "5.0",     "10",  "20",  "25",  "50",  "100"};

            for (int r = 0; r < 4; ++r)
            {
                for (int c = 0; c < 3; ++c)
                {
                    int idx = r * 3 + c;
                    bool active = (s_CurrentSnap == snapValues[idx]);
                    if (active)
                        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.24f, 0.48f, 0.85f, 0.95f));

                    if (TimeGUI::Button(snapLabels[idx], TEVector2(74.0f, 32.0f)))
                    {
                        s_CurrentSnap = snapValues[idx];
                        TimeGUI::CloseCurrentPopup();
                    }

                    if (active)
                        TimeGUI::PopStyleColor();

                    if (c < 2)
                        TimeGUI::SameLine(0, 6);
                }
                TimeGUI::Spacing();
            }

            TimeGUI::EndPopup();
        }

        TimeGUI::PopStyleColor(2);
        TimeGUI::PopStyleVar(2);
    }

    // Draw active ViewportContextMenu Layer
    static ViewportContextMenu s_ContextMenu;
    s_ContextMenu.OnTimeGUIRender(editor.get());

    // ── Embedded Scene Script Side-by-Side Split View Overlay ─────────────────
    if (m_ScriptSplitViewOpen && activeScene && !modeWantsSplitView)
    {
        float splitWidth = vpSize.x * 0.45f;
        if (splitWidth < 300.0f)
            splitWidth = 300.0f;
        if (splitWidth > vpSize.x - 100.0f)
            splitWidth = vpSize.x - 100.0f;

        TEVector2 splitPos = TEVector2(vpMin.x + vpSize.x - splitWidth, vpMin.y);
        TEVector2 splitSize = TEVector2(splitWidth, vpSize.y);

        TimeGUI::SetNextWindowPos(splitPos);
        TimeGUI::SetNextWindowSize(splitSize);

        TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowRounding, 0.0f);
        TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowBorderSize, 1.0f);
        TimeGUI::PushStyleColor(TimeGUICol_WindowBg, TEVector4(0.11f, 0.12f, 0.16f, 1.0f));
        TimeGUI::PushStyleColor(TimeGUICol_Border, TEVector4(0.24f, 0.48f, 0.85f, 0.85f));

        if (TimeGUI::Begin("##SceneScriptSplitView", &m_ScriptSplitViewOpen,
                           TimeGUIWindowFlags_NoMove | TimeGUIWindowFlags_NoResize | TimeGUIWindowFlags_NoCollapse))
        {
            // Header bar (titlebar 'x' is the single close button wired directly to m_ScriptSplitViewOpen)
            TimeGUI::TextColored(TEVector4(0.35f, 0.70f, 1.0f, 1.0f), "Embedded Scene Script: %s%s",
                                 activeScene->GetName().c_str(), m_ScriptDirty ? " *" : "");
            TimeGUI::Separator();

            TERef<Scene> lastScene = m_LastScriptScene.Lock();
            if (!m_ScriptSourceInitialized || lastScene != activeScene)
            {
                TEString scriptSource = activeScene->GetEmbeddedScriptSource();
                if (scriptSource.IsEmpty())
                {
                    scriptSource = "// Embedded Scene Script: " + activeScene->GetName() +
                                   "\n"
                                   "on_ready() {\n"
                                   "    Log(\"Scene ready!\");\n"
                                   "}\n\n"
                                   "on_update(float dt) {\n"
                                   "}\n";
                }
                m_SceneScriptEditor.SetText(scriptSource);
                m_ScriptDirty = false;
                m_ScriptStatusMessage.Clear();
                m_ScriptSourceInitialized = true;
                m_LastScriptScene = activeScene;
            }

            TEVector2 avail = TimeGUI::GetContentRegionAvail();
            avail.y -= 36.0f; // Reserve space for action bar

            if (TimeGUI::BeginChild("##SceneScriptSourceHost", avail))
            {
                TEString beforeText = m_SceneScriptEditor.GetText();
                m_SceneScriptEditor.DrawSelf();
                if (m_SceneScriptEditor.GetText() != beforeText)
                {
                    m_ScriptDirty = true;
                }
            }
            TimeGUI::EndChild();

            if (TimeGUI::Button("Save Script to Scene", TEVector2(165.0f, 26.0f)))
            {
                TEString currentSource = m_SceneScriptEditor.GetText();
                auto diagnostics = TScriptAutoComplete::ValidateTScript(currentSource);
                m_SceneScriptEditor.SetDiagnostics(diagnostics);

                activeScene->SetEmbeddedScriptSource(currentSource);
                activeScene->MarkDirty(true);
                m_ScriptDirty = false;

                if (diagnostics.IsEmpty())
                {
                    m_ScriptStatusMessage = "Saved (0 issues)";
                    m_ScriptStatusColor = TEVector4(0.35f, 0.85f, 0.45f, 1.0f);
                }
                else
                {
                    m_ScriptStatusMessage =
                        "Saved with " + TEString::FromInt(static_cast<int>(diagnostics.Num())) + " diagnostic(s)";
                    m_ScriptStatusColor = TEVector4(0.95f, 0.72f, 0.25f, 1.0f);
                }
                TE_CORE_INFO("[SceneScript] Embedded scene script saved into scene asset.");
            }

            if (!m_ScriptStatusMessage.IsEmpty())
            {
                TimeGUI::SameLine();
                TimeGUI::TextColored(m_ScriptStatusColor, "%s", m_ScriptStatusMessage.c_str());
            }
        }
        TimeGUI::End();

        TimeGUI::PopStyleColor(2);
        TimeGUI::PopStyleVar(2);
    }
    else if (modeWantsSplitView && vpSize.x > 100.0f && vpSize.y > 1.0f)
    {
        activeMode->OnViewportSplitViewRender(editor.get(), vpMin, vpSize);
    }

    // ── Delegate Viewport Overlays & Client UI to active IViewportClient ───
    if (vpSize.x > 0.0f && vpSize.y > 0.0f)
    {
        if (viewportClient)
        {
            viewportClient->OnRenderViewportOverlays(dl, InputRouter::Get().GetActiveSurface());
        }
        else if (editor->GetSceneState() == EditorLayer::SceneState::Play)
        {
            TimeGUI::SetCursorScreenPos(vpMin);
            UIWidget::DrawViewportWidgets();
        }
    }

    TimeGUI::End();
}

bool ViewportPanel::CaptureViewportToPNG(TERef<EditorLayer> editor, const TEString &outputPath) const
{
    if (!editor || outputPath.IsEmpty())
        return false;

    auto fb = editor->GetFramebuffer();
    if (!fb)
        return false;

    const auto &spec = fb->GetSpecification();
    if (spec.Width == 0 || spec.Height == 0)
        return false;

    TEArray<uint8> pixels;
    if (!fb->ReadPixels(0, pixels))
        return false;

    const int w = static_cast<int>(spec.Width);
    const int h = static_cast<int>(spec.Height);
    if (RendererContext::GetAPI() == GraphicsAPI::OpenGL || RendererContext::GetAPI() == GraphicsAPI::OpenGLES)
    {
        const size_t rowBytes = static_cast<size_t>(w) * 4;
        TEArray<uint8> tmpRow;
        tmpRow.Resize(rowBytes);
        for (int y = 0; y < h / 2; ++y)
        {
            const size_t topOff = static_cast<size_t>(y) * rowBytes;
            const size_t botOff = static_cast<size_t>(h - 1 - y) * rowBytes;
            memcpy(tmpRow.Data(), pixels.Data() + topOff, rowBytes);
            memcpy(pixels.Data() + topOff, pixels.Data() + botOff, rowBytes);
            memcpy(pixels.Data() + botOff, tmpRow.Data(), rowBytes);
        }
    }

    if (AssetManager::ExportImagePNG(outputPath, w, h, 4, pixels.Data()))
    {
        TE_CORE_INFO("[ViewportPanel] Captured viewport framebuffer to: {0} ({1}x{2})", outputPath.c_str(), w, h);
        return true;
    }

    TE_CORE_ERROR("[ViewportPanel] Failed to export viewport capture to: {0}", outputPath.c_str());
    return false;
}

bool ViewportPanel::OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor)
{
    if (!editor || !editor->IsViewportFocused())
        return false;

    if (shortcutId == "Editor_DeleteSelected")
    {
        if (!editor->GetSelectedEntities().IsEmpty())
        {
            editor->TriggerDeleteSelectedEntities();
            return true;
        }
        return false;
    }
    if (shortcutId == "Editor_Copy")
    {
        editor->CopySelectedEntities();
        return true;
    }
    if (shortcutId == "Editor_Paste")
    {
        editor->PasteSelectedEntities();
        return true;
    }
    if (shortcutId == "Editor_Duplicate")
    {
        editor->DuplicateSelectedEntities();
        return true;
    }
    if (shortcutId == "Editor_ClearSelection")
    {
        editor->ClearSelection();
        return true;
    }
    if (shortcutId == "Editor_GizmoNone")
    {
        editor->SetGizmoType(EditorLayer::GizmoType::None);
        return true;
    }
    if (shortcutId == "Editor_GizmoTranslate")
    {
        editor->SetGizmoType(EditorLayer::GizmoType::Translate);
        return true;
    }
    if (shortcutId == "Editor_GizmoRotate")
    {
        editor->SetGizmoType(EditorLayer::GizmoType::Rotate);
        return true;
    }
    if (shortcutId == "Editor_GizmoScale")
    {
        editor->SetGizmoType(EditorLayer::GizmoType::Scale);
        return true;
    }

    return false;
}

TE_REGISTER_EDITOR_PANEL(ViewportPanel);

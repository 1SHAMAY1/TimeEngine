#include "PreRequisites.h"
#include "Editor/Panels/ViewportPanel.hpp"
#include "Log.h"
#include "Scene.hpp"
#include "TransformComponent.hpp"
#include "EditorUtils.hpp"
#include "ViewportContextMenu.hpp"
#include "GameplayUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Layers/ProfilingLayer.hpp"
#include "Framebuffer.hpp"
#include "RendererAPI.hpp"
#include "TimeGUI.hpp"
#include "Input.hpp"
#include "InputRouting.hpp"
#include "StickyNoteComponent.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/History/EditorUndoActions.hpp"
#include "Editor/DragDrop/DragDropTypes.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "TScriptAutoComplete.hpp"
#include "TScriptInterpreter.hpp"
#include "ComponentRegistry.hpp"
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
    const UIWindowFlags vpFlags = UIWindowFlags::NoCollapse | UIWindowFlags::NoClose | UIWindowFlags::NoResize;
    TimeGUI::SetDockWindowFlags("Viewport", vpFlags);
    WindowConfig vpCfg;
    vpCfg.Collapsible = false;
    vpCfg.PassthroughBackground = true;
    vpCfg.Flags = vpFlags;

    if (!TimeGUI::BeginWindow(windowTitle, vpCfg))
        return;

    editor->SetViewportFocused(TimeGUI::IsWindowFocused());
    editor->SetViewportHovered(TimeGUI::IsWindowHovered());

    TEVector2 viewportPanelSize = TimeGUI::GetAvailableRegion();

    auto fb = editor->GetFramebuffer();
    bool hasValidTexture = false;
    if (viewportPanelSize.x > 0.0f && viewportPanelSize.y > 0.0f)
        editor->SetPendingViewportSize(viewportPanelSize);

    if (fb)
    {
        uintptr_t textureID = fb->GetColorAttachmentRendererID();
        if (textureID != 0 && viewportPanelSize.x > 0.0f && viewportPanelSize.y > 0.0f)
        {
            bool flipY =
                (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
            TEVector2 uv0 = flipY ? TEVector2(0, 1) : TEVector2(0, 0);
            TEVector2 uv1 = flipY ? TEVector2(1, 0) : TEVector2(1, 1);
            TimeGUI::Image(static_cast<TimeGUITextureID>(textureID),
                           TEVector2(viewportPanelSize.x, viewportPanelSize.y), uv0, uv1);
            EditorDragDropSystem::ExecuteTarget(DragDropTargetContext::Viewport, nullptr, editor);
            hasValidTexture = true;
        }
    }

    if (!hasValidTexture && viewportPanelSize.x > 0.0f && viewportPanelSize.y > 0.0f)
        TimeGUI::Spacer(viewportPanelSize);

    // Viewport Screen Bounds & Infinite 2D Grid
    const TEVector4 vpRect = TimeGUI::GetItemRect();
    const TEVector2 vpMin(vpRect.x, vpRect.y);
    const TEVector2 vpSize(vpRect.z, vpRect.w);
    TimeGUIDrawList dl = TimeGUI::GetDrawList();

    editor->SetViewportPos(vpMin);

    const ViewportClientDesc *viewportClient = EditorWorld::GetActiveViewportClient();
    const bool wantsGrid = viewportClient ? viewportClient->WantsEditorGrid : true;
    const bool wantsGizmos = viewportClient ? viewportClient->WantsEditorGizmos : true;
    const bool wantsOverlays = viewportClient ? viewportClient->WantsEditorOverlays : true;
    const bool isGameplayViewport = viewportClient ? viewportClient->IsGameplayViewport : false;

    // Publish InputSurface bounds to InputRouting
    InputSurface surface;
    surface.Min = vpMin;
    surface.Size = vpSize;
    surface.IsHovered = editor->IsViewportHovered();
    surface.IsFocused = editor->IsViewportFocused();
    surface.IsGameplayActive = isGameplayViewport;
    InputRouting::SetActiveSurface(surface);
    surface = InputRouting::GetActiveSurface();

    if (viewportClient && viewportClient->OnViewportClickFn && editor->IsViewportHovered() &&
        TimeGUI::IsCurrentWindowInputAllowed() && !TimeGUI::IsAnyModalOrPopupOpen() && TimeGUI::IsMouseClicked(0) &&
        !TimeGUI::IsAnyItemHovered())
    {
        viewportClient->OnViewportClickFn(surface);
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
            dl.AddRectFilled(vpMin, vpMin + vpSize, TEColor(0.0f, 0.0f, 0.0f, 1.0f));
        }

        if (wantsOverlays)
        {
            if (EditorModeComponent *activeMode = EditorWorld::GetActiveMode();
                activeMode && activeMode->OnViewportOverlayFn)
            {
                activeMode->OnViewportOverlayFn(editor.get(), vpMin, vpSize);
            }
        }
    }

    bool isGizmoHovered = false;
    const bool isTilemapPainterActive =
        (EditorWorld::GetActiveMode() && EditorWorld::GetActiveMode()->Name == "Tilemap Painter");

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
                    static EntityID s_DragEntityId = NullEntity;
                    static TETransform s_DragStartTransform;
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

                    if (editor->IsViewportHovered() && TimeGUI::IsCurrentWindowInputAllowed() &&
                        !TimeGUI::IsAnyModalOrPopupOpen() && TimeGUI::IsMouseClicked(0) && isGizmoHovered &&
                        !TimeGUI::IsAnyItemHovered())
                    {
                        s_IsGizmoDragging = true;
                        s_DragEntityId = primaryEntity.GetID();
                        s_DragStartTransform = tc->Transform;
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
                                TEMatrix4 pMat = GameplayUtils::ResolveWorldTransform(em, Entity(tc->Parent, &em));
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

                            bool snapEnabled = (s_CurrentSnap > 0.0f) || Input::IsKeyPressed(Key::LeftControl) ||
                                               Input::IsKeyPressed(Key::RightControl);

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
                                EditorUtils::DrawDottedLine(dl, startScreen, screenPos, TEColor::White(),
                                                            TEColor::Black(), 5.0f, 2.0f);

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

                                EditorUtils::DrawDottedLine(dl, s_DragStartMouse, mousePos, TEColor::White(),
                                                            TEColor::Black(), 4.0f, 2.0f);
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
                            if (activeScene && s_DragEntityId != NullEntity && em.IsValid(s_DragEntityId) &&
                                editor->GetSceneState() == EditorLayer::SceneState::Edit)
                            {
                                if (auto *endTc = em.GetComponent<TransformComponent>(s_DragEntityId))
                                {
                                    const TETransform &endT = endTc->Transform;
                                    const bool changed = (endT.Position.x != s_DragStartTransform.Position.x ||
                                                          endT.Position.y != s_DragStartTransform.Position.y ||
                                                          endT.Position.z != s_DragStartTransform.Position.z ||
                                                          endT.Rotation.Roll != s_DragStartTransform.Rotation.Roll ||
                                                          endT.Scale.Scale.x != s_DragStartTransform.Scale.Scale.x ||
                                                          endT.Scale.Scale.y != s_DragStartTransform.Scale.Scale.y);
                                    if (changed)
                                    {
                                        auto &undo = EditorWorld::GetUndoHistory();
                                        undo.BreakMergeChain();
                                        undo.PushExecuted(EditorUndoActions::MakeEntityTransform(
                                            s_DragEntityId, activeScene, s_DragStartTransform, endT));
                                        undo.BreakMergeChain();
                                    }
                                }
                            }
                            s_DragEntityId = NullEntity;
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

    // ── Render Sticky Notes in Viewport (Archetype-Filtered Query: O(stickyNotes), 0 work when none exist) ──
    if (activeScene)
    {
        auto &em = activeScene->GetEntityManager();
        ComponentQuery<StickyNoteComponent, TransformComponent> noteQuery(em);
        noteQuery.ForEach(
            [&](EntityID id, StickyNoteComponent &noteRef, TransformComponent &tcRef)
            {
                Entity entity(id, &em);
                StickyNoteComponent *note = &noteRef;
                TransformComponent *tc = &tcRef;

                TEVector2 worldPos(tc->Transform.Position.x, tc->Transform.Position.y);
                TEVector2 noteScreenPos = vpMin + GameplayUtils::WorldToViewportPixel(
                                                      worldPos, vpSize, TEVector2(camPos.x, camPos.y), camZoom);

                TEColor headerColor = TEColor::FromRGBA8(66, 165, 245, 255);
                TEColor bodyColor = TEColor::FromRGBA8(30, 41, 59, 238);

                switch (note->ColorTheme)
                {
                case EStickyNoteColor::Yellow:
                    headerColor = TEColor::FromRGBA8(249, 168, 37, 255);
                    bodyColor = TEColor::FromRGBA8(51, 42, 21, 238);
                    break;
                case EStickyNoteColor::Green:
                    headerColor = TEColor::FromRGBA8(67, 160, 71, 255);
                    bodyColor = TEColor::FromRGBA8(20, 46, 27, 238);
                    break;
                case EStickyNoteColor::Pink:
                    headerColor = TEColor::FromRGBA8(233, 30, 99, 255);
                    bodyColor = TEColor::FromRGBA8(56, 20, 36, 238);
                    break;
                case EStickyNoteColor::Dark:
                    headerColor = TEColor::FromRGBA8(71, 85, 105, 255);
                    bodyColor = TEColor::FromRGBA8(30, 41, 59, 238);
                    break;
                case EStickyNoteColor::Custom:
                    headerColor = TEColor(note->CustomColor.r, note->CustomColor.g, note->CustomColor.b, 1.0f);
                    bodyColor = TEColor(note->CustomColor.r * 0.33f, note->CustomColor.g * 0.33f,
                                        note->CustomColor.b * 0.33f, 0.93f);
                    break;
                case EStickyNoteColor::Blue:
                default:
                    headerColor = TEColor::FromRGBA8(30, 136, 229, 255);
                    bodyColor = TEColor::FromRGBA8(16, 42, 67, 238);
                    break;
                }

                float noteW = note->IsCollapsed ? 140.0f : ((note->Size.x >= 60.0f) ? note->Size.x : 220.0f);
                float noteH = note->IsCollapsed ? 26.0f : ((note->Size.y >= 40.0f) ? note->Size.y : 130.0f);

                bool isSelected = editor->GetSelectedEntities().find(entity) != editor->GetSelectedEntities().end();

                // Draw note card background & header
                dl.AddRectFilled(noteScreenPos, noteScreenPos + TEVector2(noteW, noteH), bodyColor, 6.0f);
                dl.AddRectFilled(noteScreenPos, noteScreenPos + TEVector2(noteW, 24.0f), headerColor, 6.0f);
                dl.AddRect(noteScreenPos, noteScreenPos + TEVector2(noteW, noteH),
                           isSelected ? TEColor::White() : headerColor, 6.0f, isSelected ? 2.0f : 1.5f);

                // Note title
                dl.AddText(noteScreenPos + TEVector2(8.0f, 4.0f), note->Title, TEColor::White());

                // Note body text (if expanded) with boundary text wrapping
                if (!note->IsCollapsed && !note->Content.IsEmpty())
                {
                    dl.PushClipRect(noteScreenPos + TEVector2(6.0f, 26.0f),
                                    noteScreenPos + TEVector2(noteW - 6.0f, noteH - 6.0f));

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
                                dl.AddText(TEVector2(noteScreenPos.x + 8.0f, currentY), currentLine,
                                           TEColor::FromRGBA8(226, 232, 240, 255));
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
                            dl.AddText(TEVector2(noteScreenPos.x + 8.0f, currentY), currentLine,
                                       TEColor::FromRGBA8(226, 232, 240, 255));
                            currentY += lineHeight;
                        }
                    }

                    dl.PopClipRect();

                    // Interactive resize grip in bottom-right corner when selected
                    if (isSelected)
                    {
                        TEVector2 br = noteScreenPos + TEVector2(noteW, noteH);
                        const TEColor gripCol = TEColor::FromRGBA8(204, 204, 204, 255);
                        dl.AddLine(TEVector2(br.x - 10.0f, br.y - 2.0f), TEVector2(br.x - 2.0f, br.y - 10.0f), gripCol,
                                   1.5f);
                        dl.AddLine(TEVector2(br.x - 6.0f, br.y - 2.0f), TEVector2(br.x - 2.0f, br.y - 6.0f), gripCol,
                                   1.5f);

                        TEVector2 mPos = TimeGUI::GetMousePos();
                        bool isOverGrip =
                            (mPos.x >= br.x - 12.0f && mPos.x <= br.x && mPos.y >= br.y - 12.0f && mPos.y <= br.y);
                        static EntityID s_ResizingNoteID = 0;

                        if (editor->IsViewportHovered() && TimeGUI::IsCurrentWindowInputAllowed() &&
                            !TimeGUI::IsAnyModalOrPopupOpen() && isOverGrip && TimeGUI::IsMouseClicked(0))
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
            });
    }

    EditorModeComponent *activeMode = EditorWorld::GetActiveMode();
    const bool modeWantsSplitView = (activeMode && activeMode->WantsViewportSplitView());
    const float leftInset = (activeMode && vpSize.x > 100.0f) ? activeMode->GetViewportLeftInset(vpSize.x) : 0.0f;

    TEVector2 mousePos = TimeGUI::GetMousePos();
    TEVector2 overlayPosLeft = TEVector2(vpMin.x + leftInset + 12.0f, vpMin.y + 12.0f);

    // Dynamically collect top-left viewport overlay commands from pure-ECS EditorWorld (reusing scratch buffers)
    struct VPPlacedItem
    {
        EditorCommandComponent *Cmd = nullptr;
        EditorPlacementComponent *Place = nullptr;
    };
    auto collectVPSlot = [](EEditorSlot slot, TEArray<VPPlacedItem> &out)
    {
        out.Clear();
        bool sorted = true;
        int32_t lastPrio = -2147483647;
        for (auto &cmd : EditorWorld::GetCommands())
        {
            if (cmd.IsVisibleFn && !cmd.IsVisibleFn())
                continue;
            for (size_t p = 0; p < cmd.Placements.Num(); ++p)
            {
                if (cmd.Placements[p].Slot == slot)
                {
                    const int32_t prio = cmd.Placements[p].Priority;
                    if (prio < lastPrio)
                        sorted = false;
                    lastPrio = prio;
                    out.Add({&cmd, &cmd.Placements[p]});
                }
            }
        }
        if (!sorted && out.Num() > 1u)
        {
            out.StableSortBy([](const VPPlacedItem &a, const VPPlacedItem &b)
                             { return a.Place->Priority < b.Place->Priority; });
        }
    };
    static TEArray<VPPlacedItem> s_TopLeftItems;
    collectVPSlot(EEditorSlot::ViewportTL, s_TopLeftItems);
    const TEArray<VPPlacedItem> &topLeftItems = s_TopLeftItems;

    float pillLeftWidth = 12.0f; // Left + right inner padding
    for (const auto &entry : topLeftItems)
    {
        const float itemW =
            entry.Place->Width > 0.0f
                ? entry.Place->Width
                : (entry.Cmd->Label.IsEmpty() ? 28.0f : (TimeGUI::CalcTextSize(entry.Cmd->Label.c_str()).x + 20.0f));
        pillLeftWidth += itemW + 4.0f;
    }
    if (pillLeftWidth < 40.0f)
        pillLeftWidth = 40.0f;

    float pillHeight = 34.0f;
    bool isOverLeftPill = (mousePos.x >= overlayPosLeft.x && mousePos.x <= overlayPosLeft.x + pillLeftWidth &&
                           mousePos.y >= overlayPosLeft.y && mousePos.y <= overlayPosLeft.y + pillHeight);

    static TEArray<VPPlacedItem> s_TopRightItems;
    collectVPSlot(EEditorSlot::ViewportTR, s_TopRightItems);
    const TEArray<VPPlacedItem> &topRightItems = s_TopRightItems;

    float pillRightWidth = 12.0f;
    for (size_t i = 0; i < topRightItems.Num(); ++i)
    {
        const auto &entry = topRightItems[i];
        const float itemW =
            entry.Place->Width > 0.0f
                ? entry.Place->Width
                : (entry.Cmd->Label.IsEmpty() ? 28.0f : (TimeGUI::CalcTextSize(entry.Cmd->Label.c_str()).x + 20.0f));
        pillRightWidth += itemW + (i + 1u < topRightItems.Num() ? 3.0f : 0.0f);
    }
    if (pillRightWidth < 40.0f)
        pillRightWidth = 40.0f;

    TEVector2 overlayPosRight = TEVector2(vpMin.x + vpSize.x - pillRightWidth - 12.0f, vpMin.y + 12.0f);
    bool isOverRightPill = !modeWantsSplitView && !topRightItems.IsEmpty() &&
                           (mousePos.x >= overlayPosRight.x && mousePos.x <= overlayPosRight.x + pillRightWidth &&
                            mousePos.y >= overlayPosRight.y && mousePos.y <= overlayPosRight.y + pillHeight);

    bool isOverOverlayUI = isOverLeftPill || isOverRightPill;

    // ── Left-Click Entity Selection Raycast ───────────────────────────────────
    if (wantsGizmos && !isTilemapPainterActive && editor->IsViewportHovered() &&
        TimeGUI::IsCurrentWindowInputAllowed() && !TimeGUI::IsAnyModalOrPopupOpen() && !editor->IsGizmoDragging() &&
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
                bool control = Input::IsKeyPressed(Key::LeftControl) || Input::IsKeyPressed(Key::RightControl);
                editor->SelectEntity(hitEntity, false, control);
            }
            else
            {
                editor->ClearSelection();
            }
        }
    }

    // ── Right-Click to Spawn ViewportContextMenu Layer ────────────────────────
    if (wantsOverlays && editor->IsViewportHovered() && TimeGUI::IsCurrentWindowInputAllowed() &&
        !TimeGUI::IsAnyModalOrPopupOpen() && !isOverOverlayUI && TimeGUI::IsMouseClicked(1))
    {
        if (mousePos.x >= vpMin.x && mousePos.x <= vpMin.x + vpSize.x && mousePos.y >= vpMin.y &&
            mousePos.y <= vpMin.y + vpSize.y)
        {
            ViewportContextMenu::OpenAt(mousePos, editor->GetHoveredEntity());
        }
    }

    const UITheme vpTheme = TimeGUI::GetTheme();
    const TEColor pillBg(vpTheme.PanelBg.r, vpTheme.PanelBg.g, vpTheme.PanelBg.b, 0.88f);
    const TEColor pillBorder(vpTheme.Border.r, vpTheme.Border.g, vpTheme.Border.b, 0.72f);

    // Group 1: Top-Left Overlay Pill (Driven cleanly by pure-ECS EditorWorld)
    if (wantsOverlays && !topLeftItems.IsEmpty())
    {
        dl.AddRectFilled(overlayPosLeft, TEVector2(overlayPosLeft.x + pillLeftWidth, overlayPosLeft.y + pillHeight),
                         pillBg, 6.0f);
        dl.AddRect(overlayPosLeft, TEVector2(overlayPosLeft.x + pillLeftWidth, overlayPosLeft.y + pillHeight),
                   pillBorder, 6.0f, 1.0f);

        TimeGUI::BeginOverlay(TEVector2(overlayPosLeft.x + 6.0f, overlayPosLeft.y + 4.0f), pillLeftWidth - 12.0f, 4.0f,
                              true);
        for (size_t i = 0; i < topLeftItems.Num(); ++i)
        {
            const auto &entry = topLeftItems[i];
            if (entry.Place->CustomDrawFn)
                entry.Place->CustomDrawFn();
            else if (TimeGUI::Button(entry.Cmd->Label + "##vp_" + entry.Cmd->ID) && entry.Cmd->ExecuteFn)
                entry.Cmd->ExecuteFn();
        }
        TimeGUI::EndOverlay();
    }

    // Group 2: Top-Right Overlay Pill (Driven dynamically by pure-ECS EditorWorld EEditorSlot::ViewportTR)
    if (wantsOverlays && !modeWantsSplitView && !topRightItems.IsEmpty() &&
        overlayPosRight.x > overlayPosLeft.x + pillLeftWidth + 10.0f)
    {
        dl.AddRectFilled(overlayPosRight, TEVector2(overlayPosRight.x + pillRightWidth, overlayPosRight.y + pillHeight),
                         pillBg, 6.0f);
        dl.AddRect(overlayPosRight, TEVector2(overlayPosRight.x + pillRightWidth, overlayPosRight.y + pillHeight),
                   pillBorder, 6.0f, 1.0f);

        TimeGUI::BeginOverlay(TEVector2(overlayPosRight.x + 6.0f, overlayPosRight.y + 4.0f), pillRightWidth - 12.0f,
                              3.0f, true);
        for (size_t i = 0; i < topRightItems.Num(); ++i)
        {
            const auto &entry = topRightItems[i];
            if (entry.Place->CustomDrawFn)
                entry.Place->CustomDrawFn();
            else if (TimeGUI::Button(entry.Cmd->Label + "##vptr_" + entry.Cmd->ID) && entry.Cmd->ExecuteFn)
                entry.Cmd->ExecuteFn();
        }
        TimeGUI::EndOverlay();

        if (TimeGUI::BeginPopup("SnappingGridPopup"))
        {
            TimeGUI::Text("Grid Snap Increments");
            TimeGUI::Separator();

            const float snapValues[12] = {0.0f, 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 25.0f, 50.0f, 100.0f};
            const char *snapLabels[12] = {"No Snap", "0.1", "0.2", "0.5", "1.0", "2.0",
                                          "5.0",     "10",  "20",  "25",  "50",  "100"};

            for (int r = 0; r < 4; ++r)
            {
                TimeGUI::BeginRow(6.0f);
                for (int c = 0; c < 3; ++c)
                {
                    int idx = r * 3 + c;
                    if (TimeGUI::Button(snapLabels[idx], TEVector2(74.0f, 32.0f)))
                    {
                        s_CurrentSnap = snapValues[idx];
                        TimeGUI::CloseCurrentPopup();
                    }
                }
                TimeGUI::EndRow();
            }

            TimeGUI::EndPopup();
        }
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

        if (TimeGUI::BeginWindow("##SceneScriptSplitView", &m_ScriptSplitViewOpen, false, splitPos, splitSize))
        {
            TimeGUI::Text("Embedded Scene Script: " + activeScene->GetName() + (m_ScriptDirty ? " *" : ""));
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
                m_SceneScriptEditor.SetCompletionProvider(
                    [](const TEString &prefix, const TEString &linePrefix,
                       const TEString &fullSource) -> TEArray<CodeCompletionItem>
                    { return TScriptAutoComplete::GetCodeCompletions(prefix, linePrefix, fullSource); });
                m_SceneScriptEditor.OnValidateRequested = [this](const TEString &src)
                {
                    auto diags = TScriptAutoComplete::ValidateTScript(src);
                    m_SceneScriptEditor.SetDiagnostics(diags);
                };
                const TEString sceneDebugId = "Scene:" + activeScene->GetName();
                m_SceneScriptEditor.OnBreakpointToggled = [this, sceneDebugId](int line, bool enabled)
                {
                    TScriptInterpreter::SetGlobalBreakpoint(sceneDebugId, line, enabled);
                    m_ScriptStatusMessage =
                        TEString(enabled ? "Breakpoint set at line " : "Breakpoint cleared at line ") +
                        TEString::FromInt(line);
                    m_ScriptStatusColor = TEVector4(0.45f, 0.72f, 0.98f, 1.0f);
                };
                m_SceneScriptEditor.OnLineClicked = [this](int line)
                {
                    const auto &diags = m_SceneScriptEditor.GetDiagnostics();
                    for (size_t i = 0; i < diags.Num(); ++i)
                    {
                        if (diags[i].Line == line)
                        {
                            m_ScriptStatusMessage = "Line " + TEString::FromInt(line) + ": " + diags[i].Message;
                            m_ScriptStatusColor = diags[i].IsWarning ? TEVector4(0.95f, 0.72f, 0.25f, 1.0f)
                                                                     : TEVector4(0.95f, 0.35f, 0.35f, 1.0f);
                            return;
                        }
                    }
                };
                m_SceneScriptEditor.SetText(scriptSource);
                m_ScriptDirty = false;
                m_ScriptStatusMessage.Clear();
                m_ScriptSourceInitialized = true;
                m_LastScriptScene = activeScene;
            }

            {
                TEArray<CodeCompletionItem> sceneExtras;
                EntityManager &sem = activeScene->GetEntityManager();
                sem.ForEachAliveEntity(
                    [&](EntityID eid)
                    {
                        if (TagComponent *tc = sem.GetComponent<TagComponent>(eid); tc && !tc->Tag.IsEmpty())
                        {
                            CodeCompletionItem item;
                            item.Label = tc->Tag;
                            item.InsertText = "\"" + tc->Tag + "\"";
                            item.Detail = "Scene Entity";
                            item.Kind = ECodeCompletionKind::Global;
                            sceneExtras.Add(item);
                        }
                    });
                const TEMap<TEString, ComponentMetadata> &allComps = ComponentRegistry::Get().GetComponents();
                for (const auto &[compName, meta] : allComps)
                {
                    CodeCompletionItem item;
                    item.Label = meta.ClassName.IsEmpty() ? compName : meta.ClassName;
                    item.InsertText = item.Label;
                    item.Detail = "ECS Component";
                    item.Kind = ECodeCompletionKind::Type;
                    sceneExtras.Add(item);
                }
                m_SceneScriptEditor.SetExtraCompletions(sceneExtras);
            }

            TEVector2 avail = TimeGUI::GetAvailableRegion();
            avail.y -= 36.0f;

            if (TimeGUI::BeginPanel("##SceneScriptSourceHost", avail))
            {
                TEString beforeText = m_SceneScriptEditor.GetText();
                m_SceneScriptEditor.DrawSelf();
                if (m_SceneScriptEditor.GetText() != beforeText)
                    m_ScriptDirty = true;
                TimeGUI::EndPanel();
            }

            TimeGUI::BeginRow(6.0f);
            if (EditorUtils::SuccessIconButton("Save Script to Scene", "UI/SaveIcon", TEVector2(175.0f, 26.0f)))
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
                TimeGUI::TextColored(
                    TEColor(m_ScriptStatusColor.x, m_ScriptStatusColor.y, m_ScriptStatusColor.z, m_ScriptStatusColor.w),
                    m_ScriptStatusMessage);
            }
            TimeGUI::EndRow();

            TimeGUI::EndWindow();
        }
    }
    else if (modeWantsSplitView && vpSize.x > 100.0f && vpSize.y > 1.0f)
    {
        if (activeMode->OnViewportSplitViewFn)
            activeMode->OnViewportSplitViewFn(editor.get(), vpMin, vpSize);
    }

    // Delegate Viewport Overlays & Client UI to active ViewportClientDesc
    if (vpSize.x > 0.0f && vpSize.y > 0.0f)
    {
        if (viewportClient && viewportClient->OnOverlayFn)
        {
            viewportClient->OnOverlayFn(dl, InputRouting::GetActiveSurface());
        }
    }

    TimeGUI::EndWindow();
}

bool ViewportPanel::ReadViewportPixels(TERef<EditorLayer> editor, TEArray<uint8> &outRGBA, uint32_t &outWidth,
                                       uint32_t &outHeight)
{
    outWidth = 0u;
    outHeight = 0u;
    if (!editor)
        return false;

    auto fb = editor->GetFramebuffer();
    if (!fb)
        return false;

    const auto &spec = fb->GetSpecification();
    if (spec.Width == 0 || spec.Height == 0)
        return false;

    if (!fb->ReadPixels(0, outRGBA))
        return false;

    const int w = static_cast<int>(spec.Width);
    const int h = static_cast<int>(spec.Height);
    if (RendererContext::GetAPI() == GraphicsAPI::OpenGL || RendererContext::GetAPI() == GraphicsAPI::OpenGLES)
    {
        const size_t rowBytes = static_cast<size_t>(w) * 4u;
        TEArray<uint8> tmpRow;
        tmpRow.Resize(rowBytes);
        for (int y = 0; y < h / 2; ++y)
        {
            const size_t topOff = static_cast<size_t>(y) * rowBytes;
            const size_t botOff = static_cast<size_t>(h - 1 - y) * rowBytes;
            memcpy(tmpRow.Data(), outRGBA.Data() + topOff, rowBytes);
            memcpy(outRGBA.Data() + topOff, outRGBA.Data() + botOff, rowBytes);
            memcpy(outRGBA.Data() + botOff, tmpRow.Data(), rowBytes);
        }
    }

    for (size_t i = 3; i < outRGBA.Num(); i += 4)
        outRGBA[i] = 255u;

    outWidth = spec.Width;
    outHeight = spec.Height;
    return true;
}

bool ViewportPanel::CaptureViewportToPNG(TERef<EditorLayer> editor, const TEString &outputPath) const
{
    if (!editor || outputPath.IsEmpty())
        return false;

    TEArray<uint8> pixels;
    uint32_t w = 0u;
    uint32_t h = 0u;
    if (!ReadViewportPixels(editor, pixels, w, h))
        return false;

    if (AssetManager::ExportImagePNG(outputPath, static_cast<int>(w), static_cast<int>(h), 4, pixels.Data()))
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

static void DrawGizmoToolButton(const TEString &id, const TEString &tooltip,
                                TEFunction<void(const TimeGUIDrawList &, const TEVector2 &, uint32_t)> drawIcon,
                                TEFunction<void()> onClick)
{
    const float btnW = 28.0f;
    const float btnH = 26.0f;
    if (TimeGUI::Button(id, TEVector2(btnW, btnH)) && onClick)
        onClick();
    const TEVector4 r = TimeGUI::GetItemRect();
    drawIcon(TimeGUI::GetDrawList(), TEVector2(r.x + btnW * 0.5f, r.y + btnH * 0.5f), 0xFFFFFFFFu);
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip(tooltip);
}

static void RegisterViewportRightPillContributors(TERef<EditorLayer> editor)
{
    auto addTool = [](const TEString &id, int32_t priority, const TEString &tip,
                      TEFunction<void(const TimeGUIDrawList &, const TEVector2 &, uint32_t)> iconFn,
                      TEFunction<void()> onClick)
    {
        EditorCommandComponent cmd;
        cmd.ID = id;
        cmd.Label = "";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ViewportTR;
        place.Priority = priority;
        place.Width = 28.0f;
        place.CustomDrawFn = [id, tip, iconFn, onClick]() { DrawGizmoToolButton("##" + id, tip, iconFn, onClick); };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };

    addTool(
        "VpToolSelect", 0, "Select Tool (Q)", [](const TimeGUIDrawList &dl, const TEVector2 &c, uint32_t col)
        { EditorUtils::DrawSelectIcon(dl, c, 16.0f, col); },
        [editor]() { editor->SetGizmoType(EditorLayer::GizmoType::None); });

    addTool(
        "VpToolTranslate", 1, "Move / Translate (W)", [](const TimeGUIDrawList &dl, const TEVector2 &c, uint32_t col)
        { EditorUtils::DrawTranslateIcon(dl, c, 16.0f, col); },
        [editor]() { editor->SetGizmoType(EditorLayer::GizmoType::Translate); });

    addTool(
        "VpToolRotate", 2, "Rotate (E)", [](const TimeGUIDrawList &dl, const TEVector2 &c, uint32_t col)
        { EditorUtils::DrawRotateIcon(dl, c, 16.0f, col); },
        [editor]() { editor->SetGizmoType(EditorLayer::GizmoType::Rotate); });

    addTool(
        "VpToolScale", 3, "Scale (R)", [](const TimeGUIDrawList &dl, const TEVector2 &c, uint32_t col)
        { EditorUtils::DrawScaleIcon(dl, c, 16.0f, col); },
        [editor]() { editor->SetGizmoType(EditorLayer::GizmoType::Scale); });

    EditorCommandComponent snapCmd;
    snapCmd.ID = "VpToolSnap";
    snapCmd.Label = "Snap";
    EditorPlacementComponent snapPlace;
    snapPlace.Slot = EEditorSlot::ViewportTR;
    snapPlace.Priority = 10;
    snapPlace.Width = 72.0f;
    snapPlace.CustomDrawFn = []()
    {
        TEString snapLabel = (s_CurrentSnap <= 0.0f) ? "No Snap" : TEString::FromFloat(s_CurrentSnap, 1);
        if (s_CurrentSnap == 1.0f || s_CurrentSnap == 2.0f || s_CurrentSnap == 5.0f || s_CurrentSnap == 10.0f ||
            s_CurrentSnap == 20.0f || s_CurrentSnap == 25.0f || s_CurrentSnap == 50.0f || s_CurrentSnap == 100.0f)
            snapLabel = TEString::FromInt(static_cast<int>(s_CurrentSnap));
        if (TimeGUI::Button(" " + snapLabel + "px ##VpSnapBtn", TEVector2(72.0f, 26.0f)))
            TimeGUI::OpenPopup("SnappingGridPopup");
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Grid Snapping (Click to Change)");
    };
    snapCmd.Placements.Add(snapPlace);
    EditorWorld::RegisterCommand(snapCmd);
}

static EditorSessionContributorDesc BuildViewportToolsContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Viewport.ToolsTR";
    desc.OnAttachFn = RegisterViewportRightPillContributors;
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(ViewportToolsTR, BuildViewportToolsContributor);

static EditorPanelComponent BuildViewportPanelDesc()
{
    auto panel = CreateRef<ViewportPanel>();
    EditorCommandComponent toggleScriptCmd;
    toggleScriptCmd.ID = "Viewport.ToggleScriptSplitView";
    toggleScriptCmd.Label = "Toggle Scene Script Split View";
    toggleScriptCmd.ExecuteFn = [panel]()
    {
        panel->ToggleScriptSplitView();
        if (panel->IsScriptSplitViewOpen())
        {
            if (EditorModeComponent *activeMode = EditorWorld::GetActiveMode())
            {
                if (activeMode->WantsViewportSplitView())
                    EditorWorld::SetActiveMode("Selection Mode");
            }
        }
        TE_CORE_INFO("[SceneScript] Toggled Scene Script split view in Viewport: {0}",
                     panel->IsScriptSplitViewOpen() ? "Open" : "Closed");
    };
    EditorWorld::RegisterCommand(toggleScriptCmd);

    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = panel->GetDefaultDockPriority();
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = panel->IsWindowMenuExposed();
    desc.ManagesOwnWindow = true;
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    desc.OnShortcutFn = [panel](const TEString &sc, TERef<EditorLayer> ed) { return panel->OnShortcut(sc, ed); };
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(ViewportPanel, BuildViewportPanelDesc);

#pragma once
#include "AssetWorld.hpp"
#include "DataAsset.hpp"
#include "Reflection/TEReflection.hpp"
#include "PreRequisites.h"
#include "TFunctionLibrary.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"

class EditorLayer;
class IEditorPanel;
class Scene;

// ==========================================
// EditorUtils - Editor-only Function Library
// ==========================================
// Stateless utility class (TFunctionLibrary child) providing
// helpers used across panels, overlays, and EditorLayer.
// ==========================================

class TE_API EditorUtils : public TFunctionLibrary
{
public:
    inline static const TEString StaticClassName = "EditorUtils";

    // -- Panel helpers ------------------------------------------------

    /// Finds a panel by its ID string. Returns nullptr if not found.
    static TERef<IEditorPanel> FindPanel(TERef<EditorLayer> editor, const TEString &id);

    /// Toggles panel visibility by ID.
    static void TogglePanel(TERef<EditorLayer> editor, const TEString &id);

    /// Returns true if the panel with the given ID is currently visible.
    static bool IsPanelVisible(TERef<EditorLayer> editor, const TEString &id);

    // -- UI helpers ---------------------------------------------------

    /// Draws a bold separator label (category header style).
    static void DrawSectionHeader(const TEString &label);

    /// Draws a centered label inside the current window.
    static void DrawCenteredText(const TEString &label);

    /// Draws a tooltip icon "(?)" that reveals text on hover.
    static void DrawHelpMarker(const TEString &text);

    /// Draws a color-coded badge label (small, rounded, filled).
    static void DrawBadge(const TEString &label, float r, float g, float b, float a = 1.0f);

    /// Begins a collapsible card-style group with a header. Returns true if expanded.
    static bool BeginCard(const char *id, const char *header, bool autoResizeY = true);

    /// Ends a card group opened with BeginCard.
    static void EndCard();

    /// Semantic button helpers (Green = confirm/create/play/save, Red = destructive/delete/stop, Cyan =
    /// primary/compile/browse, Amber = warning/modified).
    static TEVector4 SemanticSuccessTint();
    static TEVector4 SemanticDangerTint();
    static TEVector4 SemanticPrimaryTint();
    static TEVector4 SemanticWarningTint();
    static bool SuccessButton(const TEString &label, const TEVector2 &size = {0.0f, 0.0f});
    static bool DangerButton(const TEString &label, const TEVector2 &size = {0.0f, 0.0f});
    static bool PrimaryButton(const TEString &label, const TEVector2 &size = {0.0f, 0.0f});
    static bool WarningButton(const TEString &label, const TEVector2 &size = {0.0f, 0.0f});
    static bool ButtonWithIcon(const TEString &label, const TEString &iconKey,
                               const TEVector4 &tint = {0.0f, 0.0f, 0.0f, 0.0f}, const TEVector2 &size = {0.0f, 0.0f},
                               unsigned int iconTint = 0xFFFFFFFF);
    static bool SuccessIconButton(const TEString &label, const TEString &iconKey, const TEVector2 &size = {0.0f, 0.0f});
    static bool DangerIconButton(const TEString &label, const TEString &iconKey, const TEVector2 &size = {0.0f, 0.0f});
    static bool PrimaryIconButton(const TEString &label, const TEString &iconKey, const TEVector2 &size = {0.0f, 0.0f});
    static bool WarningIconButton(const TEString &label, const TEString &iconKey, const TEVector2 &size = {0.0f, 0.0f});

    /// Draws a procedural engine-style save/floppy icon into a draw list at the specified rectangle.
    static void DrawSaveIcon(const TEVector2 &min, const TEVector2 &max, bool isDirty = false,
                             unsigned int tintColor = 0xFFFFFFFF);

    // -- Path / Asset helpers -----------------------------------------

    /// Returns a human-readable size string (e.g. "1.2 MB").
    static TEString FormatFileSize(uintmax_t bytes);

    /// Returns the asset type label for a path extension (e.g. ".png" -> "Texture").
    static TEString GetAssetTypeLabel(const TEString &path);

    /// Returns true if the path points to a recognized engine asset type.
    static bool IsKnownAssetExtension(const TEString &path);

    /// Strips the project directory prefix to return a project-relative display path.
    static TEString MakeProjectRelative(const TEString &absPath, const TEString &projectDir);

    // -- Scene / State helpers ----------------------------------------

    /// Returns "Edit", "Play", or "Pause" string for the current scene state.
    static const char *SceneStateLabel(TERef<EditorLayer> editor);

    /// Saves the active scene to disk. Returns false if no path is set (needs Save-As).
    static bool QuickSaveScene(TERef<EditorLayer> editor);

    /// Returns true if the editor is currently in play or pause mode.
    static bool IsInPlayMode(TERef<EditorLayer> editor);

    /// Applies the professional AAA dark glass editor theme matching the showcase.
    static void SetEditorThemeColors();

    // -- Viewport Grid & Vector UI Drawing Helpers ---------------------

    /// Draws an infinite procedural 2D grid in world-space onto the Viewport's drawlist
    static void DrawInfinite2DGrid(TimeGUIDrawList &dl, const TEVector2 &viewportMin, const TEVector2 &viewportSize,
                                   const TEVector2 &cameraPos, float zoom, float primaryGridStep = 100.0f,
                                   float subGridDivisions = 10.0f);

    /// Draws world-space transform vector handles (Translate arrows, Rotate ring, Scale box)
    static void DrawTransformGizmo(TimeGUIDrawList &dl, const TEVector2 &screenPos, int gizmoType,
                                   bool isHovered = false, bool isDragging = false);

    /// Draws an alternating high-contrast black/white dotted line
    static void DrawDottedLine(TimeGUIDrawList &dl, const TEVector2 &p1, const TEVector2 &p2,
                               unsigned int colA = 0xFFFFFFFF, unsigned int colB = 0xFF000000,
                               float segmentLength = 6.0f, float thickness = 1.5f);

    /// Draws a circular protractor overlay for interactive rotation
    static void DrawProtractorGizmo(TimeGUIDrawList &dl, const TEVector2 &center, float radius, float startAngleDeg,
                                    float currentAngleDeg, float snapStepDeg);

    /// Draws a floating delta / measurement badge in the viewport
    static void DrawDeltaBadge(TimeGUIDrawList &dl, const TEVector2 &screenPos, const TEString &text);

    /// Vector Icon Drawing Helpers for UI Toolbars and Overlays
    static void DrawVerticalEllipsisIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawPlayIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawPauseIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawStopIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawRewindIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawRestartIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawStandaloneIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawPackageIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawSelectIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawTranslateIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawRotateIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawScaleIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawAddIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawCrossIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawChevronLeftIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawChevronRightIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawVCSIcon(TimeGUIDrawList &dl, const TEVector2 &center, float size, unsigned int color);
    static void DrawVCSIcon(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max, bool isModified = false,
                            bool isSyncing = false, unsigned int tintColor = 0xFFFFFFFF);
    static bool DrawNavIconButton(const char *strID, bool isForward, bool enabled,
                                  const TEVector2 &btnSize = TEVector2(24.0f, 24.0f));

    struct FileBrowserConfig
    {
        TEString Title = "Browse Files";
        TEString ActionButtonText = "Select";
        TEString InitialDirectory = "";
        TEString DefaultFilename = "";
        TEString FilterExtension = "";
        bool AllowFilenameInput = true;
    };

    // -- In-Engine Visual File Browser Dialog ---------------------------
    static void OpenFileBrowser(const FileBrowserConfig &config,
                                TEFunction<void(const TEString &selectedPath)> onConfirm);
    static void OpenFileBrowser(const TEString &title, const TEString &actionButtonText,
                                const TEString &defaultFilename, const TEString &filterExtension,
                                bool allowFilenameInput, TEFunction<void(const TEString &selectedPath)> onConfirm);
    static void DrawFileBrowserModal();
    static bool IsFileBrowserOpen();

    // -- Unified Reflection Type Picker (Primitives, Enums, Structs, Assets, Classes) --
    static TEColor GetTypeColor(const TEString &typeName);
    static bool DrawTypePicker(const TEString &id, TEString &inOutTypeName, TEContainerKind *inOutContainer = nullptr,
                               uint32_t filterFlags = TETypeFilter_All, TEString *inOutKeyTypeName = nullptr);

    // -- Unified Asset Picker Dropdown with Search, Clear & Drag-and-Drop Slot ----------
    static bool DrawAssetPicker(const TEString &label, AssetHandle &handle, const TEString &expectedAssetType,
                                bool *outDirty = nullptr);
    static bool DrawAssetPathPicker(const TEString &label, TEString &assetPath, const TEString &expectedAssetType,
                                    bool *outDirty = nullptr);

    // -- Unified Dynamic Property Value Editor (Primitive / Enum / Struct / Asset / ClassRef / Array) --
    static bool DrawPropertyValueEditor(const TEString &label, DataPropertyValue &value, bool *outDirty = nullptr);

    // -- Organized Reflection Specifier Editors (ONLY for declaration containers, never CDO/Inspector) --
    static bool DrawPropertySpecEditor(const TEString &id, TEPropertySpec &spec,
                                       TEMemberModifiers modifiers = TEMemberModifiers::Public(),
                                       const TEArray<TEString> *conditionCandidates = nullptr,
                                       const TEArray<TEString> *onRepCandidates = nullptr);
    static bool DrawFunctionSpecEditor(const TEString &id, TEFunctionSpec &spec,
                                       TEMemberModifiers modifiers = TEMemberModifiers::Public());

    template <typename T, typename... Args> static TERef<T> CreateEditorResource(Args &&...args)
    {
        return CreateRef<T>(TEForward<Args>(args)...);
    }

    template <typename T, typename... Args> static TEScope<T> CreateEditorScope(Args &&...args)
    {
        return CreateScope<T>(TEForward<Args>(args)...);
    }

    template <typename T> static void DestroyEditorResource(TERef<T> &ptr) { ptr.Reset(); }

    // -- Editor Scripting & Diagnostic Logging --------------------------
    static void Log(const TEString &category, const TEString &message, const TEString &level = "INFO",
                    const TEVector4 &color = TEVector4(1.0f, 1.0f, 1.0f, 1.0f));
};

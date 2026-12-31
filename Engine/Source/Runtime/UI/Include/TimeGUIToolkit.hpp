#pragma once
#include "PreRequisites.h"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"

/// Reusable, 100% theme-driven Editor Tooling components (zero hardcoded colors, zero vendor headers).
class TE_API TimeGUIToolkit
{
public:
    static bool BeginToolWindow(const TEString &title, const WindowConfig &cfg = {});
    static void EndToolWindow();

    static bool BeginCard(const TEString &title, const TEString &subtitle = "", const CardConfig &cfg = {});
    static void EndCard();

    static void SectionHeader(const TEString &title, const TEString &tooltip = "");

    static void BeginToolbar(float gap = 6.0f, float height = 30.0f);
    static void EndToolbar();

    /// Horizontal pill selector bar (returns true when activeIndex changes).
    static bool PillBar(const TEString &id, const TEArray<TEString> &labels, int32_t &activeIndex);

    /// Native deferred dropdown with optional tooltip.
    static bool Dropdown(const TEString &label, int32_t &currentIndex, const TEArray<TEString> &items,
                         const TEString &tooltip = "");

    /// Search input with clear button (returns true when query changed).
    static bool SearchBox(const TEString &id, TEString &query, const TEString &placeholder = "Search...",
                          float width = 0.0f);

    /// Drag-drop aware asset reference slot (returns true if dropped or cleared).
    static bool AssetSlot(const TEString &label, TEString &assetPath, const TEString &expectedPayloadType,
                          const TEString &tooltip = "");

    /// Two-column aligned property row (label + tooltip on left, widget slot on right).
    static bool BeginPropertyRow(const TEString &label, const TEString &tooltip = "", float labelRatio = 0.36f);
    static void EndPropertyRow();

    /// Styled sortable/resizable data table backed by native ForgeUI tables.
    static bool BeginDataTable(const TEString &id, const TEArray<TEString> &headers,
                               const TEArray<float> &weights = {}, float outerWidth = 0.0f);
    static void EndDataTable();

    /// Renders a clean theme-driven drag ghost pill near the mouse cursor (top overlay).
    static void DrawDragGhost(const TEString &title, const TEString &subtitle = "");
};

struct TE_API ScopedPropertyRow
{
    bool Open = false;
    explicit ScopedPropertyRow(const TEString &label, const TEString &tooltip = "", float labelRatio = 0.36f)
        : Open(TimeGUIToolkit::BeginPropertyRow(label, tooltip, labelRatio))
    {
    }
    ~ScopedPropertyRow()
    {
        if (Open)
            TimeGUIToolkit::EndPropertyRow();
    }
    ScopedPropertyRow(const ScopedPropertyRow &) = delete;
    ScopedPropertyRow &operator=(const ScopedPropertyRow &) = delete;
    explicit operator bool() const { return Open; }
};

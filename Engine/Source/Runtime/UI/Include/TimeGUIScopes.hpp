#pragma once
#include "PreRequisites.h"
#include "TimeGUI.hpp"

struct TE_API ScopedWindow
{
    bool Open = false;
    explicit ScopedWindow(const TEString &title, const WindowConfig &cfg = {})
        : Open(TimeGUI::BeginWindow(title, cfg))
    {
    }
    ScopedWindow(const TEString &title, float *posX, float *posY, float *width, float *height, bool *open = nullptr)
        : Open(TimeGUI::BeginWindow(title, posX, posY, width, height, open))
    {
    }
    ~ScopedWindow()
    {
        if (Open)
            TimeGUI::EndWindow();
    }
    ScopedWindow(const ScopedWindow &) = delete;
    ScopedWindow &operator=(const ScopedWindow &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedPanel
{
    bool Open = false;
    explicit ScopedPanel(const TEString &title, const PanelConfig &cfg = {})
        : Open(TimeGUI::BeginPanel(title, cfg))
    {
    }
    ScopedPanel(const TEString &title, UIDimension width, UIDimension height)
        : Open(TimeGUI::BeginPanel(title, width, height))
    {
    }
    ScopedPanel(const TEString &title, const TEVector2 &size, bool bordered = true)
        : Open(TimeGUI::BeginPanel(title, size, bordered))
    {
    }
    ~ScopedPanel()
    {
        if (Open)
            TimeGUI::EndPanel();
    }
    ScopedPanel(const ScopedPanel &) = delete;
    ScopedPanel &operator=(const ScopedPanel &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedCard
{
    bool Open = false;
    explicit ScopedCard(const TEString &id, const CardConfig &cfg = {}) : Open(TimeGUI::BeginCard(id, cfg)) {}
    ~ScopedCard()
    {
        if (Open)
            TimeGUI::EndCard();
    }
    ScopedCard(const ScopedCard &) = delete;
    ScopedCard &operator=(const ScopedCard &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedRetainedPanel
{
    bool NeedsRebuild = false;
    ScopedRetainedPanel(const TEString &title, UIDimension width, UIDimension height,
                        const UISignalID *signalIds = nullptr, size_t signalCount = 0)
        : NeedsRebuild(TimeGUI::BeginRetainedPanel(title, width, height, signalIds, signalCount))
    {
    }
    ~ScopedRetainedPanel()
    {
        if (NeedsRebuild)
            TimeGUI::EndRetainedPanel();
    }
    ScopedRetainedPanel(const ScopedRetainedPanel &) = delete;
    ScopedRetainedPanel &operator=(const ScopedRetainedPanel &) = delete;
    explicit operator bool() const { return NeedsRebuild; }
};

struct TE_API ScopedRow
{
    explicit ScopedRow(float gap = 8.0f, float height = 0.0f, UIAlign align = UIAlign::Center,
                       UIRowFlags flags = UIRowFlags::Shrink)
    {
        TimeGUI::BeginRow(gap, height, align, flags);
    }
    ~ScopedRow() { TimeGUI::EndRow(); }
    ScopedRow(const ScopedRow &) = delete;
    ScopedRow &operator=(const ScopedRow &) = delete;
    explicit operator bool() const { return true; }
};

struct TE_API ScopedColumn
{
    explicit ScopedColumn(float gap = 6.0f) { TimeGUI::BeginColumn(gap); }
    ~ScopedColumn() { TimeGUI::EndColumn(); }
    ScopedColumn(const ScopedColumn &) = delete;
    ScopedColumn &operator=(const ScopedColumn &) = delete;
    explicit operator bool() const { return true; }
};

struct TE_API ScopedGrid
{
    bool Open = false;
    ScopedGrid(const TEString &id, int32_t columns, float outerWidth = 0.0f)
        : Open(TimeGUI::BeginTable(id, columns, outerWidth))
    {
    }
    ~ScopedGrid()
    {
        if (Open)
            TimeGUI::EndTable();
    }
    ScopedGrid(const ScopedGrid &) = delete;
    ScopedGrid &operator=(const ScopedGrid &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedTheme
{
    bool Active = true;
    explicit ScopedTheme(const UITheme &theme) { TimeGUI::PushTheme(theme); }
    ScopedTheme(const UITheme &theme, bool apply) : Active(apply)
    {
        if (Active)
            TimeGUI::PushTheme(theme);
    }
    ~ScopedTheme()
    {
        if (Active)
            TimeGUI::PopTheme();
    }
    ScopedTheme(const ScopedTheme &) = delete;
    ScopedTheme &operator=(const ScopedTheme &) = delete;
};

struct TE_API ScopedScale
{
    explicit ScopedScale(float localScale) { TimeGUI::PushScale(localScale); }
    ~ScopedScale() { TimeGUI::PopScale(); }
    ScopedScale(const ScopedScale &) = delete;
    ScopedScale &operator=(const ScopedScale &) = delete;
};

struct TE_API ScopedDisabled
{
    explicit ScopedDisabled(bool disabled = true) { TimeGUI::BeginDisabled(disabled); }
    ~ScopedDisabled() { TimeGUI::EndDisabled(); }
    ScopedDisabled(const ScopedDisabled &) = delete;
    ScopedDisabled &operator=(const ScopedDisabled &) = delete;
};

struct TE_API ScopedID
{
    explicit ScopedID(const TEString &id) { TimeGUI::PushID(id); }
    explicit ScopedID(int32_t id) { TimeGUI::PushID(id); }
    ~ScopedID() { TimeGUI::PopID(); }
    ScopedID(const ScopedID &) = delete;
    ScopedID &operator=(const ScopedID &) = delete;
};

struct TE_API ScopedCombo
{
    bool Open = false;
    ScopedCombo(const TEString &label, const TEString &previewValue, UIDimension width = UIDimension::Grow())
        : Open(TimeGUI::BeginCombo(label, previewValue, width))
    {
    }
    ~ScopedCombo()
    {
        if (Open)
            TimeGUI::EndCombo();
    }
    ScopedCombo(const ScopedCombo &) = delete;
    ScopedCombo &operator=(const ScopedCombo &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedPopup
{
    bool Open = false;
    explicit ScopedPopup(const TEString &id) : Open(TimeGUI::BeginPopup(id)) {}
    ~ScopedPopup()
    {
        if (Open)
            TimeGUI::EndPopup();
    }
    ScopedPopup(const ScopedPopup &) = delete;
    ScopedPopup &operator=(const ScopedPopup &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedMenu
{
    bool Open = false;
    explicit ScopedMenu(const TEString &label, bool enabled = true) : Open(TimeGUI::BeginMenu(label, enabled)) {}
    ~ScopedMenu()
    {
        if (Open)
            TimeGUI::EndMenu();
    }
    ScopedMenu(const ScopedMenu &) = delete;
    ScopedMenu &operator=(const ScopedMenu &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedTable
{
    bool Open = false;
    ScopedTable(const TEString &id, int32_t columns, float outerWidth = 0.0f)
        : Open(TimeGUI::BeginTable(id, columns, outerWidth))
    {
    }
    ScopedTable(const TEString &id, const TableConfig &cfg) : Open(TimeGUI::BeginTable(id, cfg)) {}
    ~ScopedTable()
    {
        if (Open)
            TimeGUI::EndTable();
    }
    ScopedTable(const ScopedTable &) = delete;
    ScopedTable &operator=(const ScopedTable &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedTree
{
    bool Open = false;
    explicit ScopedTree(const TEString &label, bool defaultOpen = false, bool isLeaf = false)
        : Open(TimeGUI::TreeNodeEx(label, defaultOpen, isLeaf))
    {
    }
    ~ScopedTree()
    {
        if (Open)
            TimeGUI::TreePop();
    }
    ScopedTree(const ScopedTree &) = delete;
    ScopedTree &operator=(const ScopedTree &) = delete;
    explicit operator bool() const { return Open; }
};

struct TE_API ScopedDragSource
{
    bool Active = false;
    ScopedDragSource() : Active(TimeGUI::BeginDragDropSource()) {}
    ~ScopedDragSource()
    {
        if (Active)
            TimeGUI::EndDragDropSource();
    }
    ScopedDragSource(const ScopedDragSource &) = delete;
    ScopedDragSource &operator=(const ScopedDragSource &) = delete;
    explicit operator bool() const { return Active; }
};

struct TE_API ScopedDragTarget
{
    bool Active = false;
    ScopedDragTarget() : Active(TimeGUI::BeginDragDropTarget()) {}
    ~ScopedDragTarget()
    {
        if (Active)
            TimeGUI::EndDragDropTarget();
    }
    ScopedDragTarget(const ScopedDragTarget &) = delete;
    ScopedDragTarget &operator=(const ScopedDragTarget &) = delete;
    explicit operator bool() const { return Active; }
};

struct TE_API ScopedClip
{
    UIDrawList DrawList;
    ScopedClip(const TEVector2 &pMin, const TEVector2 &pMax) : DrawList(TimeGUI::GetDrawList())
    {
        DrawList.PushClipRect(pMin, pMax);
    }
    ~ScopedClip() { DrawList.PopClipRect(); }
    ScopedClip(const ScopedClip &) = delete;
    ScopedClip &operator=(const ScopedClip &) = delete;
};

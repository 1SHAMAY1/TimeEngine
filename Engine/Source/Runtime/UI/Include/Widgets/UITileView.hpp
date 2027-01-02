#pragma once
#include "PreRequisites.h"
#include "Texture.hpp"
#include "TimeGUI.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "MathUtils.hpp"

struct UITileItem
{
    TEString ID;
    TEString Title;
    TEString Subtitle;
    TEString BadgeText;
    TEVector4 BadgeColor = {0.3f, 0.5f, 0.9f, 1.0f};
    TERef<Texture> IconTexture = nullptr;
    TEFunction<void(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)> CustomDrawIcon = nullptr;
    bool IsDirty = false;
    void *UserData = nullptr;

    // Precomputed display cache (avoids per-frame string truncation, glyph measurement, and color packing)
    TEString TruncatedTitle;
    unsigned int CachedBadgeColorU32 = 0;
    mutable float CachedTitleWidth = -1.0f;
};

class TE_API UITileView
{
public:
    UITileView(const TEVector2 &tileSize = {96.0f, 110.0f}, const TEString &id = "##UITileView");

    const TEString &GetID() const { return m_ID; }
    void SetSize(const TEVector2 &size) { m_Size = size; }
    const TEVector2 &GetSize() const { return m_Size; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsVisible() const { return m_Visible; }

    void SetItems(const TEArray<UITileItem> &items);
    const TEArray<UITileItem> &GetItems() const { return m_Items; }

    void SetTileSize(const TEVector2 &size) { m_TileSize = size; }
    const TEVector2 &GetTileSize() const { return m_TileSize; }

    void SetSelectedItem(const TEString &id)
    {
        m_SelectedIDs.Clear();
        if (!id.IsEmpty())
            m_SelectedIDs.Add(id);
        m_LastClickedID = id;
    }
    void AddSelectedItem(const TEString &id)
    {
        if (!id.IsEmpty())
            m_SelectedIDs.Add(id);
        m_LastClickedID = id;
    }
    void RemoveSelectedItem(const TEString &id) { m_SelectedIDs.Remove(id); }
    void ToggleSelectedItem(const TEString &id)
    {
        if (m_SelectedIDs.Contains(id))
            m_SelectedIDs.Remove(id);
        else
            m_SelectedIDs.Add(id);
        m_LastClickedID = id;
    }
    void SelectAll()
    {
        m_SelectedIDs.Clear();
        for (const auto &item : m_Items)
            m_SelectedIDs.Add(item.ID);
    }
    void ClearSelection()
    {
        m_SelectedIDs.Clear();
        m_LastClickedID = "";
    }
    bool IsItemSelected(const TEString &id) const { return m_SelectedIDs.Contains(id); }
    const TESet<TEString> &GetSelectedItems() const { return m_SelectedIDs; }
    TEString GetSelectedItem() const
    {
        if (m_SelectedIDs.IsEmpty())
            return "";
        return *m_SelectedIDs.begin();
    }
    void SelectRange(const TEString &fromID, const TEString &toID);

    void Draw()
    {
        if (m_Visible)
            DrawSelf();
    }
    void DrawSelf();

    TEFunction<void(const UITileItem &)> OnItemClicked;
    TEFunction<void(const UITileItem &)> OnItemDoubleClicked;
    TEFunction<void(const UITileItem &)> OnItemContextMenu;
    TEFunction<void(const UITileItem &)> OnItemDragSource;
    TEFunction<void(const UITileItem &)> OnItemDropTarget;

private:
    TEString m_ID;
    TEVector2 m_Size = {0.0f, 0.0f};
    bool m_Visible = true;
    TEVector2 m_TileSize;
    TEArray<UITileItem> m_Items;
    TESet<TEString> m_SelectedIDs;
    TEString m_LastClickedID;
};

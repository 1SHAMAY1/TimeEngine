#pragma once
#include "Texture.hpp"
#include "UIWidget.hpp"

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

    // Precomputed display cache (avoids per-frame string truncation and color packing)
    TEString TruncatedTitle;
    unsigned int CachedBadgeColorU32 = 0;
};

class TE_API UITileView : public UIWidget
{
public:
    UITileView(const TEVector2 &tileSize = {96.0f, 110.0f}, const TEString &id = "##UITileView");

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

    void DrawSelf() override;

    TEFunction<void(const UITileItem &)> OnItemClicked;
    TEFunction<void(const UITileItem &)> OnItemDoubleClicked;
    TEFunction<void(const UITileItem &)> OnItemContextMenu;
    TEFunction<void(const UITileItem &)> OnItemDragSource;
    TEFunction<void(const UITileItem &)> OnItemDropTarget;

private:
    TEVector2 m_TileSize;
    TEArray<UITileItem> m_Items;
    TESet<TEString> m_SelectedIDs;
    TEString m_LastClickedID;
};

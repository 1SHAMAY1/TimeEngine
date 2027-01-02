#include "PreRequisites.h"
#include "Widgets/UITileView.hpp"
#include "KeyCodes.hpp"
#include "Input.hpp"
#include "TimeGUIScopes.hpp"

UITileView::UITileView(const TEVector2 &tileSize, const TEString &id) : m_ID(id), m_TileSize(tileSize) {}

void UITileView::SetItems(const TEArray<UITileItem> &items)
{
    m_Items = items;
    for (auto &item : m_Items)
    {
        if (item.Title.Length() > 9)
            item.TruncatedTitle = item.Title.Substr(0, 7) + "..";
        else
            item.TruncatedTitle = item.Title;
        item.CachedBadgeColorU32 = 0;
        item.CachedTitleWidth = -1.0f;
    }
}

void UITileView::SelectRange(const TEString &fromID, const TEString &toID)
{
    if (fromID.IsEmpty())
    {
        SetSelectedItem(toID);
        return;
    }

    int fromIdx = -1;
    int toIdx = -1;
    for (size_t i = 0; i < m_Items.Num(); ++i)
    {
        if (m_Items[i].ID == fromID)
            fromIdx = TECast<int>(i);
        if (m_Items[i].ID == toID)
            toIdx = TECast<int>(i);
    }

    if (fromIdx == -1 || toIdx == -1)
    {
        SetSelectedItem(toID);
        return;
    }

    int start = Min(fromIdx, toIdx);
    int end = Max(fromIdx, toIdx);

    m_SelectedIDs.Clear();
    for (int i = start; i <= end; ++i)
    {
        m_SelectedIDs.Add(m_Items[i].ID);
    }
}

void UITileView::DrawSelf()
{
    if (m_Items.IsEmpty())
        return;

    const float panelWidth = TimeGUI::GetContentWidth();
    const float padding = 10.0f;
    const float effectiveTileWidth = m_TileSize.x + padding;
    int columns = TECast<int>(panelWidth / effectiveTileWidth);
    if (columns < 1)
        columns = 1;

    const int totalItems = TECast<int>(m_Items.Num());
    const int totalRows = (totalItems + columns - 1) / columns;
    TimeGUIDrawList dl = TimeGUI::GetDrawList();
    const UITheme theme = TimeGUI::GetTheme();
    const bool leftMouseDown = TimeGUI::IsMouseDown(0);
    const bool dragPayloadActive = OnItemDropTarget ? TimeGUI::GetDragDropPayload().Active : false;
    static const TEString s_TileBtnLabel = "##Tile";

    ScopedColumn colScope(padding);
    for (int row = 0; row < totalRows; ++row)
    {
        ScopedRow rowScope(padding);
        for (int colIdx = 0; colIdx < columns; ++colIdx)
        {
            const int idx = row * columns + colIdx;
            if (idx >= totalItems)
                break;

            const auto &item = m_Items[TECast<size_t>(idx)];
            ScopedID idScope(item.ID);

            const bool isSelected = m_SelectedIDs.Contains(item.ID);

            if (TimeGUI::InvisibleButton(s_TileBtnLabel, m_TileSize))
            {
                const bool ctrlPressed =
                    Input::IsKeyPressed(Key::LeftControl) || Input::IsKeyPressed(Key::RightControl);
                const bool shiftPressed = Input::IsKeyPressed(Key::LeftShift) || Input::IsKeyPressed(Key::RightShift);

                if (shiftPressed && !m_LastClickedID.IsEmpty())
                    SelectRange(m_LastClickedID, item.ID);
                else if (ctrlPressed)
                    ToggleSelectedItem(item.ID);
                else
                    SetSelectedItem(item.ID);

                if (OnItemClicked)
                    OnItemClicked(item);
            }

            const bool isHovered = TimeGUI::IsItemHovered();
            if (isHovered && TimeGUI::IsMouseDoubleClicked(0) && OnItemDoubleClicked)
                OnItemDoubleClicked(item);

            if (isHovered && TimeGUI::IsMouseClicked(1) && OnItemContextMenu)
                OnItemContextMenu(item);

            if (OnItemDragSource && leftMouseDown && (isHovered || TimeGUI::IsItemActive()))
                OnItemDragSource(item);

            if (OnItemDropTarget && dragPayloadActive && isHovered)
                OnItemDropTarget(item);

            const TimeGUIRect itemRect = TimeGUI::GetItemRect();
            const TEVector2 itemMin(itemRect.X, itemRect.Y);
            const TEVector2 itemSize(itemRect.W, itemRect.H);
            const TEVector2 itemMax(itemMin.x + itemSize.x, itemMin.y + itemSize.y);

            // Theme-Driven Card Background & Border (zero hardcoded accent colors)
            const TEColor selectedFill(theme.Accent.r, theme.Accent.g, theme.Accent.b, 0.22f);
            const TEColor cardBg = isSelected ? selectedFill : (isHovered ? theme.WidgetHover : theme.PanelBg);
            const TEColor cardBorder = isSelected ? theme.Accent : theme.Border;
            dl.AddRectFilled(itemMin, itemMax, cardBg, theme.WidgetRounding);
            dl.AddRect(itemMin, itemMax, cardBorder, theme.WidgetRounding, 1.0f);

            // Icon area
            const float iconSize = 48.0f;
            const TEVector2 iconPos(itemMin.x + (itemSize.x - iconSize) * 0.5f, itemMin.y + 8.0f);
            const TEVector2 iconMax(iconPos.x + iconSize, iconPos.y + iconSize);
            if (item.IconTexture)
            {
                const TimeGUITextureID texID = TECast<TimeGUITextureID>(item.IconTexture->GetRendererID());
                dl.AddImage(texID, iconPos, iconMax, TEVector2(0.0f, 1.0f), TEVector2(1.0f, 0.0f));
            }
            else if (item.CustomDrawIcon)
            {
                item.CustomDrawIcon(dl, iconPos, iconMax);
            }
            else
            {
                dl.AddRectFilled(iconPos, iconMax, theme.WidgetBase, 4.0f);
            }

            const TEString &displayTitle = item.TruncatedTitle.IsEmpty() ? item.Title : item.TruncatedTitle;
            if (item.CachedTitleWidth < 0.0f)
                item.CachedTitleWidth = TimeGUI::CalcTextSize(displayTitle, 13.0f).x;
            const float textW = item.CachedTitleWidth;
            const TEVector2 textPos(itemMin.x + (itemSize.x - textW) * 0.5f, itemMin.y + iconSize + 14.0f);
            dl.AddText(textPos, displayTitle, theme.TextPrimary, 13.0f);

            // Type badge pill at bottom
            if (!item.BadgeText.IsEmpty())
            {
                const float badgeTextW = TECast<float>(item.BadgeText.Length()) * 6.5f;
                const float badgeWidth = badgeTextW + 10.0f;
                const float badgeHeight = 16.0f;
                const TEVector2 badgeMin(itemMin.x + (itemSize.x - badgeWidth) * 0.5f, itemMax.y - badgeHeight - 6.0f);
                const TEVector2 badgeMax(badgeMin.x + badgeWidth, badgeMin.y + badgeHeight);

                const TEColor badgeColor(item.BadgeColor.x, item.BadgeColor.y, item.BadgeColor.z, item.BadgeColor.w);
                dl.AddRectFilled(badgeMin, badgeMax, badgeColor, 3.0f);
                dl.AddText(TEVector2(badgeMin.x + 5.0f, badgeMin.y + 1.5f), item.BadgeText, theme.TextPrimary, 11.0f);
            }

            // Unsaved dirty indicator dot in the top-right of the tile card
            if (item.IsDirty)
            {
                const float dotRadius = 4.5f;
                const TEVector2 dotCenter(itemMax.x - 7.0f, itemMin.y + 7.0f);
                dl.AddCircleFilled(dotCenter, dotRadius + 1.5f, theme.Background);
                dl.AddCircleFilled(dotCenter, dotRadius, theme.Warning);
            }
        }
    }
}

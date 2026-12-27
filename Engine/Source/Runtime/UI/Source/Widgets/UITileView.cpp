#include "PreRequisites.h"
#include "Widgets/UITileView.hpp"
#include "KeyCodes.hpp"
#include "Input.hpp"

UITileView::UITileView(const TEVector2 &tileSize, const TEString &id) : UIWidget(id), m_TileSize(tileSize) {}

void UITileView::SetItems(const TEArray<UITileItem> &items)
{
    m_Items = items;
    for (auto &item : m_Items)
    {
        if (item.Title.Length() > 9)
            item.TruncatedTitle = item.Title.Substr(0, 7) + "..";
        else
            item.TruncatedTitle = item.Title;
        item.CachedBadgeColorU32 = TimeGUI::GetColorU32(
            TEColor(item.BadgeColor.x, item.BadgeColor.y, item.BadgeColor.z, item.BadgeColor.w));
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

    const float panelWidth = TimeGUI::GetContentRegionAvail().x;
    const float padding = 10.0f;
    const float effectiveTileWidth = m_TileSize.x + padding;
    int columns = TECast<int>(panelWidth / effectiveTileWidth);
    if (columns < 1)
        columns = 1;

    const float rowSpacingY = TimeGUI::GetStyle().ItemSpacing.y;
    const float rowStrideY = m_TileSize.y + rowSpacingY;
    const int totalItems = TECast<int>(m_Items.Num());
    const int totalRows = (totalItems + columns - 1) / columns;

    const TEVector2 winPos = TimeGUI::GetWindowPos();
    const TEVector2 winSize = TimeGUI::GetWindowSize();
    const float clipMinY = winPos.y - rowStrideY;
    const float clipMaxY = winPos.y + winSize.y + rowStrideY;

    const float startY = TimeGUI::GetCursorScreenPos().y;
    int firstRow = 0;
    if (clipMinY > startY)
        firstRow = TECast<int>((clipMinY - startY) / rowStrideY);
    if (firstRow < 0)
        firstRow = 0;
    if (firstRow > totalRows)
        firstRow = totalRows;

    int lastRow = totalRows;
    if (clipMaxY > startY)
        lastRow = TECast<int>((clipMaxY - startY) / rowStrideY) + 1;
    if (lastRow < firstRow)
        lastRow = firstRow;
    if (lastRow > totalRows)
        lastRow = totalRows;

    if (firstRow > 0)
        TimeGUI::Dummy(TEVector2(1.0f, TECast<float>(firstRow) * rowStrideY - rowSpacingY));

    const int firstIdx = firstRow * columns;
    const int endIdx = Min(totalItems, lastRow * columns);
    int currentColumn = 0;
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    static const TEString s_TileBtnLabel = "##Tile";

    for (int idx = firstIdx; idx < endIdx; ++idx)
    {
        const auto &item = m_Items[TECast<size_t>(idx)];
        TimeGUI::PushID(item.ID);

        const bool isSelected = m_SelectedIDs.Contains(item.ID);
        if (isSelected)
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.2f, 0.35f, 0.6f, 0.8f));

        // Draw card button container (constant label inside PushID avoids per-frame heap allocation)
        if (TimeGUI::Button(s_TileBtnLabel, m_TileSize))
        {
            const bool ctrlPressed = Input::IsKeyPressed(Key::LeftControl) || Input::IsKeyPressed(Key::RightControl);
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

        if (OnItemDragSource)
            OnItemDragSource(item);

        if (OnItemDropTarget)
            OnItemDropTarget(item);

        if (isSelected)
            TimeGUI::PopStyleColor();

        const TEVector2 itemMin = TimeGUI::GetItemRectMin();
        const TEVector2 itemSize = TimeGUI::GetItemRectSize();
        const TEVector2 itemMax = TEVector2(itemMin.x + itemSize.x, itemMin.y + itemSize.y);

        // Dark Glass Card Background & Border
        const unsigned int cardBg = isSelected ? 0xEE1E2E4A : (isHovered ? 0xDD1B202A : 0xBB13161C);
        const unsigned int cardBorder = isSelected ? 0xFF4A88E8 : (isHovered ? 0x90384458 : 0x55222834);
        dl.AddRectFilled(itemMin, itemMax, cardBg, 6.0f);
        dl.AddRect(itemMin, itemMax, cardBorder, 6.0f, 0, 1.0f);

        // Icon area
        const float iconSize = 48.0f;
        const TEVector2 iconPos = TEVector2(itemMin.x + (itemSize.x - iconSize) * 0.5f, itemMin.y + 8.0f);
        const TEVector2 iconMax = TEVector2(iconPos.x + iconSize, iconPos.y + iconSize);
        if (item.IconTexture)
        {
            TimeGUITextureID texID = (TimeGUITextureID)(uintptr_t)item.IconTexture->GetRendererID();
            dl.AddImage(texID, iconPos, iconMax, TEVector2(0, 1), TEVector2(1, 0));
        }
        else if (item.CustomDrawIcon)
        {
            item.CustomDrawIcon(dl, iconPos, iconMax);
        }
        else
        {
            dl.AddRectFilled(iconPos, iconMax, 0x22FFFFFF, 4.0f);
        }

        // Precomputed truncated title text
        const TEString &displayTitle = item.TruncatedTitle.IsEmpty() ? item.Title : item.TruncatedTitle;
        const TEVector2 textSize = TimeGUI::CalcTextSize(displayTitle);
        const TEVector2 textPos =
            TEVector2(itemMin.x + (itemSize.x - textSize.x) * 0.5f, itemMin.y + iconSize + 12.0f);
        dl.AddText(textPos, 0xFFE0E2E8, displayTitle);

        // Type badge pill at bottom
        if (!item.BadgeText.IsEmpty())
        {
            const TEVector2 badgeSize = TimeGUI::CalcTextSize(item.BadgeText);
            const float badgeWidth = badgeSize.x + 10.0f;
            const float badgeHeight = badgeSize.y + 3.0f;
            const TEVector2 badgeMin =
                TEVector2(itemMin.x + (itemSize.x - badgeWidth) * 0.5f, itemMax.y - badgeHeight - 6.0f);
            const TEVector2 badgeMax = TEVector2(badgeMin.x + badgeWidth, badgeMin.y + badgeHeight);

            const unsigned int col = item.CachedBadgeColorU32 != 0
                                         ? item.CachedBadgeColorU32
                                         : TimeGUI::GetColorU32(TEColor(item.BadgeColor.x, item.BadgeColor.y,
                                                                        item.BadgeColor.z, item.BadgeColor.w));
            dl.AddRectFilled(badgeMin, badgeMax, col, 3.0f);
            dl.AddText(TEVector2(badgeMin.x + 5.0f, badgeMin.y + 1.5f), 0xFFFFFFFF, item.BadgeText);
        }

        // Unsaved dirty indicator dot in the top-right of the tile card
        if (item.IsDirty)
        {
            const float dotRadius = 4.5f;
            const TEVector2 dotCenter(itemMax.x - 7.0f, itemMin.y + 7.0f);
            dl.AddCircleFilled(dotCenter, dotRadius + 1.5f, 0xDD000000);
            dl.AddCircleFilled(dotCenter, dotRadius, 0xFF19AFFF);
        }

        TimeGUI::PopID();

        // Layout wrapping
        currentColumn++;
        if (currentColumn < columns)
            TimeGUI::SameLine(0.0f, padding);
        else
            currentColumn = 0;
    }

    const int trailingRows = totalRows - lastRow;
    if (trailingRows > 0)
        TimeGUI::Dummy(TEVector2(1.0f, TECast<float>(trailingRows) * rowStrideY - rowSpacingY));
}

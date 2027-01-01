/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "CustomListView.h"

    #include <numeric>
    #include <openrct2-ui/interface/Window.h>
    #include <openrct2/Context.h>
    #include <openrct2/core/String.hpp>
    #include <openrct2/drawing/ColourMap.h>
    #include <openrct2/drawing/Drawing.String.h>
    #include <openrct2/drawing/Drawing.h>
    #include <openrct2/drawing/FilterPaletteIds.h>
    #include <openrct2/drawing/Line.h>
    #include <openrct2/drawing/Rectangle.h>
    #include <openrct2/drawing/RenderTarget.h>
    #include <openrct2/drawing/Text.h>
    #include <openrct2/interface/Widget.h>
    #include <openrct2/localisation/Formatter.h>
    #include <openrct2/localisation/StringIds.h>
    #include <openrct2/scripting/ScriptEngine.h>

using namespace OpenRCT2::Drawing;
using namespace OpenRCT2::Scripting;
using namespace OpenRCT2::Ui::Windows;

namespace OpenRCT2::Scripting
{
    constexpr size_t kColumnHeaderHeight = kListRowHeight + 1;

    ColumnSortOrder ColumnSortOrderFromJS(JSContext* ctx, JSValueConst d)
    {
        if (JS_IsUndefined(d))
        {
            return ColumnSortOrder::none;
        }

        auto s = JS::ToStdString(ctx, d);
        if (s == "none")
            return ColumnSortOrder::none;
        if (s == "ascending")
            return ColumnSortOrder::ascending;
        if (s == "descending")
            return ColumnSortOrder::descending;

        throw JS::RangeException(ctx, "Unknown column sort order '{}'", s);
    }

    static JS::ScopedValue ColumnSortOrderToJS(JSContext* ctx, ColumnSortOrder value)
    {
        switch (value)
        {
            case ColumnSortOrder::ascending:
                return JS::NewString(ctx, "ascending");
            case ColumnSortOrder::descending:
                return JS::NewString(ctx, "descending");
            default:
                return JS::NewString(ctx, "none");
        }
    }

    ListViewColumn ListViewColumnFromJS(JSContext* ctx, JSValueConst d)
    {
        using namespace JS;

        ListViewColumn result;
        result.CanSort = ToOptionalBool(ctx, d, "canSort").value_or(false);
        ScopedValue sortOrderVal = GetPropertyStr(ctx, d, "sortOrder");
        result.SortOrder = ColumnSortOrderFromJS(ctx, sortOrderVal.get());
        result.Header = ToOptionalStdString(ctx, d, "header").value_or("");
        result.HeaderTooltip = ToOptionalStdString(ctx, d, "headerTooltip").value_or("");
        result.MinWidth = ToOptionalInt(ctx, d, "minWidth");
        result.MaxWidth = ToOptionalInt(ctx, d, "maxWidth");
        result.RatioWidth = ToOptionalInt(ctx, d, "ratioWidth");

        // FlexUI 0.1.0-prerelease.23 sometimes passes a string to 'width', expecting nullopt.
        std::optional<int32_t> width;
        try
        {
            width = ToOptionalInt(ctx, d, "width");
        }
        catch (const TypeException& e)
        {
            if (GetTargetAPIVersion() >= kApiVersionStrictTypeChecks)
            {
                throw;
            }
            // Discard the JS exception
            e.extract(ctx);
        }
        if (width.has_value())
        {
            result.MinWidth = result.MaxWidth = width.value();
            result.RatioWidth.reset();
        }
        else if (!result.RatioWidth)
        {
            result.RatioWidth = 1;
        }
        return result;
    }

    JS::ScopedValue ListViewColumnToJS(JSContext* ctx, const ListViewColumn& value)
    {
        using namespace JS;

        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "canSort", NewBool(ctx, value.CanSort));
        SetPropertyStr(ctx, obj.get(), "sortOrder", ColumnSortOrderToJS(ctx, value.SortOrder));
        SetPropertyStr(ctx, obj.get(), "header", NewString(ctx, value.Header));
        SetPropertyStr(ctx, obj.get(), "headerTooltip", NewString(ctx, value.HeaderTooltip));
        SetPropertyStr(
            ctx, obj.get(), "minWidth", value.MinWidth.has_value() ? NewInt32(ctx, value.MinWidth.value()) : ScopedValue(ctx));
        SetPropertyStr(
            ctx, obj.get(), "maxWidth", value.MaxWidth.has_value() ? NewInt32(ctx, value.MaxWidth.value()) : ScopedValue(ctx));
        SetPropertyStr(
            ctx, obj.get(), "ratioWidth",
            value.RatioWidth.has_value() ? NewInt32(ctx, value.RatioWidth.value()) : ScopedValue(ctx));
        SetPropertyStr(ctx, obj.get(), "width", NewInt32(ctx, value.Width));
        return obj;
    }

    ListViewItem ListViewItemFromJS(JSContext* ctx, JSValueConst d)
    {
        using namespace JS;

        ListViewItem result;
        if (JS_IsString(d))
        {
            result = ListViewItem(ToStdString(ctx, d));
        }
        else if (JS_IsArray(d))
        {
            std::vector<std::string> cells;
            IterateArray(ctx, d, [&cells](JSContext* ctx2, JSValueConst x) { cells.push_back(ToStdString(ctx2, x)); });
            result = ListViewItem(std::move(cells));
        }
        else if (JS_IsObject(d))
        {
            auto type = ToStdString(ctx, d, "type");
            // This type was misspelt between 2020 and 2025.
            if (type == "separator" || type == "seperator")
            {
                auto text = ToOptionalStdString(ctx, d, "text").value_or("");
                result = ListViewItem(std::move(text));
                result.IsSeparator = true;
            }
            else
            {
                throw RangeException(ctx, "Unknown list view item type '{}'", type);
            }
        }
        else
        {
            throw TypeException(ctx, "Expected string, string array or ListViewItemSeparator object");
        }
        return result;
    }

    std::vector<ListViewColumn> ListViewColumnVecFromJS(JSContext* ctx, JSValueConst d)
    {
        std::vector<ListViewColumn> result;
        JS::IterateArray(
            ctx, d, [&result](JSContext* ctx2, JSValueConst x) { result.push_back(ListViewColumnFromJS(ctx2, x)); });
        return result;
    }

    std::vector<ListViewItem> ListViewItemVecFromJS(JSContext* ctx, JSValueConst d)
    {
        std::vector<ListViewItem> result;
        JS::IterateArray(ctx, d, [&result](JSContext* ctx2, JSValueConst x) { result.push_back(ListViewItemFromJS(ctx2, x)); });
        return result;
    }

    std::optional<RowColumn> RowColumnFromJS(JSContext* ctx, JSValueConst d)
    {
        using namespace JS;

        if (JS_IsUndefined(d) || JS_IsNull(d))
        {
            return std::nullopt;
        }

        if (!JS_IsObject(d))
        {
            // RCTAnimator 0.7 passes an integer to 'selectedCell', which used to be quietly ignored.
            if (GetTargetAPIVersion() < kApiVersionStrictTypeChecks)
            {
                return std::nullopt;
            }
            throw TypeException(ctx, "Expected RowColumn object");
        }

        return RowColumn(ToInt(ctx, d, "row"), ToInt(ctx, d, "column"));
    }

    JS::ScopedValue RowColumnToJS(JSContext* ctx, const RowColumn value)
    {
        using namespace JS;

        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "row", NewInt32(ctx, value.Row));
        SetPropertyStr(ctx, obj.get(), "column", NewInt32(ctx, value.Column));
        return obj;
    }

    ScrollbarType ScrollbarTypeFromJS(JSContext* ctx, JSValueConst d)
    {
        auto value = JS::ToStdString(ctx, d);
        if (value == "horizontal")
            return ScrollbarType::horizontal;
        if (value == "vertical")
            return ScrollbarType::vertical;
        if (value == "both")
            return ScrollbarType::both;
        if (value == "none")
            return ScrollbarType::none;

        throw JS::RangeException(ctx, "Unknown scrollbar type '{}'", value);
    }

    JS::ScopedValue ScrollbarTypeToJS(JSContext* ctx, const ScrollbarType value)
    {
        switch (value)
        {
            default:
            case ScrollbarType::none:
                return JS::NewString(ctx, "none");
            case ScrollbarType::horizontal:
                return JS::NewString(ctx, "horizontal");
            case ScrollbarType::vertical:
                return JS::NewString(ctx, "vertical");
            case ScrollbarType::both:
                return JS::NewString(ctx, "both");
        }
    }

} // namespace OpenRCT2::Scripting

CustomListView::CustomListView(WindowBase* parent, size_t scrollIndex)
    : ParentWindow(parent)
    , ScrollIndex(scrollIndex)
{
}

ScrollbarType CustomListView::GetScrollbars() const
{
    return Scrollbars;
}

void CustomListView::SetScrollbars(ScrollbarType value, bool initialising)
{
    Scrollbars = value;

    if (!initialising)
    {
        auto widget = GetWidget();
        if (widget != nullptr)
        {
            if (value == ScrollbarType::horizontal)
                widget->content = SCROLL_HORIZONTAL;
            else if (value == ScrollbarType::vertical)
                widget->content = SCROLL_VERTICAL;
            else if (value == ScrollbarType::both)
                widget->content = SCROLL_BOTH;
            else
                widget->content = 0;
        }
        WindowInitScrollWidgets(*ParentWindow);
        Invalidate();
    }
}

const std::vector<ListViewColumn>& CustomListView::GetColumns() const
{
    return Columns;
}

void CustomListView::SetColumns(const std::vector<ListViewColumn>& columns, bool initialising)
{
    SelectedCell = std::nullopt;
    Columns = columns;
    LastKnownSize = {};
    SortItems(0, ColumnSortOrder::none);
    if (!initialising)
    {
        WindowUpdateScrollWidgets(*ParentWindow);
        Invalidate();
    }
}

const std::vector<ListViewItem>& CustomListView::GetItems() const
{
    return Items;
}

void CustomListView::SetItems(const std::vector<ListViewItem>& items, bool initialising)
{
    SelectedCell = std::nullopt;
    Items = items;
    SortItems(0, ColumnSortOrder::none);
    if (!initialising)
    {
        WindowUpdateScrollWidgets(*ParentWindow);
        Invalidate();
    }
}

void CustomListView::SetItems(std::vector<ListViewItem>&& items, bool initialising)
{
    Items = std::move(items);
    SortItems(0, ColumnSortOrder::none);
    if (!initialising)
    {
        WindowUpdateScrollWidgets(*ParentWindow);
        Invalidate();
    }
}

bool CustomListView::SortItem(size_t indexA, size_t indexB, int32_t column)
{
    const auto& cellA = Items[indexA].Cells[column];
    const auto& cellB = Items[indexB].Cells[column];
    return String::logicalCmp(cellA.c_str(), cellB.c_str()) < 0;
}

void CustomListView::SortItems(int32_t column)
{
    auto sortOrder = ColumnSortOrder::ascending;
    if (CurrentSortColumn == column)
    {
        if (CurrentSortOrder == ColumnSortOrder::ascending)
        {
            sortOrder = ColumnSortOrder::descending;
        }
        else if (CurrentSortOrder == ColumnSortOrder::descending)
        {
            sortOrder = ColumnSortOrder::none;
        }
    }
    SortItems(column, sortOrder);
}

void CustomListView::SortItems(int32_t column, ColumnSortOrder order)
{
    // Reset the sorted index map
    SortedItems.resize(Items.size());
    for (size_t i = 0; i < SortedItems.size(); i++)
    {
        SortedItems[i] = i;
    }

    if (order != ColumnSortOrder::none)
    {
        std::sort(
            SortedItems.begin(), SortedItems.end(), [this, column](size_t a, size_t b) { return SortItem(a, b, column); });
        if (order == ColumnSortOrder::descending)
        {
            std::reverse(SortedItems.begin(), SortedItems.end());
        }
    }

    CurrentSortOrder = order;
    CurrentSortColumn = column;
    if (column >= 0 && static_cast<size_t>(column) < Columns.size())
    {
        Columns[column].SortOrder = order;
    }
    Invalidate();
}

void CustomListView::Resize(const ScreenSize& size)
{
    if (size == LastKnownSize)
        return;

    LastKnownSize = size;

    // Calculate the total of all ratios
    int32_t totalRatio = 0;
    for (size_t c = 0; c < Columns.size(); c++)
    {
        auto& column = Columns[c];
        if (column.RatioWidth)
        {
            totalRatio += *column.RatioWidth;
        }
    }

    // Calculate column widths
    bool hasHorizontalScroll = Scrollbars == ScrollbarType::horizontal || Scrollbars == ScrollbarType::both;
    int32_t widthRemaining = size.width;
    for (size_t c = 0; c < Columns.size(); c++)
    {
        auto& column = Columns[c];
        auto isLastColumn = c == Columns.size() - 1;
        if (!hasHorizontalScroll && isLastColumn)
        {
            column.Width = widthRemaining;
        }
        else
        {
            column.Width = 0;
            if (column.RatioWidth && *column.RatioWidth > 0)
            {
                if (isLastColumn)
                {
                    column.Width = widthRemaining;
                }
                else
                {
                    column.Width = (size.width * *column.RatioWidth) / totalRatio;
                }
            }
            if (column.MinWidth)
            {
                column.Width = std::max(column.Width, *column.MinWidth);
            }
            if (column.MaxWidth)
            {
                column.Width = std::min(column.Width, *column.MaxWidth);
            }
        }
        widthRemaining = std::max(0, widthRemaining - column.Width);
    }
}

ScreenSize CustomListView::GetSize()
{
    LastHighlightedCell = HighlightedCell;
    HighlightedCell = std::nullopt;
    ColumnHeaderPressedCurrentState = false;
    LastIsMouseDown = IsMouseDown;
    IsMouseDown = false;

    ScreenSize result;
    if (Scrollbars == ScrollbarType::horizontal || Scrollbars == ScrollbarType::both)
    {
        result.width = std::accumulate(
            Columns.begin(), Columns.end(), 0, [](int32_t acc, const ListViewColumn& column) { return acc + column.Width; });

        // Fixes an off-by-one error that causes the scrollbar thumb to not fill when the widget is wide enough
        result.width--;
    }
    if (Scrollbars == ScrollbarType::vertical || Scrollbars == ScrollbarType::both)
    {
        result.height = static_cast<int32_t>(Items.size() * kListRowHeight);
        if (ShowColumnHeaders)
        {
            result.height += kColumnHeaderHeight;
        }
    }

    // If the list is getting bigger than the contents, pan towards top left scroll
    auto widget = GetWidget();
    if (widget != nullptr)
    {
        auto& scroll = ParentWindow->scrolls[ScrollIndex];

        // Horizontal
        auto left = result.width - widget->right + widget->left + 21;
        if (left < 0)
            left = 0;
        if (left < scroll.contentOffsetX)
        {
            scroll.contentOffsetX = left;
            Invalidate();
        }

        // Vertical
        auto top = result.height - widget->bottom + widget->top + 21;
        if (top < 0)
            top = 0;
        if (top < scroll.contentOffsetY)
        {
            scroll.contentOffsetY = top;
            Invalidate();
        }
    }
    return result;
}

void CustomListView::MouseOver(const ScreenCoordsXY& pos, bool isMouseDown)
{
    auto hitResult = GetItemIndexAt(pos);
    if (hitResult)
    {
        HighlightedCell = hitResult;
        if (HighlightedCell != LastHighlightedCell)
        {
            if (hitResult->Row != kHeaderRow && OnHighlight.context != nullptr && OnHighlight.IsValid())
            {
                auto ctx = OnHighlight.context;
                JSValue jsRow = JS_NewInt32(ctx, HighlightedCell->Row);
                JSValue jsColumn = JS_NewInt32(ctx, HighlightedCell->Column);
                auto& scriptEngine = GetContext()->GetScriptEngine();
                scriptEngine.ExecutePluginCall(Owner, OnHighlight.callback, { jsRow, jsColumn }, false);
            }
            Invalidate();
        }
    }

    // Update the header currently held down
    if (isMouseDown)
    {
        if (hitResult && hitResult->Row == kHeaderRow)
        {
            ColumnHeaderPressedCurrentState = (hitResult->Column == ColumnHeaderPressed);
            Invalidate();
        }
        IsMouseDown = true;
    }
    else
    {
        if (LastIsMouseDown)
        {
            MouseUp(pos);
        }
        IsMouseDown = false;
    }
}

void CustomListView::MouseDown(const ScreenCoordsXY& pos)
{
    auto hitResult = GetItemIndexAt(pos);
    if (hitResult)
    {
        if (hitResult->Row != kHeaderRow)
        {
            if (CanSelect)
            {
                SelectedCell = hitResult;
                Invalidate();
            }

            auto ctx = OnClick.context;
            if (ctx != nullptr && OnClick.IsValid())
            {
                JSValue jsRow = JS_NewInt32(ctx, hitResult->Row);
                JSValue jsColumn = JS_NewInt32(ctx, hitResult->Column);
                auto& scriptEngine = GetContext()->GetScriptEngine();
                scriptEngine.ExecutePluginCall(Owner, OnClick.callback, { jsRow, jsColumn }, false);
            }
        }
    }
    if (hitResult && hitResult->Row == kHeaderRow)
    {
        if (Columns[hitResult->Column].CanSort)
        {
            ColumnHeaderPressed = hitResult->Column;
            ColumnHeaderPressedCurrentState = true;
            Invalidate();
        }
    }
    IsMouseDown = true;
}

void CustomListView::MouseUp(const ScreenCoordsXY& pos)
{
    auto hitResult = GetItemIndexAt(pos);
    if (hitResult && hitResult->Row == kHeaderRow)
    {
        if (hitResult->Column == ColumnHeaderPressed)
        {
            SortItems(hitResult->Column);
        }
    }

    if (!ColumnHeaderPressedCurrentState)
    {
        ColumnHeaderPressed = std::nullopt;
        Invalidate();
    }
}

void CustomListView::Paint(WindowBase* w, RenderTarget& rt, const ScrollArea* scroll) const
{
    auto paletteIndex = getColourMap(w->colours[1].colour).midLight;
    Rectangle::fill(rt, { { rt.x, rt.y }, { rt.x + rt.width, rt.y + rt.height } }, paletteIndex);

    int32_t y = ShowColumnHeaders ? kColumnHeaderHeight : 0;
    for (size_t i = 0; i < Items.size(); i++)
    {
        if (y > rt.y + rt.height)
        {
            // Past the scroll view area
            break;
        }

        if (y + kListRowHeight >= rt.y)
        {
            const auto& itemIndex = static_cast<int32_t>(SortedItems[i]);
            const auto& item = Items[itemIndex];

            if (item.IsSeparator)
            {
                const auto& text = item.Cells[0];
                ScreenSize cellSize = { LastKnownSize.width, kListRowHeight };
                PaintSeparator(rt, { 0, y }, cellSize, text.c_str());
            }
            else
            {
                // Background colour
                auto isStriped = IsStriped && (i & 1);
                auto isHighlighted = (HighlightedCell && itemIndex == HighlightedCell->Row);
                auto isSelected = (SelectedCell && itemIndex == SelectedCell->Row);
                if (isSelected)
                {
                    Rectangle::filter(
                        rt, { { rt.x, y }, { rt.x + rt.width, y + (kListRowHeight - 1) } }, FilterPaletteID::paletteDarken2);
                }
                else if (isHighlighted)
                {
                    Rectangle::filter(
                        rt, { { rt.x, y }, { rt.x + rt.width, y + (kListRowHeight - 1) } }, FilterPaletteID::paletteDarken2);
                }
                else if (isStriped)
                {
                    Rectangle::fill(
                        rt, { { rt.x, y }, { rt.x + rt.width, y + (kListRowHeight - 1) } },
                        getColourMap(w->colours[1].colour).lighter, true);
                }

                // Columns
                if (Columns.empty())
                {
                    if (!item.Cells.empty())
                    {
                        const auto& text = item.Cells[0];
                        if (!text.empty())
                        {
                            ScreenSize cellSize = { std::numeric_limits<int32_t>::max(), kListRowHeight };
                            PaintCell(rt, { 0, y }, cellSize, text.c_str(), isHighlighted);
                        }
                    }
                }
                else
                {
                    int32_t x = 0;
                    for (size_t j = 0; j < Columns.size(); j++)
                    {
                        const auto& column = Columns[j];
                        if (item.Cells.size() > j)
                        {
                            const auto& text = item.Cells[j];
                            if (!text.empty())
                            {
                                ScreenSize cellSize = { column.Width, kListRowHeight };
                                PaintCell(rt, { x, y }, cellSize, text.c_str(), isHighlighted);
                            }
                        }
                        x += column.Width;
                    }
                }
            }
        }

        y += kListRowHeight;
    }

    if (ShowColumnHeaders)
    {
        y = scroll->contentOffsetY;

        auto bgColour = getColourMap(w->colours[1].colour).midLight;
        Rectangle::fill(rt, { { rt.x, y }, { rt.x + rt.width, y + 12 } }, bgColour);

        int32_t x = 0;
        for (int32_t j = 0; j < static_cast<int32_t>(Columns.size()); j++)
        {
            const auto& column = Columns[j];
            auto columnWidth = column.Width;
            if (columnWidth != 0)
            {
                auto sortOrder = ColumnSortOrder::none;
                if (CurrentSortColumn == j)
                {
                    sortOrder = CurrentSortOrder;
                }

                bool isPressed = ColumnHeaderPressed == j && ColumnHeaderPressedCurrentState;
                PaintHeading(w, rt, { x, y }, { column.Width, kListRowHeight }, column.Header, sortOrder, isPressed);
                x += columnWidth;
            }
        }
    }
}

void CustomListView::PaintHeading(
    WindowBase* w, RenderTarget& rt, const ScreenCoordsXY& pos, const ScreenSize& size, const std::string& text,
    ColumnSortOrder sortOrder, bool isPressed) const
{
    auto borderStyle = Rectangle::BorderStyle::outset;
    if (isPressed)
    {
        borderStyle = Rectangle::BorderStyle::inset;
    }
    Rectangle::fillInset(rt, { pos, pos + ScreenCoordsXY{ size.width - 1, size.height - 1 } }, w->colours[1], borderStyle);
    if (!text.empty())
    {
        PaintCell(rt, pos, size, text.c_str(), false);
    }

    if (sortOrder == ColumnSortOrder::ascending)
    {
        auto ft = Formatter();
        ft.Add<StringId>(STR_UP);
        drawText(rt, pos + ScreenCoordsXY{ size.width - 1, 0 }, STR_BLACK_STRING, ft, { TextAlignment::right });
    }
    else if (sortOrder == ColumnSortOrder::descending)
    {
        auto ft = Formatter();
        ft.Add<StringId>(STR_DOWN);
        drawText(rt, pos + ScreenCoordsXY{ size.width - 1, 0 }, STR_BLACK_STRING, ft, { TextAlignment::right });
    }
}

void CustomListView::PaintSeparator(RenderTarget& rt, const ScreenCoordsXY& pos, const ScreenSize& size, const char* text) const
{
    auto hasText = text != nullptr && text[0] != '\0';
    auto left = pos.x + 4;
    auto right = pos.x + size.width - 4;
    auto centreX = size.width / 2;
    auto lineY0 = pos.y + 5;
    auto lineY1 = lineY0 + 1;

    auto baseColour = ParentWindow->colours[1];
    auto lightColour = getColourMap(baseColour.colour).lighter;
    auto darkColour = getColourMap(baseColour.colour).midDark;

    if (hasText)
    {
        // Draw string
        drawText(rt, { centreX, pos.y }, text, { baseColour, TextAlignment::centre });

        // Get string dimensions
        int32_t categoryStringHalfWidth = (getStringWidth(text, FontStyle::medium) / 2) + 4;
        int32_t strLeft = centreX - categoryStringHalfWidth;
        int32_t strRight = centreX + categoryStringHalfWidth;

        // Draw light horizontal rule
        auto lightLineLeftTop1 = ScreenCoordsXY{ left, lineY0 };
        auto lightLineRightBottom1 = ScreenCoordsXY{ strLeft, lineY0 };
        GfxDrawLine(rt, { lightLineLeftTop1, lightLineRightBottom1 }, lightColour);

        auto lightLineLeftTop2 = ScreenCoordsXY{ strRight, lineY0 };
        auto lightLineRightBottom2 = ScreenCoordsXY{ right, lineY0 };
        GfxDrawLine(rt, { lightLineLeftTop2, lightLineRightBottom2 }, lightColour);

        // Draw dark horizontal rule
        auto darkLineLeftTop1 = ScreenCoordsXY{ left, lineY1 };
        auto darkLineRightBottom1 = ScreenCoordsXY{ strLeft, lineY1 };
        GfxDrawLine(rt, { darkLineLeftTop1, darkLineRightBottom1 }, darkColour);

        auto darkLineLeftTop2 = ScreenCoordsXY{ strRight, lineY1 };
        auto darkLineRightBottom2 = ScreenCoordsXY{ right, lineY1 };
        GfxDrawLine(rt, { darkLineLeftTop2, darkLineRightBottom2 }, darkColour);
    }
    else
    {
        // Draw light horizontal rule
        auto lightLineLeftTop1 = ScreenCoordsXY{ left, lineY0 };
        auto lightLineRightBottom1 = ScreenCoordsXY{ right, lineY0 };
        GfxDrawLine(rt, { lightLineLeftTop1, lightLineRightBottom1 }, lightColour);

        // Draw dark horizontal rule
        auto darkLineLeftTop1 = ScreenCoordsXY{ left, lineY1 };
        auto darkLineRightBottom1 = ScreenCoordsXY{ right, lineY1 };
        GfxDrawLine(rt, { darkLineLeftTop1, darkLineRightBottom1 }, darkColour);
    }
}

void CustomListView::PaintCell(
    RenderTarget& rt, const ScreenCoordsXY& pos, const ScreenSize& size, const char* text, bool isHighlighted) const
{
    StringId stringId = isHighlighted ? STR_WINDOW_COLOUR_2_STRINGID : STR_BLACK_STRING;

    auto ft = Formatter();
    ft.Add<StringId>(STR_STRING);
    ft.Add<const char*>(text);
    drawTextEllipsised(rt, pos, size.width, stringId, ft);
}

std::optional<RowColumn> CustomListView::GetItemIndexAt(const ScreenCoordsXY& pos)
{
    std::optional<RowColumn> result;
    if (pos.x >= 0)
    {
        // Check if we pressed the header
        auto& scroll = ParentWindow->scrolls[ScrollIndex];
        int32_t absoluteY = pos.y - scroll.contentOffsetY;
        if (ShowColumnHeaders && absoluteY >= 0 && absoluteY < kListRowHeight)
        {
            result = RowColumn();
            result->Row = kHeaderRow;
        }
        else
        {
            // Check what row we pressed
            int32_t firstY = ShowColumnHeaders ? kColumnHeaderHeight : 0;
            int32_t row = (pos.y - firstY) / kListRowHeight;
            if (row >= 0 && row < static_cast<int32_t>(Items.size()))
            {
                result = RowColumn();
                result->Row = static_cast<int32_t>(SortedItems[row]);
            }
        }

        // Check what column we pressed if there are any
        if (result && !Columns.empty())
        {
            bool found = false;
            int32_t x = 0;
            for (size_t c = 0; c < Columns.size(); c++)
            {
                const auto& column = Columns[c];
                x += column.Width;
                if (column.Width != 0)
                {
                    if (pos.x < x)
                    {
                        result->Column = static_cast<int32_t>(c);
                        found = true;
                        break;
                    }
                }
            }
            if (!found)
            {
                // Past all columns
                return std::nullopt;
            }
        }
    }
    return result;
}

OpenRCT2::Widget* CustomListView::GetWidget() const
{
    size_t scrollIndex = 0;
    for (WidgetIndex widgetIndex = 0; widgetIndex < ParentWindow->widgets.size(); widgetIndex++)
    {
        auto& widget = ParentWindow->widgets[widgetIndex];
        if (widget.type == WidgetType::scroll)
        {
            if (scrollIndex == ScrollIndex)
            {
                return &widget;
            }
            scrollIndex++;
        }
    }
    return nullptr;
}

void CustomListView::Invalidate()
{
    ParentWindow->invalidate();
}

#endif

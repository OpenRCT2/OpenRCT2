/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "../UiStringIds.h"
    #include "../interface/Dropdown.h"
    #include "../interface/Widget.h"
    #include "../scripting/ScGraphicsContext.hpp"
    #include "../scripting/ScWidget.hpp"
    #include "../widget/CheckboxWidget.h"
    #include "../widget/TabWidget.h"
    #include "../windows/Windows.h"
    #include "CustomListView.h"

    #include <limits>
    #include <openrct2/SpriteIds.h>
    #include <openrct2/config/Config.h>
    #include <openrct2/drawing/Drawing.h>
    #include <openrct2/interface/ColourWithFlags.h>
    #include <openrct2/interface/Viewport.h>
    #include <openrct2/interface/WindowTypes.h>
    #include <optional>
    #include <string>
    #include <utility>
    #include <vector>

using namespace OpenRCT2;
using namespace OpenRCT2::Drawing;
using namespace OpenRCT2::Scripting;

namespace OpenRCT2::Ui::Windows
{
    enum CustomWindowWidx
    {
        WIDX_BACKGROUND,
        WIDX_TITLE,
        WIDX_CLOSE,
        WIDX_CONTENT_PANEL,
        WIDX_TAB_0,
    };

    static auto CustomDefaultWidgets = makeWidgets(
        makeWindowShim(kStringIdNone, { 50, 50 }),
        makeWidget({ 0, 14 }, { 50, 36 }, WidgetType::resize, WindowColour::secondary) // content panel
    );

    struct CustomWidgetDesc
    {
        // Properties
        std::string Type;
        int32_t X{};
        int32_t Y{};
        int32_t Width{};
        int32_t Height{};
        std::string Name;
        ImageId Image;
        std::string Text;
        TextAlignment TextAlign{};
        Drawing::Colour Colour{};
        std::string Tooltip;
        std::vector<std::string> Items;
        std::vector<ListViewItem> ListViewItems;
        std::vector<ListViewColumn> ListViewColumns;
        ScrollbarType Scrollbars{};
        int32_t SelectedIndex{};
        int32_t MaxLength{};
        std::optional<RowColumn> SelectedCell;
        bool IsChecked{};
        bool IsDisabled{};
        bool IsVisible{};
        bool IsPressed{};
        std::optional<bool> HasBorder;
        bool ShowColumnHeaders{};
        bool IsStriped{};
        bool CanSelect{};

        // Event handlers
        JS::Callback OnClick;
        JS::Callback OnChange;
        JS::Callback OnDraw;
        JS::Callback OnIncrement;
        JS::Callback OnDecrement;
        JS::Callback OnHighlight;

        static CustomWidgetDesc FromJSValue(JSContext* ctx, JSValue desc)
        {
            using namespace JS;

            CustomWidgetDesc result;
            result.Type = ToStdString(ctx, desc, "type");
            result.X = ToInt(ctx, desc, "x");
            result.Y = ToInt(ctx, desc, "y");
            result.Width = ToInt(ctx, desc, "width");
            result.Height = ToInt(ctx, desc, "height");
            result.IsDisabled = ToOptionalBool(ctx, desc, "isDisabled").value_or(false);
            result.IsVisible = ToOptionalBool(ctx, desc, "isVisible").value_or(true);
            result.Name = ToOptionalStdString(ctx, desc, "name").value_or("");
            result.Tooltip = ToOptionalStdString(ctx, desc, "tooltip").value_or("");
            if (result.Type == "button")
            {
                ScopedValue jsImage = GetPropertyStr(ctx, desc, "image");
                if (JS_IsString(jsImage.get()) || JS_IsNumber(jsImage.get()))
                {
                    result.Image = ImageId(ImageFromJSValue(ctx, jsImage.get()));
                }
                else
                {
                    result.Text = ToOptionalStdString(ctx, desc, "text").value_or("");
                }
                result.IsPressed = ToOptionalBool(ctx, desc, "isPressed").value_or(false);
                result.OnClick = ToCallback(ctx, desc, "onClick");
            }
            else if (result.Type == "checkbox")
            {
                result.Text = ToOptionalStdString(ctx, desc, "text").value_or("");
                result.IsChecked = ToOptionalBool(ctx, desc, "isChecked").value_or(false);
                result.OnChange = ToCallback(ctx, desc, "onChange");
            }
            else if (result.Type == "colourpicker")
            {
                auto colour = ToOptionalInt(ctx, desc, "colour").value_or(0);
                if (colour < kColourNumTotal)
                {
                    result.Colour = static_cast<Drawing::Colour>(colour);
                }
                result.OnChange = ToCallback(ctx, desc, "onChange");
            }
            else if (result.Type == "custom")
            {
                result.OnDraw = ToCallback(ctx, desc, "onDraw");
            }
            else if (result.Type == "dropdown")
            {
                IterateArray(ctx, desc, "items", [&result](JSContext* ctx2, JSValue val) {
                    result.Items.push_back(ToStdString(ctx2, val));
                });
                result.SelectedIndex = ToOptionalInt(ctx, desc, "selectedIndex").value_or(0);
                result.OnChange = ToCallback(ctx, desc, "onChange");
            }
            else if (result.Type == "groupbox")
            {
                result.Text = ToOptionalStdString(ctx, desc, "text").value_or("");
            }
            else if (result.Type == "label")
            {
                result.Text = ToOptionalStdString(ctx, desc, "text").value_or("");
                if (ToOptionalStdString(ctx, desc, "textAlign") == "centred")
                {
                    result.TextAlign = TextAlignment::centre;
                }
            }
            else if (result.Type == "listview")
            {
                ScopedValue cols = GetPropertyStr(ctx, desc, "columns");
                ScopedValue items = GetPropertyStr(ctx, desc, "items");
                ScopedValue selected = GetPropertyStr(ctx, desc, "selectedCell");
                ScopedValue scrollbars = GetPropertyStr(ctx, desc, "scrollbars");
                result.ListViewColumns = ListViewColumnVecFromJS(ctx, cols.get());
                result.ListViewItems = ListViewItemVecFromJS(ctx, items.get());
                result.SelectedCell = RowColumnFromJS(ctx, selected.get());
                result.ShowColumnHeaders = ToOptionalBool(ctx, desc, "showColumnHeaders").value_or(false);
                result.IsStriped = ToOptionalBool(ctx, desc, "isStriped").value_or(false);
                result.OnClick = ToCallback(ctx, desc, "onClick");
                result.OnHighlight = ToCallback(ctx, desc, "onHighlight");
                result.CanSelect = ToOptionalBool(ctx, desc, "canSelect").value_or(false);
                if (JS_IsUndefined(scrollbars.get()))
                    result.Scrollbars = ScrollbarType::vertical;
                else
                    result.Scrollbars = ScrollbarTypeFromJS(ctx, scrollbars.get());
            }
            else if (result.Type == "spinner")
            {
                result.Text = ToOptionalStdString(ctx, desc, "text").value_or("");
                result.OnIncrement = ToCallback(ctx, desc, "onIncrement");
                result.OnDecrement = ToCallback(ctx, desc, "onDecrement");
                result.OnClick = ToCallback(ctx, desc, "onClick");
            }
            else if (result.Type == "textbox")
            {
                result.Text = ToOptionalStdString(ctx, desc, "text").value_or("");
                result.MaxLength = ToOptionalInt(ctx, desc, "maxLength").value_or(32);
                result.OnChange = ToCallback(ctx, desc, "onChange");
            }
            result.HasBorder = ToOptionalBool(ctx, desc, "border");
            return result;
        }
    };

    struct CustomTabDesc
    {
        ImageId imageFrameBase;
        uint32_t imageFrameCount;
        uint32_t imageFrameDuration;
        ScreenCoordsXY offset;
        std::vector<CustomWidgetDesc> Widgets;

        static CustomTabDesc FromJSValue(JSContext* ctx, JSValue desc)
        {
            using namespace JS;

            CustomTabDesc result;
            ScopedValue jsImage = GetPropertyStr(ctx, desc, "image");
            if (JS_IsString(jsImage.get()) || JS_IsNumber(jsImage.get()))
            {
                result.imageFrameBase = ImageId(ImageFromJSValue(ctx, jsImage.get()));
                result.imageFrameCount = 0;
                result.imageFrameDuration = 0;
            }
            else if (JS_IsObject(jsImage.get()))
            {
                result.imageFrameBase = ImageId(ToInt64(ctx, jsImage.get(), "frameBase"));
                result.imageFrameCount = ToOptionalUint(ctx, jsImage.get(), "frameCount").value_or(0);
                result.imageFrameDuration = ToOptionalUint(ctx, jsImage.get(), "frameDuration").value_or(0);

                auto primaryCol = ToOptionalInt64(ctx, jsImage.get(), "primaryColour");
                if (primaryCol.has_value())
                {
                    result.imageFrameBase = result.imageFrameBase.WithPrimary(static_cast<Colour>(primaryCol.value()));

                    auto secondaryCol = ToOptionalInt64(ctx, jsImage.get(), "secondaryColour");
                    if (secondaryCol.has_value())
                    {
                        result.imageFrameBase = result.imageFrameBase.WithSecondary(static_cast<Colour>(secondaryCol.value()));

                        auto tertiaryCol = ToOptionalInt64(ctx, jsImage.get(), "tertiaryColour");
                        if (tertiaryCol.has_value())
                        {
                            result.imageFrameBase = result.imageFrameBase.WithTertiary(
                                static_cast<Colour>(tertiaryCol.value()));
                        }
                    }
                }

                ScopedValue jsCoord = GetPropertyStr(ctx, jsImage.get(), "offset");
                if (JS_IsObject(jsCoord.get()))
                {
                    result.offset = { ToOptionalInt(ctx, jsCoord.get(), "x").value_or(0),
                                      ToOptionalInt(ctx, jsCoord.get(), "y").value_or(0) };
                }
            }

            IterateArray(ctx, desc, "widgets", [&result](JSContext* ctx2, JSValue x) {
                result.Widgets.push_back(CustomWidgetDesc::FromJSValue(ctx2, x));
            });
            return result;
        }
    };

    struct CustomWindowDesc
    {
        std::string Classification;
        std::optional<int32_t> X;
        std::optional<int32_t> Y;
        ScreenSize size{};
        std::optional<int32_t> MinWidth;
        std::optional<int32_t> MinHeight;
        std::optional<int32_t> MaxWidth;
        std::optional<int32_t> MaxHeight;
        std::string Title;
        std::optional<int32_t> Id;
        std::vector<CustomWidgetDesc> Widgets;
        std::vector<ColourWithFlags> Colours;
        std::vector<CustomTabDesc> Tabs;
        std::optional<int32_t> TabIndex;

        // Event handlers
        JS::Callback OnClose;
        JS::Callback OnUpdate;
        JS::Callback OnTabChange;

        CustomWindowDesc() = default;

        bool IsResizable() const
        {
            return MinWidth || MinHeight || MaxWidth || MaxHeight;
        }

        static CustomWindowDesc FromJSValue(JSContext* ctx, JSValue desc)
        {
            using namespace JS;

            CustomWindowDesc result;
            result.Classification = ToStdString(ctx, desc, "classification");
            result.X = ToOptionalInt(ctx, desc, "x");
            result.Y = ToOptionalInt(ctx, desc, "y");
            result.size.width = ToInt(ctx, desc, "width");
            result.size.height = ToInt(ctx, desc, "height");
            result.MinWidth = ToOptionalInt(ctx, desc, "minWidth");
            result.MaxWidth = ToOptionalInt(ctx, desc, "maxWidth");
            result.MinHeight = ToOptionalInt(ctx, desc, "minHeight");
            result.MaxHeight = ToOptionalInt(ctx, desc, "maxHeight");
            result.Title = ToStdString(ctx, desc, "title");
            result.Id = ToOptionalInt(ctx, desc, "id");
            result.TabIndex = ToOptionalInt(ctx, desc, "tabIndex");

            IterateArray(ctx, desc, "widgets", [&result](JSContext* ctx2, JSValue val) {
                result.Widgets.push_back(CustomWidgetDesc::FromJSValue(ctx2, val));
            });

            IterateArray(ctx, desc, "tabs", [&result](JSContext* ctx2, JSValue x) {
                result.Tabs.push_back(CustomTabDesc::FromJSValue(ctx2, x));
            });

            IterateArray(ctx, desc, "colours", [&result](JSContext* ctx2, JSValue x) {
                ColourWithFlags c = { Colour::black };
                if (!JS_IsNumber(x))
                {
                    throw TypeException(ctx2, "Expected number");
                }
                int32_t xValue = ToInt(ctx2, x);
                uint8_t colour = (xValue & ~kLegacyColourFlagTranslucent) % kColourNumTotal;
                bool isTranslucent = (xValue & kLegacyColourFlagTranslucent);
                c.colour = static_cast<Colour>(colour);
                c.flags.set(ColourFlag::translucent, isTranslucent);
                result.Colours.push_back(c);
            });

            result.OnClose = ToCallback(ctx, desc, "onClose");
            result.OnUpdate = ToCallback(ctx, desc, "onUpdate");
            result.OnTabChange = ToCallback(ctx, desc, "onTabChange");

            return result;
        }
    };

    class CustomWindowInfo
    {
    public:
        std::shared_ptr<Plugin> Owner;
        CustomWindowDesc Desc;
        std::vector<Widget> Widgets;
        std::vector<size_t> WidgetIndexMap;
        std::vector<CustomListView> ListViews;

        CustomWindowInfo(std::shared_ptr<Plugin> owner, const CustomWindowDesc& desc)
            : Owner(owner)
            , Desc(desc)
        {
        }

        CustomWindowInfo(const CustomWindowInfo&) = delete;

        const CustomWidgetDesc* GetCustomWidgetDesc(WindowBase* w, size_t widgetIndex) const
        {
            if (widgetIndex < WidgetIndexMap.size())
            {
                auto widgetDescIndex = WidgetIndexMap[widgetIndex];
                if (widgetDescIndex < Desc.Widgets.size())
                {
                    return &Desc.Widgets[widgetDescIndex];
                }

                auto page = static_cast<size_t>(w->page);
                if (Desc.Tabs.size() > page)
                {
                    auto& widgets = Desc.Tabs[page].Widgets;
                    auto tabWidgetIndex = widgetDescIndex - Desc.Widgets.size();
                    if (tabWidgetIndex < widgets.size())
                    {
                        return &widgets[tabWidgetIndex];
                    }
                }
            }
            return nullptr;
        }

        CustomWidgetDesc* GetCustomWidgetDesc(WindowBase* w, size_t widgetIndex)
        {
            return const_cast<CustomWidgetDesc*>(std::as_const(*this).GetCustomWidgetDesc(w, widgetIndex));
        }
    };

    class CustomWindow;
    static CustomWindowInfo& GetInfo(CustomWindow* w);
    static void InvokeEventHandler(const std::shared_ptr<Plugin>& owner, const JS::Callback& jsCallback);
    static void InvokeEventHandler(
        const std::shared_ptr<Plugin>& owner, const JS::Callback& jsCallback, const std::vector<JSValue>& args);

    class CustomWindow final : public Window
    {
    private:
        static WindowNumber _nextWindowNumber;
        CustomWindowInfo _info;

    public:
        CustomWindow(std::shared_ptr<Plugin> owner, const CustomWindowDesc& desc)
            : _info(owner, desc)
        {
        }

        void onOpen() override
        {
            number = GetNewWindowNumber();

            // Set window tab
            page = _info.Desc.TabIndex.value_or(0);

            // Set window colours
            colours[0] = Colour::grey;
            colours[1] = Colour::grey;
            colours[2] = Colour::grey;
            auto numColours = std::min(std::size(colours), std::size(_info.Desc.Colours));
            for (size_t i = 0; i < numColours; i++)
            {
                colours[i] = _info.Desc.Colours[i];
            }

            if (_info.Desc.IsResizable())
            {
                minWidth = _info.Desc.MinWidth.value_or(0);
                minHeight = _info.Desc.MinHeight.value_or(0);
                maxWidth = _info.Desc.MaxWidth.value_or(kMaxWindowSize.width);
                maxHeight = _info.Desc.MaxHeight.value_or(kMaxWindowSize.height);
            }
            RefreshWidgets();
        }

        void onClose() override
        {
            InvokeEventHandler(_info.Owner, _info.Desc.OnClose);
        }

        void onResize() override
        {
            if (width < minWidth)
            {
                invalidate();
                width = minWidth;
            }
            if (height < minHeight)
            {
                invalidate();
                height = minHeight;
            }
            UpdateViewport();
        }

        void onUpdate() override
        {
            if (_info.Desc.Tabs.size() > static_cast<size_t>(page))
            {
                const auto& tab = _info.Desc.Tabs[page];
                if (tab.imageFrameCount != 0)
                {
                    currentFrame++;
                    if (currentFrame >= tab.imageFrameCount * tab.imageFrameDuration)
                    {
                        currentFrame = 0;
                    }

                    invalidateWidget(WIDX_TAB_0 + this->page);
                }
            }

            InvokeEventHandler(_info.Owner, _info.Desc.OnUpdate);

            // Since the plugin may alter widget positions and sizes during an update event,
            // we need to force an update for all list view scrollbars
            WidgetIndex widgetIndex = 0;
            for (auto& widget : widgets)
            {
                if (widget.type == WidgetType::scroll)
                {
                    widgetScrollUpdateThumbs(*this, widgetIndex);
                }
                if (widget.type == WidgetType::textBox)
                {
                    if (const auto* currentTextBox = GetCurrentTextBox(); currentTextBox != nullptr)
                    {
                        if (currentTextBox->window.identifies(*this) && currentTextBox->widgetIndex == widgetIndex)
                        {
                            WindowUpdateTextboxCaret();
                            GetWindowManager()->InvalidateWidget(*this, widgetIndex);
                        }
                    }
                }
                widgetIndex++;
            }

            UpdateViewport();
        }

        void onPrepareDraw() override
        {
            auto& closeButton = widgets[WIDX_CLOSE];
            bool translucent = colours[closeButton.colour].flags.has(ColourFlag::translucent);
            if (Config::Get().interface.enlargedUi)
                closeButton.string = !translucent ? kCloseBoxStringBlackLarge : kCloseBoxStringWhiteLarge;
            else
                closeButton.string = !translucent ? kCloseBoxStringBlackNormal : kCloseBoxStringWhiteNormal;

            // Having the content panel visible for transparent windows makes the borders darker than they should be
            // For now just hide it if there are no tabs and the window is not resizable
            auto numTabs = _info.Desc.Tabs.size();
            if (canBeResized() || numTabs != 0)
            {
                widgets[WIDX_CONTENT_PANEL].flags.unset(WidgetFlag::isHidden);
            }
            else
            {
                widgets[WIDX_CONTENT_PANEL].flags.set(WidgetFlag::isHidden);
            }

            SetPressedTab();

            const auto& desc = _info.Desc;
            widgets[WIDX_TITLE].setString(desc.Title.c_str());

            size_t scrollIndex = 0;
            for (const auto& widget : widgets)
            {
                if (widget.type == WidgetType::scroll)
                {
                    auto& listView = _info.ListViews[scrollIndex];
                    auto wwidth = widget.width() - 2;
                    auto wheight = widget.height() - 2;
                    if (listView.GetScrollbars() == ScrollbarType::horizontal
                        || listView.GetScrollbars() == ScrollbarType::both)
                    {
                        wheight -= kScrollBarWidth + 1;
                    }
                    if (listView.GetScrollbars() == ScrollbarType::vertical || listView.GetScrollbars() == ScrollbarType::both)
                    {
                        wwidth -= kScrollBarWidth + 1;
                    }
                    listView.Resize({ wwidth, wheight });
                    scrollIndex++;
                }
            }
        }

        void onDraw(Drawing::RenderTarget& rt) override
        {
            WindowDrawWidgets(*this, rt);
            DrawTabImages(rt);
            if (viewport != nullptr)
            {
                auto widgetIndex = GetViewportWidgetIndex();
                if (widgetIsVisible(*this, widgetIndex.value_or(false)))
                {
                    WindowDrawViewport(rt, *this);
                }
            }
        }

        void onDrawWidget(WidgetIndex widgetIndex, RenderTarget& rt) override
        {
            const auto& widget = widgets[widgetIndex];
            const auto widgetDesc = _info.GetCustomWidgetDesc(this, widgetIndex);
            if (widgetDesc != nullptr && widgetDesc->Type == "custom")
            {
                auto& onDraw = widgetDesc->OnDraw;
                if (onDraw.IsValid())
                {
                    RenderTarget widgetRT;
                    if (ClipRenderTarget(
                            widgetRT, rt, { windowPos.x + widget.left, windowPos.y + widget.top }, widget.width() - 1,
                            widget.height() - 1))
                    {
                        using namespace JS;
                        auto ctx = onDraw.context;
                        try
                        {
                            ScopedValue jsWidget(ctx, gScWidget.New(ctx, this, widgetIndex));
                            ScopedValue gfx(ctx, gScGraphicsContext.New(ctx, widgetRT));
                            auto& scriptEngine = GetContext()->GetScriptEngine();
                            // Let ScopedValue throw the exception if it fails
                            ScopedValue result(
                                ctx,
                                scriptEngine.ExecutePluginCall(
                                    _info.Owner, onDraw.callback, jsWidget.get(), { gfx.get() }, false, true, true));
                        }
                        catch (const Exception& e)
                        {
                            GetContext()->WriteErrorLine(Stringify(ctx, e.extract(ctx).get()));
                        }
                    }
                }
            }
            else
            {
                Window::onDrawWidget(widgetIndex, rt);
            }
        }

        void onMouseUp(WidgetIndex widgetIndex) override
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                {
                    auto* windowMgr = GetWindowManager();
                    windowMgr->Close(*this);
                    break;
                }
                default:
                {
                    if (widgetIndex >= WIDX_TAB_0
                        && widgetIndex < static_cast<WidgetIndex>(WIDX_TAB_0 + _info.Desc.Tabs.size()))
                    {
                        ChangeTab(widgetIndex - WIDX_TAB_0);
                        break;
                    }

                    const auto widgetDesc = _info.GetCustomWidgetDesc(this, widgetIndex);
                    if (widgetDesc != nullptr)
                    {
                        if (widgetDesc->Type == "button")
                        {
                            InvokeEventHandler(_info.Owner, widgetDesc->OnClick);
                        }
                        else if (widgetDesc->Type == "checkbox")
                        {
                            auto& widget = widgets[widgetIndex];
                            widget.flags.flip(WidgetFlag::isPressed);
                            bool isChecked = widget.flags.has(WidgetFlag::isPressed);

                            widgetSetCheckboxValue(*this, widgetIndex, isChecked);

                            std::vector<JSValue> args;
                            args.push_back(JS_NewBool(widgetDesc->OnChange.context, isChecked));
                            InvokeEventHandler(_info.Owner, widgetDesc->OnChange, args);
                        }
                        else if (widgetDesc->Type == "spinner")
                        {
                            auto& widget = widgets[widgetIndex];
                            if (widget.text != STR_NUMERIC_DOWN && widget.text != STR_NUMERIC_UP)
                            {
                                InvokeEventHandler(_info.Owner, widgetDesc->OnClick);
                            }
                        }
                    }
                    break;
                }
            }
        }

        void onMouseDown(WidgetIndex widgetIndex) override
        {
            auto* widget = &widgets[widgetIndex];
            const auto widgetDesc = _info.GetCustomWidgetDesc(this, widgetIndex);
            if (widgetDesc != nullptr)
            {
                if (widgetDesc->Type == "colourpicker")
                {
                    WindowDropdownShowColour(this, widget, colours[widget->colour], widgetDesc->Colour);
                }
                else if (widgetDesc->Type == "dropdown")
                {
                    widget--;
                    auto selectedIndex = widgetDesc->SelectedIndex;
                    const auto& items = widgetDesc->Items;
                    const auto numItems = std::min<size_t>(items.size(), Dropdown::kItemsMaxSize);
                    for (size_t i = 0; i < numItems; i++)
                    {
                        gDropdown.items[i] = Dropdown::MenuLabel(items[i].c_str());
                    }
                    WindowDropdownShowTextCustomWidth(
                        { windowPos.x + widget->left, windowPos.y + widget->top }, widget->height(), colours[widget->colour], 0,
                        {}, numItems, widget->width() - 4);

                    if (selectedIndex >= 0 && selectedIndex < static_cast<int32_t>(numItems))
                        gDropdown.items[selectedIndex].setChecked(true);
                }
                else if (widgetDesc->Type == "spinner")
                {
                    if (widget->text == STR_NUMERIC_DOWN)
                    {
                        InvokeEventHandler(_info.Owner, widgetDesc->OnDecrement);
                    }
                    else if (widget->text == STR_NUMERIC_UP)
                    {
                        InvokeEventHandler(_info.Owner, widgetDesc->OnIncrement);
                    }
                }
                else if (widgetDesc->Type == "textbox")
                {
                    WindowStartTextbox(*this, widgetIndex, widgetDesc->Text, widgetDesc->MaxLength + 1);
                }
            }
        }

        void onDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex) override
        {
            if (dropdownIndex == -1)
                return;

            auto widgetDesc = _info.GetCustomWidgetDesc(this, widgetIndex);
            if (widgetDesc != nullptr)
            {
                if (widgetDesc->Type == "colourpicker")
                {
                    UpdateWidgetColour(this, widgetIndex, ColourDropDownIndexToColour(dropdownIndex));
                }
                else if (widgetDesc->Type == "dropdown")
                {
                    UpdateWidgetSelectedIndex(this, widgetIndex - 1, dropdownIndex);
                }
            }
        }

        void onTextInput(WidgetIndex widgetIndex, std::string_view text) override
        {
            auto widgetDesc = _info.GetCustomWidgetDesc(this, widgetIndex);
            if (widgetDesc != nullptr)
            {
                if (widgetDesc->Type == "textbox")
                {
                    UpdateWidgetText(this, widgetIndex, text);

                    std::vector<JSValue> args;
                    std::string textStr(text);
                    args.push_back(JS::NewString(widgetDesc->OnChange.context, textStr).release());
                    InvokeEventHandler(_info.Owner, widgetDesc->OnChange, args);
                }
            }
        }

        ScreenSize onScrollGetSize(int32_t scrollIndex) override
        {
            if (scrollIndex < static_cast<int32_t>(_info.ListViews.size()))
            {
                auto size = _info.ListViews[scrollIndex].GetSize();
                return { size.width, size.height };
            }
            return {};
        }

        void onScrollMouseDown(int32_t scrollIndex, const ScreenCoordsXY& screenCoords) override
        {
            if (scrollIndex < static_cast<int32_t>(_info.ListViews.size()))
            {
                _info.ListViews[scrollIndex].MouseDown(screenCoords);
            }
        }

        void onScrollMouseDrag(int32_t scrollIndex, const ScreenCoordsXY& screenCoords) override
        {
            if (scrollIndex < static_cast<int32_t>(_info.ListViews.size()))
            {
                _info.ListViews[scrollIndex].MouseOver(screenCoords, true);
            }
        }

        void onScrollMouseOver(int32_t scrollIndex, const ScreenCoordsXY& screenCoords) override
        {
            if (scrollIndex < static_cast<int32_t>(_info.ListViews.size()))
            {
                _info.ListViews[scrollIndex].MouseOver(screenCoords, false);
            }
        }

        void onScrollDraw(int32_t scrollIndex, RenderTarget& rt) override
        {
            if (scrollIndex < static_cast<int32_t>(_info.ListViews.size()))
            {
                _info.ListViews[scrollIndex].Paint(this, rt, &scrolls[scrollIndex]);
            }
        }

        void ChangeTab(size_t tabIndex)
        {
            if (page == static_cast<int16_t>(tabIndex) && !widgets.empty())
                return;

            page = static_cast<int16_t>(tabIndex);
            currentFrame = 0;
            RefreshWidgets();

            invalidate();
            onResize();
            onPrepareDraw();
            WindowInitScrollWidgets(*this);
            invalidate();

            InvokeEventHandler(_info.Owner, _info.Desc.OnTabChange);
        }

        const CustomWindowInfo& getInfo() const
        {
            return _info;
        }
        CustomWindowInfo& getInfo()
        {
            return _info;
        }

    private:
        std::optional<WidgetIndex> GetViewportWidgetIndex()
        {
            WidgetIndex widgetIndex = 0;
            for (auto& widget : widgets)
            {
                if (widget.type == WidgetType::viewport)
                {
                    return widgetIndex;
                }
                widgetIndex++;
            }
            return std::nullopt;
        }

        void UpdateViewport()
        {
            auto viewportWidgetIndex = GetViewportWidgetIndex();
            if (viewportWidgetIndex)
            {
                auto viewportWidget = &widgets[*viewportWidgetIndex];
                auto widgetInfo = _info.GetCustomWidgetDesc(this, *viewportWidgetIndex);
                if (widgetInfo != nullptr)
                {
                    auto left = windowPos.x + viewportWidget->left + 1;
                    auto top = windowPos.y + viewportWidget->top + 1;
                    auto wwidth = viewportWidget->width() - 2;
                    auto wheight = viewportWidget->height() - 2;
                    if (viewport == nullptr)
                    {
                        ViewportCreate(*this, { left, top }, wwidth, wheight, Focus(CoordsXYZ(0, 0, 0)));
                        flags |= WindowFlag::noScrolling;
                        invalidate();
                    }
                    else
                    {
                        if (viewport->pos.x != left || viewport->pos.y != top || viewport->width != wwidth
                            || viewport->height != wheight)
                        {
                            viewport->pos.x = left;
                            viewport->pos.y = top;
                            viewport->width = wwidth;
                            viewport->height = wheight;
                            invalidate();
                        }
                    }
                }
                else
                {
                    removeViewport();
                }
            }
            else
            {
                removeViewport();
            }
        }

        void SetPressedTab()
        {
            auto numTabs = _info.Desc.Tabs.size();
            if (numTabs != 0)
            {
                for (size_t i = 0; i < numTabs; i++)
                {
                    setWidgetPressed(static_cast<WidgetIndex>(WIDX_TAB_0 + i), false);
                }
                setWidgetPressed(WIDX_TAB_0 + page, true);
            }
        }

        void DrawTabImages(RenderTarget& rt)
        {
            const auto& tabs = _info.Desc.Tabs;
            size_t tabIndex = 0;
            for (const auto& tab : tabs)
            {
                auto widgetIndex = static_cast<WidgetIndex>(WIDX_TAB_0 + tabIndex);
                auto widget = &widgets[widgetIndex];
                if (widgetIsVisible(*this, widgetIndex))
                {
                    auto leftTop = windowPos + tab.offset + ScreenCoordsXY{ widget->left, widget->top };
                    auto image = tab.imageFrameBase;
                    if (static_cast<size_t>(page) == tabIndex && tab.imageFrameDuration != 0 && tab.imageFrameCount != 0)
                    {
                        auto frame = currentFrame / tab.imageFrameDuration;
                        auto imageOffset = frame % tab.imageFrameCount;
                        image = image.WithIndex(image.GetIndex() + imageOffset);
                    }
                    GfxDrawSprite(rt, image, leftTop);
                }
                tabIndex++;
            }
        }

        void RefreshWidgets()
        {
            auto& widgetList = _info.Widgets;

            widgetList.clear();
            _info.WidgetIndexMap.clear();
            _info.ListViews.clear();

            // Add default widgets (window shim)
            widgetList.insert(widgetList.begin(), std::begin(CustomDefaultWidgets), std::end(CustomDefaultWidgets));
            for (size_t i = 0; i < widgetList.size(); i++)
            {
                _info.WidgetIndexMap.push_back(std::numeric_limits<size_t>::max());
            }

            // Add window tabs
            if (!_info.Desc.Tabs.empty())
            {
                widgetList[WIDX_CONTENT_PANEL].top = kTabBarHeight;
            }
            for (size_t tabDescIndex = 0; tabDescIndex < _info.Desc.Tabs.size(); tabDescIndex++)
            {
                ScreenCoordsXY origin = { static_cast<int16_t>(3 + (tabDescIndex * 31)), 17 };
                Widgets::Tab widget{ origin };
                widgetList.push_back(widget);
                _info.WidgetIndexMap.push_back(std::numeric_limits<size_t>::max());
            }

            // Add custom widgets
            auto totalWidgets = _info.Desc.Widgets.size();
            auto tabWidgetsOffset = totalWidgets;
            if (!_info.Desc.Tabs.empty())
            {
                totalWidgets += _info.Desc.Tabs[page].Widgets.size();
            }
            for (size_t widgetDescIndex = 0; widgetDescIndex < totalWidgets; widgetDescIndex++)
            {
                const auto& widgetDesc = widgetDescIndex < _info.Desc.Widgets.size()
                    ? _info.Desc.Widgets[widgetDescIndex]
                    : _info.Desc.Tabs[page].Widgets[widgetDescIndex - tabWidgetsOffset];
                auto preWidgetSize = widgetList.size();
                CreateWidget(widgetList, widgetDesc);
                auto numWidgetsAdded = widgetList.size() - preWidgetSize;
                for (size_t i = 0; i < numWidgetsAdded; i++)
                {
                    _info.WidgetIndexMap.push_back(widgetDescIndex);
                }

                if (widgetDesc.Type == "listview")
                {
                    CustomListView listView(this, _info.ListViews.size());
                    listView.Owner = _info.Owner;
                    listView.SetScrollbars(widgetDesc.Scrollbars, true);
                    listView.SetColumns(widgetDesc.ListViewColumns, true);
                    listView.SetItems(widgetDesc.ListViewItems, true);
                    listView.SelectedCell = widgetDesc.SelectedCell;
                    listView.ShowColumnHeaders = widgetDesc.ShowColumnHeaders;
                    listView.IsStriped = widgetDesc.IsStriped;
                    listView.OnClick = widgetDesc.OnClick;
                    listView.OnHighlight = widgetDesc.OnHighlight;
                    listView.CanSelect = widgetDesc.CanSelect;
                    _info.ListViews.push_back(std::move(listView));
                }
            }

            setWidgets(widgetList);

            WindowInitScrollWidgets(*this);
            UpdateViewport();
        }

        static void CreateWidget(std::vector<Widget>& widgetList, const CustomWidgetDesc& desc)
        {
            ScreenCoordsXY origin = { desc.X, desc.Y };
            ScreenSize size = { desc.Width, desc.Height };
            Widget widget;
            if (desc.Type == "checkbox")
                widget = Widgets::Checkbox{ origin, size, WindowColour::secondary };
            else
                widget = Widget(origin, size, WidgetType::empty, WindowColour::secondary, kStringIdNone, kStringIdNone);

            widget.sztooltip = const_cast<utf8*>(desc.Tooltip.c_str());
            widget.flags.set(WidgetFlag::tooltipIsString);
            if (desc.IsDisabled)
                widget.flags.set(WidgetFlag::isDisabled);
            if (!desc.IsVisible)
                widget.flags.set(WidgetFlag::isHidden);

            if (desc.Type == "button")
            {
                if (desc.Image.HasValue())
                {
                    // When the border is not specified, flatBtn lets the theme decide whether to draw one.
                    if (!desc.HasBorder.has_value())
                        widget.type = WidgetType::flatBtn;
                    else
                        widget.type = *desc.HasBorder ? WidgetType::imgBtn : WidgetType::hiddenButton;
                    widget.image = desc.Image;
                }
                else
                {
                    widget.type = WidgetType::button;
                    widget.setString(desc.Text.c_str());
                }
                if (desc.IsPressed)
                {
                    widget.flags.set(WidgetFlag::isPressed);
                }
                widgetList.push_back(widget);
            }
            else if (desc.Type == "checkbox")
            {
                widget.type = WidgetType::checkbox;
                widget.string = const_cast<utf8*>(desc.Text.c_str());
                widget.flags.set(WidgetFlag::textIsString);
                if (desc.IsChecked)
                {
                    widget.flags.set(WidgetFlag::isPressed);
                }
                widgetList.push_back(widget);
            }
            else if (desc.Type == "colourpicker")
            {
                widget.type = WidgetType::colourBtn;
                widget.image = getColourButtonImage(desc.Colour);
                widgetList.push_back(widget);
            }
            else if (desc.Type == "custom")
            {
                widget.type = WidgetType::custom;
                widgetList.push_back(widget);
            }
            else if (desc.Type == "dropdown")
            {
                widget.type = WidgetType::dropdownMenu;
                if (desc.SelectedIndex >= 0 && static_cast<size_t>(desc.SelectedIndex) < desc.Items.size())
                {
                    widget.setString(desc.Items[desc.SelectedIndex].c_str());
                }
                else
                {
                    widget.setString("");
                }
                widgetList.push_back(widget);

                // Add the dropdown button
                widget = {};
                widget.type = WidgetType::button;
                widget.colour = 1;
                widget.left = desc.X + desc.Width - 12;
                widget.right = desc.X + desc.Width - 2;
                widget.top = desc.Y + 1;
                widget.bottom = desc.Y + desc.Height - 2;
                widget.text = STR_DROPDOWN_GLYPH;
                widget.tooltip = kStringIdNone;
                if (desc.IsDisabled)
                    widget.flags.set(WidgetFlag::isDisabled);
                if (!desc.IsVisible)
                    widget.flags.set(WidgetFlag::isHidden);
                widgetList.push_back(widget);
            }
            else if (desc.Type == "groupbox")
            {
                widget.type = WidgetType::groupbox;
                widget.string = const_cast<utf8*>(desc.Text.c_str());
                widget.flags.set(WidgetFlag::textIsString);
                widgetList.push_back(widget);
            }
            else if (desc.Type == "label")
            {
                widget.type = WidgetType::label;
                widget.setString(desc.Text.c_str());
                if (desc.TextAlign == TextAlignment::centre)
                {
                    widget.type = WidgetType::labelCentred;
                }
                widgetList.push_back(widget);
            }
            else if (desc.Type == "listview")
            {
                widget.type = WidgetType::scroll;
                widget.content = 0;
                if (desc.Scrollbars == ScrollbarType::horizontal)
                    widget.content = SCROLL_HORIZONTAL;
                else if (desc.Scrollbars == ScrollbarType::vertical)
                    widget.content = SCROLL_VERTICAL;
                else if (desc.Scrollbars == ScrollbarType::both)
                    widget.content = SCROLL_BOTH;
                widgetList.push_back(widget);
            }
            else if (desc.Type == "spinner")
            {
                widget.type = WidgetType::spinner;
                widget.string = const_cast<utf8*>(desc.Text.c_str());
                widget.flags.set(WidgetFlag::textIsString);
                widgetList.push_back(widget);

                // Add the increment button
                widget = {};
                widget.type = WidgetType::button;
                widget.colour = 1;
                widget.left = desc.X + desc.Width - 13;
                widget.right = widget.left + 11;
                widget.top = desc.Y + 1;
                widget.bottom = desc.Y + desc.Height - 2;
                widget.text = STR_NUMERIC_UP;
                widget.tooltip = kStringIdNone;
                if (desc.IsDisabled)
                    widget.flags.set(WidgetFlag::isDisabled);
                if (!desc.IsVisible)
                    widget.flags.set(WidgetFlag::isHidden);
                widget.flags.set(WidgetFlag::isHoldable);
                widgetList.push_back(widget);

                // Add the decrement button
                widget.left = desc.X + desc.Width - 26;
                widget.right = widget.left + 12;
                widget.text = STR_NUMERIC_DOWN;
                widgetList.push_back(widget);
            }
            else if (desc.Type == "textbox")
            {
                widget.type = WidgetType::textBox;
                widget.setString(desc.Text.c_str());
                widgetList.push_back(widget);
            }
            else if (desc.Type == "viewport")
            {
                widget.type = WidgetType::viewport;
                widget.text = kStringIdNone;
                widgetList.push_back(widget);
            }
        }

        static WindowNumber GetNewWindowNumber()
        {
            auto result = _nextWindowNumber++;
            auto* windowMgr = GetWindowManager();
            while (windowMgr->FindByNumber(WindowClass::custom, result) != nullptr)
            {
                result++;
            }
            return result;
        }
    };

    WindowNumber CustomWindow::_nextWindowNumber;

    WindowBase* WindowCustomOpen(JSContext* ctx, std::shared_ptr<Plugin> owner, JSValue descVal)
    {
        auto desc = CustomWindowDesc::FromJSValue(ctx, descVal);
        WindowFlags windowFlags = { WindowFlag::resizable, WindowFlag::transparent };
        auto* windowMgr = GetWindowManager();

        CustomWindow* window{};
        if (desc.X && desc.Y)
        {
            window = windowMgr->Create<CustomWindow>(
                WindowClass::custom, { *desc.X, *desc.Y }, desc.size, windowFlags, owner, desc);
        }
        else
        {
            window = windowMgr->Create<CustomWindow>(WindowClass::custom, desc.size, windowFlags, owner, desc);
        }
        return window;
    }

    static CustomWindowInfo& GetInfo(CustomWindow* w)
    {
        return w->getInfo();
    }

    static void InvokeEventHandler(const std::shared_ptr<Plugin>& owner, const JS::Callback& jsCallback)
    {
        std::vector<JSValue> args;
        InvokeEventHandler(owner, jsCallback, args);
    }

    static void InvokeEventHandler(
        const std::shared_ptr<Plugin>& owner, const JS::Callback& jsCallback, const std::vector<JSValue>& args)
    {
        auto& scriptEngine = GetContext()->GetScriptEngine();
        scriptEngine.ExecutePluginCall(owner, jsCallback.callback, args, false);
    }

    std::string GetWindowTitle(WindowBase* w)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            return customInfo.Desc.Title;
        }
        return {};
    }

    void UpdateWindowTitle(WindowBase* w, std::string_view value)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            customInfo.Desc.Title = value;
        }
    }

    void UpdateWindowTab(WindowBase* w, int32_t tabIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            if (tabIndex >= 0 && tabIndex < static_cast<int32_t>(customInfo.Desc.Tabs.size()))
            {
                static_cast<CustomWindow*>(w)->ChangeTab(tabIndex);
            }
        }
    }

    void UpdateWidgetText(WindowBase* w, WidgetIndex widgetIndex, std::string_view value)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                customWidgetInfo->Text = value;
                w->widgets[widgetIndex].string = customWidgetInfo->Text.data();

                auto* windowMgr = GetWindowManager();
                windowMgr->InvalidateWidget(*w, widgetIndex);
            }
        }
    }

    void UpdateWidgetItems(WindowBase* w, WidgetIndex widgetIndex, const std::vector<std::string>& items)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                customWidgetInfo->Items = items;
                UpdateWidgetSelectedIndex(w, widgetIndex, customWidgetInfo->SelectedIndex);
            }
        }
    }

    void UpdateWidgetColour(WindowBase* w, WidgetIndex widgetIndex, Colour colour)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                auto& widget = w->widgets[widgetIndex];

                auto lastColour = customWidgetInfo->Colour;
                if (lastColour != colour && colourIsValid(colour))
                {
                    customWidgetInfo->Colour = colour;
                    widget.image = getColourButtonImage(colour);

                    auto* windowMgr = GetWindowManager();
                    windowMgr->InvalidateWidget(*w, widgetIndex);

                    std::vector<JSValue> args;
                    args.push_back(JS_NewInt32(customWidgetInfo->OnChange.context, EnumValue(colour)));
                    InvokeEventHandler(customInfo.Owner, customWidgetInfo->OnChange, args);
                }
            }
        }
    }

    void UpdateWidgetSelectedIndex(WindowBase* w, WidgetIndex widgetIndex, int32_t selectedIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                auto& widget = w->widgets[widgetIndex];

                auto lastSelectedIndex = customWidgetInfo->SelectedIndex;
                if (customWidgetInfo->Items.empty())
                {
                    selectedIndex = -1;
                }
                else
                {
                    if (selectedIndex < 0 || static_cast<size_t>(selectedIndex) >= customWidgetInfo->Items.size())
                    {
                        selectedIndex = 0;
                    }
                }

                if (selectedIndex == -1)
                {
                    widget.string = const_cast<utf8*>("");
                }
                else
                {
                    widget.string = const_cast<utf8*>(customWidgetInfo->Items[selectedIndex].c_str());
                }
                customWidgetInfo->SelectedIndex = selectedIndex;

                auto* windowMgr = GetWindowManager();
                windowMgr->InvalidateWidget(*w, widgetIndex);

                if (lastSelectedIndex != selectedIndex)
                {
                    std::vector<JSValue> args;
                    args.push_back(JS_NewInt32(customWidgetInfo->OnChange.context, selectedIndex));
                    InvokeEventHandler(customInfo.Owner, customWidgetInfo->OnChange, args);
                }
            }
        }
    }

    std::vector<std::string> GetWidgetItems(WindowBase* w, WidgetIndex widgetIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                return customWidgetInfo->Items;
            }
        }
        return {};
    }

    Colour GetWidgetColour(WindowBase* w, WidgetIndex widgetIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                return customWidgetInfo->Colour;
            }
        }
        return Colour::black;
    }

    int32_t GetWidgetSelectedIndex(WindowBase* w, WidgetIndex widgetIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                return customWidgetInfo->SelectedIndex;
            }
        }
        return -1;
    }

    WindowBase* FindCustomWindowByClassification(std::string_view classification)
    {
        for (const auto& w : gWindowList)
        {
            if (w->classification == WindowClass::custom)
            {
                const auto& customInfo = GetInfo(static_cast<CustomWindow*>(w.get()));
                if (customInfo.Desc.Classification == classification)
                {
                    return w.get();
                }
            }
        }
        return nullptr;
    }

    std::optional<WidgetIndex> FindWidgetIndexByName(WindowBase* w, std::string_view name)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            for (size_t i = 0; i < customInfo.Widgets.size(); i++)
            {
                auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, i);
                if (customWidgetInfo != nullptr)
                {
                    if (customWidgetInfo->Name == name)
                    {
                        return static_cast<WidgetIndex>(i);
                    }
                }
            }
        }
        return std::nullopt;
    }

    std::string GetWidgetName(WindowBase* w, WidgetIndex widgetIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            const auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                return customWidgetInfo->Name;
            }
        }
        return {};
    }

    void SetWidgetName(WindowBase* w, WidgetIndex widgetIndex, std::string_view name)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                customWidgetInfo->Name = std::string(name);
            }
        }
    }

    std::string GetWidgetTooltip(WindowBase* w, WidgetIndex widgetIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            const auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                return customWidgetInfo->Tooltip;
            }
        }
        return {};
    }

    void SetWidgetTooltip(WindowBase* w, WidgetIndex widgetIndex, std::string_view tooltip)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                customWidgetInfo->Tooltip = std::string(tooltip);
            }
        }
    }

    CustomListView* GetCustomListView(WindowBase* w, WidgetIndex widgetIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& info = GetInfo(static_cast<CustomWindow*>(w));
            auto scrollIndex = WindowGetScrollDataIndex(*w, widgetIndex);
            if (scrollIndex < static_cast<int32_t>(info.ListViews.size()))
            {
                return &info.ListViews[scrollIndex];
            }
        }
        return nullptr;
    }

    int32_t GetWidgetMaxLength(WindowBase* w, WidgetIndex widgetIndex)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                return customWidgetInfo->MaxLength;
            }
        }
        return 0;
    }

    void SetWidgetMaxLength(WindowBase* w, WidgetIndex widgetIndex, int32_t value)
    {
        if (w->classification == WindowClass::custom)
        {
            auto& customInfo = GetInfo(static_cast<CustomWindow*>(w));
            auto customWidgetInfo = customInfo.GetCustomWidgetDesc(w, widgetIndex);
            if (customWidgetInfo != nullptr)
            {
                customWidgetInfo->MaxLength = value;
            }
        }
    }

    void CloseWindowsOwnedByPlugin(std::shared_ptr<Plugin> plugin)
    {
        // Get all the windows that need closing
        std::vector<WindowBase*> customWindows;
        for (const auto& window : gWindowList)
        {
            if (window->classification == WindowClass::custom)
            {
                auto customWindow = reinterpret_cast<CustomWindow*>(window.get());
                auto& customInfo = GetInfo(customWindow);
                if (customInfo.Owner == plugin)
                {
                    customWindows.push_back(window.get());
                }
            }
        }

        for (auto& window : customWindows)
        {
            auto* windowMgr = GetWindowManager();
            windowMgr->Close(*window);
        }
    }
} // namespace OpenRCT2::Ui::Windows

#endif

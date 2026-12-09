/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include <openrct2-ui/UiStringIds.h>
#include <openrct2-ui/interface/Dropdown.h>
#include <openrct2-ui/interface/Widget.h>
#include <openrct2-ui/interface/Window.h>
#include <openrct2-ui/windows/Windows.h>
#include <openrct2/config/Config.h>
#include <openrct2/core/EnumUtils.hpp>
#include <openrct2/core/String.hpp>
#include <openrct2/drawing/Text.h>
#include <openrct2/localisation/Currency.h>
#include <openrct2/localisation/Formatter.h>
#include <openrct2/localisation/Formatting.h>
#include <openrct2/ui/WindowManager.h>

namespace OpenRCT2::Ui::Windows
{
    static constexpr StringId kWindowTitle = STR_CUSTOM_CURRENCY_WINDOW_TITLE;
    static constexpr ScreenSize kWindowSize = { 400, 100 };

    enum WindowCustomCurrencyWidgetIdx : WidgetIndex
    {
        WIDX_BACKGROUND,
        WIDX_TITLE,
        WIDX_CLOSE,
        WIDX_RATE,
        WIDX_RATE_UP,
        WIDX_RATE_DOWN,
        WIDX_SYMBOL_TEXT,
        WIDX_AFFIX_DROPDOWN,
        WIDX_AFFIX_DROPDOWN_BUTTON,
    };

    // clang-format off
    static constexpr auto window_custom_currency_widgets = makeWidgets(
        makeWindowShim(kWindowTitle, kWindowSize),
        makeHoldableSpinnerWidgets({100, 30}, {101, 14}, WidgetType::spinner,      WindowColour::secondary, kStringIdEmpty     ), // NB: 3 widgets
        makeWidget                ({120, 50}, { 81, 14}, WidgetType::textBox,      WindowColour::secondary, kStringIdEmpty     ),
        makeWidget                ({220, 50}, {131, 14}, WidgetType::dropdownMenu, WindowColour::secondary                     ),
        makeWidget                ({339, 51}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH )
    );
    // clang-format on

    class CustomCurrencyWindow final : public Window
    {
        u8string _spinnerValue{};

    public:
        void onOpen() override
        {
            setWidgets(window_custom_currency_widgets);
            WindowInitScrollWidgets(*this);
            colours[0] = Drawing::Colour::lightBrown;
            colours[1] = Drawing::Colour::lightBrown;
            colours[2] = Drawing::Colour::lightBrown;
        }

        void onMouseDown(WidgetIndex widgetIndex) override
        {
            auto* widget = &widgets[widgetIndex - 1];
            auto* windowMgr = GetWindowManager();

            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    break;
                case WIDX_RATE_UP:
                    gCurrencyDescriptors[EnumValue(CurrencyType::custom)].rate += 1;
                    Config::Get().general.customCurrencyRate = gCurrencyDescriptors[EnumValue(CurrencyType::custom)].rate;
                    Config::Save();
                    windowMgr->InvalidateAll();
                    break;
                case WIDX_RATE_DOWN:
                    if (gCurrencyDescriptors[EnumValue(CurrencyType::custom)].rate > 1)
                    {
                        gCurrencyDescriptors[EnumValue(CurrencyType::custom)].rate -= 1;
                        Config::Get().general.customCurrencyRate = gCurrencyDescriptors[EnumValue(CurrencyType::custom)].rate;
                        Config::Save();
                        windowMgr->InvalidateAll();
                    }
                    break;
                case WIDX_AFFIX_DROPDOWN_BUTTON:
                    gDropdown.items[0] = Dropdown::MenuLabel(STR_PREFIX);
                    gDropdown.items[1] = Dropdown::MenuLabel(STR_SUFFIX);

                    WindowDropdownShowTextCustomWidth(
                        { windowPos.x + widget->left, windowPos.y + widget->top }, widget->height(), colours[1], 0, {}, 2,
                        widget->width() - 4);

                    if (gCurrencyDescriptors[EnumValue(CurrencyType::custom)].affix_unicode == CurrencyAffix::prefix)
                    {
                        gDropdown.items[0].setChecked(true);
                    }
                    else
                    {
                        gDropdown.items[1].setChecked(true);
                    }

                    break;
                case WIDX_SYMBOL_TEXT:
                    WindowTextInputRawOpen(
                        this, WIDX_SYMBOL_TEXT, STR_CUSTOM_CURRENCY_SYMBOL_INPUT_TITLE, STR_CUSTOM_CURRENCY_SYMBOL_INPUT_DESC,
                        {}, gCurrencyDescriptors[EnumValue(CurrencyType::custom)].symbol_unicode, kCurrencySymbolMaxSize);
                    break;
            }
        }

        void onMouseUp(WidgetIndex widgetIndex) override
        {
            switch (widgetIndex)
            {
                case WIDX_RATE:
                    WindowTextInputOpen(
                        this, WIDX_RATE, STR_RATE_INPUT_TITLE, STR_RATE_INPUT_DESC, {}, STR_FORMAT_INTEGER,
                        static_cast<uint32_t>(gCurrencyDescriptors[EnumValue(CurrencyType::custom)].rate),
                        kCurrencyRateMaxNumDigits);
                    break;
            }
        }

        void onDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex) override
        {
            if (dropdownIndex == -1)
                return;

            if (widgetIndex == WIDX_AFFIX_DROPDOWN_BUTTON)
            {
                if (dropdownIndex == 0)
                {
                    gCurrencyDescriptors[EnumValue(CurrencyType::custom)].affix_ascii = CurrencyAffix::prefix;
                    gCurrencyDescriptors[EnumValue(CurrencyType::custom)].affix_unicode = CurrencyAffix::prefix;
                }
                else if (dropdownIndex == 1)
                {
                    gCurrencyDescriptors[EnumValue(CurrencyType::custom)].affix_ascii = CurrencyAffix::suffix;
                    gCurrencyDescriptors[EnumValue(CurrencyType::custom)].affix_unicode = CurrencyAffix::suffix;
                }

                Config::Get().general.customCurrencyAffix = gCurrencyDescriptors[EnumValue(CurrencyType::custom)].affix_unicode;
                Config::Save();

                auto* windowMgr = GetWindowManager();
                windowMgr->InvalidateAll();
            }
        }

        void onTextInput(WidgetIndex widgetIndex, std::string_view text) override
        {
            if (text.empty())
                return;

            auto* windowMgr = GetWindowManager();

            switch (widgetIndex)
            {
                case WIDX_SYMBOL_TEXT:
                    String::safeUtf8Copy(
                        gCurrencyDescriptors[EnumValue(CurrencyType::custom)].symbol_unicode, std::string(text).c_str(),
                        kCurrencySymbolMaxSize);

                    Config::Get().general.customCurrencySymbol = gCurrencyDescriptors[EnumValue(CurrencyType::custom)]
                                                                     .symbol_unicode;

                    Config::Save();

                    windowMgr->InvalidateAll();
                    break;

                case WIDX_RATE:
                    const auto res = String::tryParse<int32_t>(text);
                    if (res.has_value())
                    {
                        int32_t rate = res.value();
                        gCurrencyDescriptors[EnumValue(CurrencyType::custom)].rate = rate;
                        Config::Get().general.customCurrencyRate = gCurrencyDescriptors[EnumValue(CurrencyType::custom)].rate;
                        Config::Save();
                        windowMgr->InvalidateAll();
                    }
                    break;
            }
        }

        void onDraw(Drawing::RenderTarget& rt) override
        {
            _spinnerValue = FormatStringID(STR_CURRENCY_FORMAT, 10.00_GBP);
            widgets[WIDX_RATE].setString(_spinnerValue.c_str());
            drawWidgets(rt);

            auto screenCoords = windowPos + ScreenCoordsXY{ 10, 18 + widgets[WIDX_TITLE].height() - 1 };

            drawText(rt, screenCoords, STR_RATE, { colours[1] });

            int32_t baseExchange = gCurrencyDescriptors[EnumValue(CurrencyType::pounds)].rate;
            auto ft = Formatter();
            ft.Add<int32_t>(baseExchange);
            drawText(rt, screenCoords + ScreenCoordsXY{ 200, 0 }, STR_CUSTOM_CURRENCY_EQUIVALENCY, ft, { colours[1] });

            screenCoords.y += 20;

            drawText(rt, screenCoords, STR_CURRENCY_SYMBOL_TEXT, { colours[1] });

            screenCoords = windowPos
                + ScreenCoordsXY{ widgets[WIDX_SYMBOL_TEXT].left + 1, widgets[WIDX_SYMBOL_TEXT].textTop() };

            drawText(rt, screenCoords, gCurrencyDescriptors[EnumValue(CurrencyType::custom)].symbol_unicode, { colours[1] });

            auto drawPos = windowPos
                + ScreenCoordsXY{ widgets[WIDX_AFFIX_DROPDOWN].left + 1, widgets[WIDX_AFFIX_DROPDOWN].textTop() };
            StringId stringId = (gCurrencyDescriptors[EnumValue(CurrencyType::custom)].affix_unicode == CurrencyAffix::prefix)
                ? STR_PREFIX
                : STR_SUFFIX;
            drawText(rt, drawPos, stringId, { colours[1] });
        }
    };

    WindowBase* CustomCurrencyOpen()
    {
        auto* windowMgr = GetWindowManager();
        return windowMgr->FocusOrCreate<CustomCurrencyWindow>(
            WindowClass::customCurrencyConfig, kWindowSize, WindowFlag::centreScreen);
    }
} // namespace OpenRCT2::Ui::Windows

/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include <openrct2-ui/interface/Dropdown.h>
#include <openrct2-ui/interface/Theme.h>
#include <openrct2-ui/interface/Widget.h>
#include <openrct2-ui/interface/Window.h>
#include <openrct2-ui/widget/CheckboxWidget.h>
#include <openrct2-ui/widget/TabWidget.h>
#include <openrct2-ui/windows/Windows.h>
#include <openrct2/Context.h>
#include <openrct2/SpriteIds.h>
#include <openrct2/drawing/ColourMap.h>
#include <openrct2/drawing/Drawing.Screen.h>
#include <openrct2/drawing/Drawing.String.h>
#include <openrct2/drawing/Drawing.h>
#include <openrct2/drawing/Rectangle.h>
#include <openrct2/drawing/RenderTarget.h>
#include <openrct2/drawing/Text.h>
#include <openrct2/interface/ColourWithFlags.h>
#include <openrct2/localisation/Formatter.h>
#include <openrct2/localisation/Formatting.h>
#include <openrct2/localisation/StringIds.h>
#include <openrct2/platform/Platform.h>
#include <openrct2/ui/WindowManager.h>

using namespace OpenRCT2::Drawing;

namespace OpenRCT2::Ui::Windows
{
    enum : uint8_t
    {
        WINDOW_THEMES_TAB_SETTINGS,
        WINDOW_THEMES_TAB_GENERAL,
        WINDOW_THEMES_TAB_LOADSAVE,
        WINDOW_THEMES_TAB_PARK,
        WINDOW_THEMES_TAB_TOOLS,
        WINDOW_THEMES_TAB_RIDES,
        WINDOW_THEMES_TAB_PEEPS,
        WINDOW_THEMES_TAB_OPTIONS,
        WINDOW_THEMES_TAB_CHEATSDEBUG,
        WINDOW_THEMES_TAB_MULTIPLAYER,
        WINDOW_THEMES_TAB_EDITORS,
        WINDOW_THEMES_TAB_PROMPTS,
        WINDOW_THEMES_TAB_FEATURES,
        WINDOW_THEMES_TAB_COUNT
    };

    enum WindowThemesWidgetIdx : WidgetIndex
    {
        WIDX_THEMES_BACKGROUND,
        WIDX_THEMES_TITLE,
        WIDX_THEMES_CLOSE,
        WIDX_THEMES_TAB_CONTENT_PANEL,

        WIDX_THEMES_SETTINGS_TAB,
        WIDX_THEMES_GENERAL_TAB,
        WIDX_THEMES_LOADSAVE_TAB,
        WIDX_THEMES_PARK_TAB,
        WIDX_THEMES_TOOLS_TAB,
        WIDX_THEMES_RIDES_TAB,
        WIDX_THEMES_PEEPS_TAB,
        WIDX_THEMES_OPTIONS_TAB,
        WIDX_THEMES_CHEATSDEBUG_TAB,
        WIDX_THEMES_MULTIPLAYER_TAB,
        WIDX_THEMES_EDITORS_TAB,
        WIDX_THEMES_PROMPTS_TAB,
        WIDX_THEMES_FEATURES_TAB,

        WIDX_THEMES_HEADER_WINDOW,
        WIDX_THEMES_HEADER_PALETTE,
        WIDX_THEMES_HEADER_TRANSPARENCY,

        WIDX_THEMES_PRESETS,
        WIDX_THEMES_PRESETS_DROPDOWN,
        WIDX_THEMES_DUPLICATE_BUTTON,
        WIDX_THEMES_DELETE_BUTTON,
        WIDX_THEMES_RENAME_BUTTON,
        WIDX_THEMES_COLOURBTN_MASK,
        WIDX_THEMES_LIST,

        WIDX_THEMES_RCT1_RIDE_LIGHTS,
        WIDX_THEMES_RCT1_PARK_LIGHTS,
        WIDX_THEMES_RCT1_SCENARIO_FONT,
        WIDX_THEMES_RCT1_BOTTOM_TOOLBAR,
        WIDX_THEMES_USE_3D_IMAGE_BUTTONS,
    };

    static constexpr StringId kWindowTitle = STR_THEMES_TITLE;
    static constexpr ScreenSize kWindowSize = { 420, 130 };

    const uint16_t kWindowHeaderWidth = 210;
    const uint16_t kRowSeparatorPadding = 4;

    // clang-format off
    static constexpr auto _themesWidgets = makeWidgets(
        makeWindowShim(kWindowTitle, kWindowSize),
        makeWidget({  0, 43}, kWindowSize,               WidgetType::resize,       WindowColour::secondary                                                                                ), // tab content panel

        Widgets::Tab({  3, 17}, STR_THEMES_TAB_SETTINGS_TIP        ), // settings tab
        Widgets::Tab({ 34, 17}, STR_THEMES_TAB_MAIN_TIP            ), // general tab
        Widgets::Tab({ 65, 17}, STR_THEMES_TAB_MAIN_TIP            ), // loadsave tab
        Widgets::Tab({ 96, 17}, STR_THEMES_TAB_PARK_TIP            ), // park tab
        Widgets::Tab({127, 17}, STR_THEMES_TAB_TOOLS_TIP           ), // tools tab
        Widgets::Tab({158, 17}, STR_THEMES_TAB_RIDES_AND_GUESTS_TIP), // rides tab
        Widgets::Tab({189, 17}, STR_THEMES_TAB_RIDES_AND_GUESTS_TIP), // peeps tab
        Widgets::Tab({220, 17}, STR_THEMES_TAB_FEATURES_TIP        ), // options tab
        Widgets::Tab({251, 17}, STR_THEMES_TAB_FEATURES_TIP        ), // cheatsdebug tab
        Widgets::Tab({282, 17}, STR_THEMES_TAB_FEATURES_TIP        ), // multiplayer tab
        Widgets::Tab({313, 17}, STR_THEMES_TAB_EDITORS_TIP         ), // editors tab
        Widgets::Tab({344, 17}, STR_THEMES_TAB_PROMPTS_TIP         ), // prompts tab
        Widgets::Tab({375, 17}, STR_THEMES_TAB_FEATURES_TIP        ), // features tab

        makeWidget({  5, 46}, {kWindowHeaderWidth, 15}, WidgetType::tableHeader,  WindowColour::secondary, STR_THEMES_HEADER_WINDOW                                                      ), // Window header
        makeWidget({215, 46}, {101,                15}, WidgetType::tableHeader,  WindowColour::secondary, STR_THEMES_HEADER_PALETTE                                                     ), // Palette header
        makeWidget({316, 46}, {100,                15}, WidgetType::tableHeader,  WindowColour::secondary, STR_THEMES_HEADER_TRANSPARENCY                                                ), // Transparency header

        makeWidget({125, 60}, {175,                12}, WidgetType::dropdownMenu, WindowColour::secondary                                                                                ), // Preset colour schemes
        makeWidget({288, 61}, { 11,                10}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH                                                            ),
        makeWidget({ 10, 82}, { 91,                12}, WidgetType::button,       WindowColour::secondary, STR_THEMES_ACTION_DUPLICATE,                   STR_THEMES_ACTION_DUPLICATE_TIP), // Duplicate button
        makeWidget({110, 82}, { 91,                12}, WidgetType::button,       WindowColour::secondary, STR_TRACK_MANAGE_DELETE,                       STR_THEMES_ACTION_DELETE_TIP   ), // Delete button
        makeWidget({210, 82}, { 91,                12}, WidgetType::button,       WindowColour::secondary, STR_TRACK_MANAGE_RENAME,                       STR_THEMES_ACTION_RENAME_TIP   ), // Rename button

        makeWidget({  0,  0}, {  1,                 1}, WidgetType::colourBtn,    WindowColour::secondary                                                                                ), // colour button mask
        makeWidget({  3, 60}, {314,                44}, WidgetType::scroll,       WindowColour::secondary, SCROLL_VERTICAL                                                               ), // theme/window list

        Widgets::Checkbox({ 10, 54}, {290,         12},                           WindowColour::secondary, STR_THEMES_OPTION_RCT1_RIDE_CONTROLS                                          ), // rct1 ride lights
        Widgets::Checkbox({ 10, 69}, {290,         12},                           WindowColour::secondary, STR_THEMES_OPTION_RCT1_PARK_CONTROLS                                          ), // rct1 park lights
        Widgets::Checkbox({ 10, 84}, {290,         12},                           WindowColour::secondary, STR_THEMES_OPTION_RCT1_SCENARIO_SELECTION_FONT                                ), // rct1 scenario font
        Widgets::Checkbox({ 10, 99}, {290,         12},                           WindowColour::secondary, STR_THEMES_OPTION_RCT1_GAME_STATUS_BAR                                        ), // rct1 bottom toolbar
        Widgets::Checkbox({ 10,114}, {290,         12},                           WindowColour::secondary, STR_THEMES_OPTION_USE_3D_IMAGE_BUTTONS                                        )  // use 3D image buttons
    );
    // clang-format on

#pragma region Tabs

    static constexpr std::array kThemesTabGeneralClasses = std::to_array<WindowClass>({
        WindowClass::topToolbar,
        WindowClass::parkInfoPanel,
        WindowClass::dateInfoPanel,
        WindowClass::gameStatusBar,
        WindowClass::newsTicker,
        WindowClass::titleMenu,
        WindowClass::titleExit,
        WindowClass::titleOptions,
    });

    static constexpr std::array kThemesTabLoadSaveClasses = std::to_array<WindowClass>({
        WindowClass::scenarioSelect,
        WindowClass::loadsave,
        WindowClass::progressWindow,
        WindowClass::about,
        WindowClass::changelog,
    });

    static constexpr std::array kThemesTabParkClasses = std::to_array<WindowClass>({
        WindowClass::parkInformation,
        WindowClass::editorParkEntrance,
        WindowClass::finances,
        WindowClass::newCampaign,
        WindowClass::research,
        WindowClass::map,
        WindowClass::viewport,
        WindowClass::recentNews,
    });

    static constexpr std::array kThemesTabToolsClasses = std::to_array<WindowClass>({
        WindowClass::land,
        WindowClass::water,
        WindowClass::clearScenery,
        WindowClass::landRights,
        WindowClass::footpath,
        WindowClass::scenery,
        WindowClass::sceneryScatter,
        WindowClass::banner,
    });

    static constexpr std::array kThemesTabRidesClasses = std::to_array<WindowClass>({
        WindowClass::ride,
        WindowClass::rideList,
        WindowClass::rideConstruction,
        WindowClass::trackDesignPlace,
        WindowClass::constructRide,
        WindowClass::trackDesignList,
    });

    static constexpr std::array kThemesTabPeepsClasses = std::to_array<WindowClass>({
        WindowClass::peep,
        WindowClass::guestList,
        WindowClass::staff,
        WindowClass::staffList,
        WindowClass::patrolArea,
    });

    static constexpr std::array kThemesTabOptionsClasses = std::to_array<WindowClass>({
        WindowClass::options,
        WindowClass::keyboardShortcutList,
        WindowClass::changeKeyboardShortcut,
        WindowClass::assetPacks,
        WindowClass::customCurrencyConfig,
        WindowClass::themes,
    });

    static constexpr std::array kThemesTabCheatsDebugClasses = std::to_array<WindowClass>({
        WindowClass::cheats,
        WindowClass::tileInspector,
        WindowClass::viewClipping,
        WindowClass::transparency,
        WindowClass::console,
    });

    static constexpr std::array kThemesTabMultiplayerClasses = std::to_array<WindowClass>({
        WindowClass::serverList,
        WindowClass::multiplayer,
        WindowClass::player,
        WindowClass::chat,
        WindowClass::networkStatus,
    });

    static constexpr std::array kThemesTabEditorsClasses = std::to_array<WindowClass>({
        WindowClass::editorObjectSelection,
        WindowClass::editorInventionList,
        WindowClass::editorScenarioOptions,
        WindowClass::mapgen,
        WindowClass::editorStepControlScenario,
        WindowClass::editorStepControlTrack,
        WindowClass::manageTrackDesign,
        WindowClass::installTrack,
    });

    static constexpr std::array kThemesTabPromptsClasses = std::to_array<WindowClass>({
        WindowClass::error,
        WindowClass::savePrompt,
        WindowClass::demolishRidePrompt,
        WindowClass::firePrompt,
        WindowClass::trackDeletePrompt,
        WindowClass::loadsaveOverwritePrompt,
    });

    struct ThemeTabInfo
    {
        uint8_t tabId;
        WidgetIndex tabWidgetIndex;
        int32_t baseImageId;
        int32_t numAnimationFrames;
        int32_t animationDivisor;
        std::span<const WindowClass> windowClasses;
    };

    // clang-format off
    static constexpr std::array kThemeTabInfo = std::to_array<ThemeTabInfo>({
        { WINDOW_THEMES_TAB_SETTINGS,     WIDX_THEMES_SETTINGS_TAB,    SPR_TAB_PAINT_0,                  32,  4,  {}                           },

        { WINDOW_THEMES_TAB_GENERAL,      WIDX_THEMES_GENERAL_TAB,     SPR_TAB_KIOSKS_AND_FACILITIES_0,  32,  4,  kThemesTabGeneralClasses     },
/*!!!*/ { WINDOW_THEMES_TAB_LOADSAVE,     WIDX_THEMES_LOADSAVE_TAB,    SPR_TAB_KIOSKS_AND_FACILITIES_0,  32,  4,  kThemesTabLoadSaveClasses     },

        { WINDOW_THEMES_TAB_PARK,         WIDX_THEMES_PARK_TAB,        SPR_TAB_PARK_ENTRANCE,            1,   1,  kThemesTabParkClasses        },
        { WINDOW_THEMES_TAB_TOOLS,        WIDX_THEMES_TOOLS_TAB,       SPR_G2_TAB_LAND,                  1,   1,  kThemesTabToolsClasses       },
        { WINDOW_THEMES_TAB_RIDES,        WIDX_THEMES_RIDES_TAB,       SPR_TAB_RIDE_0,                   64,  4,  kThemesTabRidesClasses       },
        { WINDOW_THEMES_TAB_PEEPS,        WIDX_THEMES_PEEPS_TAB,       SPR_G2_PEEP_ANIMATIONS,           1,   1,  kThemesTabPeepsClasses       },

        { WINDOW_THEMES_TAB_OPTIONS,      WIDX_THEMES_OPTIONS_TAB,     SPR_TAB_GEARS_0,                  8,   2,  kThemesTabOptionsClasses     },
        { WINDOW_THEMES_TAB_CHEATSDEBUG,  WIDX_THEMES_CHEATSDEBUG_TAB, SPR_G2_SANDBOX,                   1,   1,  kThemesTabCheatsDebugClasses },
/*!!!*/ { WINDOW_THEMES_TAB_MULTIPLAYER,  WIDX_THEMES_MULTIPLAYER_TAB, SPR_TAB_GEARS_0,                  8,   2,  kThemesTabMultiplayerClasses },

        { WINDOW_THEMES_TAB_EDITORS,      WIDX_THEMES_EDITORS_TAB,     SPR_TAB_WRENCH_0,                 32,  2,  kThemesTabEditorsClasses     },
        { WINDOW_THEMES_TAB_PROMPTS,      WIDX_THEMES_PROMPTS_TAB,     SPR_TAB_STAFF_OPTIONS_0,          14,  2,  kThemesTabPromptsClasses     },

        { WINDOW_THEMES_TAB_FEATURES,     WIDX_THEMES_FEATURES_TAB,    SPR_TAB_FINANCES_MARKETING_0,     38,  2,  {}                           },
    });
    // clang-format on

#pragma endregion

    class ThemesWindow final : public Window
    {
    private:
        uint8_t _selectedTab = 0;
        int16_t _classIndex = -1;
        int8_t _buttonIndex = -1;
        static constexpr uint8_t kMaxRowHeight = 56;
        static constexpr uint8_t kButtonOffsetX = 215;
        static constexpr uint8_t kButtonOffsetY = 3;
        static constexpr uint8_t kButtonSize = 12;
        static constexpr uint8_t kCheckboxOffsetY = 3;
        static constexpr uint16_t kCheckboxOffsetX = 315;

    public:
#pragma region Window Override Events

        void onOpen() override
        {
            setWidgets(_themesWidgets);

            WindowThemesInitVars();
            WindowInitScrollWidgets(*this);
            WindowSetResize(*this, kWindowSize, kWindowSize);
            updatePressedTab();

            listInformationType = 0;
            _classIndex = -1;
            _buttonIndex = -1;
        }

        void updatePressedTab()
        {
            widgetSetPressedExclusive(
                *this,
                { WIDX_THEMES_SETTINGS_TAB, WIDX_THEMES_GENERAL_TAB, WIDX_THEMES_LOADSAVE_TAB, WIDX_THEMES_PARK_TAB,
                  WIDX_THEMES_TOOLS_TAB, WIDX_THEMES_RIDES_TAB, WIDX_THEMES_PEEPS_TAB, WIDX_THEMES_OPTIONS_TAB,
                  WIDX_THEMES_CHEATSDEBUG_TAB, WIDX_THEMES_MULTIPLAYER_TAB, WIDX_THEMES_EDITORS_TAB, WIDX_THEMES_PROMPTS_TAB,
                  WIDX_THEMES_FEATURES_TAB

                },
                _selectedTab + WIDX_THEMES_SETTINGS_TAB);
        }

        void onResize() override
        {
            if (_selectedTab == WINDOW_THEMES_TAB_SETTINGS)
            {
                if (WindowSetResize(*this, kWindowSize, kWindowSize))
                    GfxInvalidateScreen();
            }
            else if (_selectedTab == WINDOW_THEMES_TAB_FEATURES)
            {
                if (WindowSetResize(*this, { kWindowSize.width, 137 }, { kWindowSize.width, 137 }))
                    GfxInvalidateScreen();
            }
            else
            {
                WindowSetResize(*this, { kWindowSize.width, 270 }, { kWindowSize.width, 450 });
            }
        }

        void onUpdate() override
        {
            currentFrame++;
            if (currentFrame >= kThemeTabInfo[_selectedTab].numAnimationFrames)
                currentFrame = 0;

            invalidateWidget(WIDX_THEMES_SETTINGS_TAB + _selectedTab);
        }

        void onPrepareDraw() override
        {
            auto* windowMgr = GetWindowManager();
            if (windowMgr->FindByClass(WindowClass::dropdown) == nullptr)
            {
                _classIndex = -1;
                _buttonIndex = -1;
            }

            widgets[WIDX_THEMES_LIST].right = width - 4;
            widgets[WIDX_THEMES_LIST].bottom = height - 0x0F;

            const bool isSettings = _selectedTab == WINDOW_THEMES_TAB_SETTINGS;
            const bool isFeatures = _selectedTab == WINDOW_THEMES_TAB_FEATURES;
            const bool isOther = !(isSettings || isFeatures);

            widgets[WIDX_THEMES_HEADER_WINDOW].setVisible(isOther);
            widgets[WIDX_THEMES_HEADER_PALETTE].setVisible(isOther);
            widgets[WIDX_THEMES_HEADER_TRANSPARENCY].setVisible(isOther);
            widgets[WIDX_THEMES_LIST].setVisible(isOther);

            widgets[WIDX_THEMES_RCT1_RIDE_LIGHTS].setVisible(isFeatures);
            widgets[WIDX_THEMES_RCT1_PARK_LIGHTS].setVisible(isFeatures);
            widgets[WIDX_THEMES_RCT1_SCENARIO_FONT].setVisible(isFeatures);
            widgets[WIDX_THEMES_RCT1_BOTTOM_TOOLBAR].setVisible(isFeatures);
            widgets[WIDX_THEMES_USE_3D_IMAGE_BUTTONS].setVisible(isFeatures);

            widgets[WIDX_THEMES_DUPLICATE_BUTTON].setVisible(isSettings);
            widgets[WIDX_THEMES_DELETE_BUTTON].setVisible(isSettings);
            widgets[WIDX_THEMES_RENAME_BUTTON].setVisible(isSettings);
            widgets[WIDX_THEMES_PRESETS].setVisible(isSettings);
            widgets[WIDX_THEMES_PRESETS_DROPDOWN].setVisible(isSettings);

            widgets[WIDX_THEMES_COLOURBTN_MASK].setHidden();

            if (isFeatures)
            {
                setCheckboxValue(WIDX_THEMES_RCT1_RIDE_LIGHTS, ThemeGetFlags() & UITHEME_FLAG_USE_LIGHTS_RIDE);
                setCheckboxValue(WIDX_THEMES_RCT1_PARK_LIGHTS, ThemeGetFlags() & UITHEME_FLAG_USE_LIGHTS_PARK);
                setCheckboxValue(
                    WIDX_THEMES_RCT1_SCENARIO_FONT, ThemeGetFlags() & UITHEME_FLAG_USE_ALTERNATIVE_SCENARIO_SELECT_FONT);
                setCheckboxValue(WIDX_THEMES_RCT1_BOTTOM_TOOLBAR, ThemeGetFlags() & UITHEME_FLAG_USE_GAME_STATUS_BAR);
                setCheckboxValue(WIDX_THEMES_USE_3D_IMAGE_BUTTONS, ThemeGetFlags() & UITHEME_FLAG_USE_3D_IMAGE_BUTTONS);
            }
        }

        void onDraw(RenderTarget& rt) override
        {
            // Widgets
            WindowDrawWidgets(*this, rt);
            WindowThemesDrawTabImages(rt);

            if (_selectedTab == WINDOW_THEMES_TAB_SETTINGS)
            {
                drawText(
                    rt, windowPos + ScreenCoordsXY{ 10, widgets[WIDX_THEMES_PRESETS].top + 1 }, STR_THEMES_LABEL_CURRENT_THEME,
                    {}, { colours[1] });

                size_t activeAvailableThemeIndex = ThemeManagerGetAvailableThemeIndex();
                const utf8* activeThemeName = ThemeManagerGetAvailableThemeName(activeAvailableThemeIndex);

                auto screenPos = windowPos
                    + ScreenCoordsXY{ widgets[WIDX_THEMES_PRESETS].left + 1, widgets[WIDX_THEMES_PRESETS].top };
                auto newWidth = windowPos.x + widgets[WIDX_THEMES_PRESETS_DROPDOWN].left - widgets[WIDX_THEMES_PRESETS].left
                    - 4;

                drawTextEllipsised(rt, screenPos, newWidth, activeThemeName, { colours[1] });
            }
        }

        void onMouseDown(WidgetIndex widgetIndex) override
        {
            auto widget = &widgets[widgetIndex];
            auto* windowMgr = GetWindowManager();

            switch (widgetIndex)
            {
                case WIDX_THEMES_SETTINGS_TAB:
                case WIDX_THEMES_GENERAL_TAB:
                case WIDX_THEMES_LOADSAVE_TAB:
                case WIDX_THEMES_PARK_TAB:
                case WIDX_THEMES_TOOLS_TAB:
                case WIDX_THEMES_RIDES_TAB:
                case WIDX_THEMES_PEEPS_TAB:
                case WIDX_THEMES_OPTIONS_TAB:
                case WIDX_THEMES_CHEATSDEBUG_TAB:
                case WIDX_THEMES_MULTIPLAYER_TAB:
                case WIDX_THEMES_EDITORS_TAB:
                case WIDX_THEMES_PROMPTS_TAB:
                case WIDX_THEMES_FEATURES_TAB:
                {
                    auto newSelectedTab = widgetIndex - WIDX_THEMES_SETTINGS_TAB;
                    if (_selectedTab == newSelectedTab)
                        break;
                    _selectedTab = static_cast<uint8_t>(newSelectedTab);
                    scrolls[0].contentOffsetY = 0;
                    currentFrame = 0;
                    updatePressedTab();
                    onResize();
                    invalidate();
                    break;
                }
                case WIDX_THEMES_PRESETS_DROPDOWN:
                {
                    ThemeManagerLoadAvailableThemes();
                    auto num_items = static_cast<int32_t>(ThemeManagerGetNumAvailableThemes());

                    widget--;
                    for (int32_t i = 0; i < num_items; i++)
                    {
                        gDropdown.items[i] = Dropdown::MenuLabel(ThemeManagerGetAvailableThemeName(i));
                    }

                    WindowDropdownShowTextCustomWidth(
                        { windowPos.x + widget->left, windowPos.y + widget->top }, widget->height(), colours[1], 0, {},
                        num_items, widget->width() - 4);

                    gDropdown.items[static_cast<int32_t>(ThemeManagerGetAvailableThemeIndex())].setChecked(true);
                    break;
                }
                case WIDX_THEMES_RCT1_RIDE_LIGHTS:
                    if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                    {
                        ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, kStringIdNone, {});
                    }
                    else
                    {
                        ThemeSetFlags(ThemeGetFlags() ^ UITHEME_FLAG_USE_LIGHTS_RIDE);
                        ThemeSave();
                        windowMgr->InvalidateAll();
                    }
                    break;
                case WIDX_THEMES_RCT1_PARK_LIGHTS:
                    if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                    {
                        ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, kStringIdNone, {});
                    }
                    else
                    {
                        ThemeSetFlags(ThemeGetFlags() ^ static_cast<uint8_t>(UITHEME_FLAG_USE_LIGHTS_PARK));
                        ThemeSave();
                        windowMgr->InvalidateAll();
                    }
                    break;
                case WIDX_THEMES_RCT1_SCENARIO_FONT:
                    if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                    {
                        ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, kStringIdNone, {});
                    }
                    else
                    {
                        ThemeSetFlags(
                            ThemeGetFlags() ^ static_cast<uint8_t>(UITHEME_FLAG_USE_ALTERNATIVE_SCENARIO_SELECT_FONT));
                        ThemeSave();
                        windowMgr->InvalidateAll();
                    }
                    break;
                case WIDX_THEMES_RCT1_BOTTOM_TOOLBAR:
                    if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                    {
                        ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, kStringIdNone, {});
                    }
                    else
                    {
                        ThemeSetFlags(ThemeGetFlags() ^ static_cast<uint8_t>(UITHEME_FLAG_USE_GAME_STATUS_BAR));
                        ThemeSave();

                        if (ThemeGetFlags() & UITHEME_FLAG_USE_GAME_STATUS_BAR)
                        {
                            windowMgr->OpenWindow(WindowClass::gameStatusBar);
                        }
                        else
                        {
                            windowMgr->CloseByClass(WindowClass::gameStatusBar);
                        }
                    }
                    break;
                case WIDX_THEMES_USE_3D_IMAGE_BUTTONS:
                    if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                    {
                        ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, kStringIdNone, {});
                    }
                    else
                    {
                        ThemeSetFlags(ThemeGetFlags() ^ static_cast<uint8_t>(UITHEME_FLAG_USE_3D_IMAGE_BUTTONS));
                        ThemeSave();
                        windowMgr->InvalidateAll();
                    }
                    break;
            }
        }

        void onMouseUp(WidgetIndex widgetIndex) override
        {
            size_t activeAvailableThemeIndex;
            const utf8* activeThemeName;

            switch (widgetIndex)
            {
                case WIDX_THEMES_CLOSE:
                    close();
                    break;
                case WIDX_THEMES_DUPLICATE_BUTTON:;
                    activeAvailableThemeIndex = ThemeManagerGetAvailableThemeIndex();
                    activeThemeName = ThemeManagerGetAvailableThemeName(activeAvailableThemeIndex);
                    WindowTextInputOpen(
                        this, widgetIndex, STR_THEMES_ACTION_DUPLICATE, STR_THEMES_PROMPT_ENTER_THEME_NAME, {}, STR_STRING,
                        reinterpret_cast<uintptr_t>(activeThemeName), 64);
                    break;
                case WIDX_THEMES_DELETE_BUTTON:
                    if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                    {
                        ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, kStringIdNone, {});
                    }
                    else
                    {
                        ThemeDelete();
                    }
                    break;
                case WIDX_THEMES_RENAME_BUTTON:
                    if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                    {
                        ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, kStringIdNone, {});
                    }
                    else
                    {
                        activeAvailableThemeIndex = ThemeManagerGetAvailableThemeIndex();
                        activeThemeName = ThemeManagerGetAvailableThemeName(activeAvailableThemeIndex);
                        WindowTextInputOpen(
                            this, widgetIndex, STR_TRACK_MANAGE_RENAME, STR_THEMES_PROMPT_ENTER_THEME_NAME, {}, STR_STRING,
                            reinterpret_cast<uintptr_t>(activeThemeName), 64);
                    }
                    break;
            }
        }

        void onDropdown(WidgetIndex widgetIndex, int32_t selectedIndex) override
        {
            switch (widgetIndex)
            {
                case WIDX_THEMES_LIST:
                    if (selectedIndex != -1)
                    {
                        ColourWithFlags newColour = { ColourDropDownIndexToColour(selectedIndex) };
                        WindowClass wc = GetWindowClassTabIndex(_classIndex);
                        auto oldColour = ThemeGetColour(wc, _buttonIndex);
                        newColour.flags = oldColour.flags;
                        ThemeSetColour(wc, _buttonIndex, newColour);
                        ColourSchemeUpdateAll();

                        auto* windowMgr = GetWindowManager();
                        windowMgr->InvalidateAll();

                        _classIndex = -1;
                        _buttonIndex = -1;
                    }
                    break;
                case WIDX_THEMES_PRESETS_DROPDOWN:
                    if (selectedIndex != -1)
                    {
                        ThemeManagerSetActiveAvailableTheme(selectedIndex);
                    }
                    break;
            }
        }

        void onTextInput(WidgetIndex widgetIndex, std::string_view text) override
        {
            if (text.empty())
                return;

            switch (widgetIndex)
            {
                case WIDX_THEMES_DUPLICATE_BUTTON:
                case WIDX_THEMES_RENAME_BUTTON:
                    if (Platform::IsFilenameValid(text))
                    {
                        if (ThemeGetIndexForName(std::string(text).c_str()) == SIZE_MAX)
                        {
                            if (widgetIndex == WIDX_THEMES_DUPLICATE_BUTTON)
                            {
                                ThemeDuplicate(std::string(text).c_str());
                            }
                            else
                            {
                                ThemeRename(std::string(text).c_str());
                            }
                            invalidate();
                        }
                        else
                        {
                            ContextShowError(STR_THEMES_ERR_NAME_ALREADY_EXISTS, kStringIdNone, {});
                        }
                    }
                    else
                    {
                        ContextShowError(STR_ERROR_INVALID_CHARACTERS, kStringIdNone, {});
                    }
                    break;
            }
        }

        ScreenSize onScrollGetSize(int32_t scrollIndex) override
        {
            if (_selectedTab == WINDOW_THEMES_TAB_SETTINGS || _selectedTab == WINDOW_THEMES_TAB_FEATURES)
                return {};

            const auto numColourRows = GetColourSchemeTabCount();
            const auto heightByWindowClass = numColourRows * kRowSeparatorPadding;
            const auto heightForAllButtons = GetTotalColoursUpTo(numColourRows) * (kButtonSize + 2);
            const auto scrollHeight = heightByWindowClass + heightForAllButtons;
            const auto& list = widgets[WIDX_THEMES_LIST];

            int32_t i = scrollHeight - list.bottom + list.top + 21;
            if (i < 0)
                i = 0;

            if (i < scrolls[0].contentOffsetY)
            {
                scrolls[0].contentOffsetY = i;
                invalidate();
            }

            return { 420, scrollHeight };
        }

        void onScrollMouseDown(int32_t scrollIndex, const ScreenCoordsXY& screenCoords) override
        {
            if (screenCoords.y / kMaxRowHeight < GetColourSchemeTabCount())
            {
                _classIndex = GetClassIndex(screenCoords.y);

                WindowClass wc = GetWindowClassTabIndex(_classIndex);
                int32_t numColours = ThemeDescGetNumColours(wc);

                numColours = AddGap(numColours, _classIndex);

                // position of y relative to the current class
                int32_t y2 = screenCoords.y - (GetTotalColoursUpTo(_classIndex + 1) - numColours) * (kButtonSize + 2);

                // The palette buttons and checkboxes are drawn at different vertical offsets,
                // so work out the row from the offset of the column that was clicked.
                const bool isPaletteColumn = screenCoords.x >= kButtonOffsetX
                    && screenCoords.x < kButtonOffsetX + (kButtonSize + 2);
                const int32_t buttonTop = isPaletteColumn ? kButtonOffsetY + 1 : kCheckboxOffsetY;
                if (y2 < buttonTop)
                {
                    _buttonIndex = -1;
                    return;
                }
                _buttonIndex = (y2 - buttonTop) / kButtonSize;

                if (_buttonIndex < numColours)
                {
                    if (isPaletteColumn && y2 >= kButtonOffsetY && y2 < kButtonOffsetY + (kButtonSize + 2) * 6)
                    {
                        if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                        {
                            ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, STR_THEMES_DESC_CANT_CHANGE_THIS_THEME, {});
                        }
                        else
                        {
                            auto& colourButton = widgets[WIDX_THEMES_COLOURBTN_MASK];
                            colourButton.setVisible();
                            colourButton.left = kButtonOffsetX + widgets[WIDX_THEMES_LIST].left + kButtonSize;
                            colourButton.top = GetTotalColoursUpTo(_classIndex) * (kButtonSize + 2) - kButtonOffsetY - 4
                                + kButtonSize * _buttonIndex - scrolls[0].contentOffsetY + widgets[WIDX_THEMES_LIST].top;
                            colourButton.right = colourButton.left + 12;
                            colourButton.bottom = colourButton.top + 12;

                            auto colour = ThemeGetColour(wc, _buttonIndex);
                            WindowDropdownShowColour(
                                this, &(widgets[WIDX_THEMES_COLOURBTN_MASK]), colours[1], colour.colour, true);
                            invalidateWidget(WIDX_THEMES_LIST);
                        }
                    }
                    else if (
                        screenCoords.x >= kCheckboxOffsetX && screenCoords.x < kCheckboxOffsetX + kButtonSize
                        && y2 >= kCheckboxOffsetY && y2 < kCheckboxOffsetY + kButtonSize * 6 - 1)
                    {
                        if (ThemeGetFlags() & UITHEME_FLAG_PREDEFINED)
                        {
                            ContextShowError(STR_THEMES_ERR_CANT_CHANGE_THIS_THEME, STR_THEMES_DESC_CANT_CHANGE_THIS_THEME, {});
                        }
                        else
                        {
                            auto colour = ThemeGetColour(wc, _buttonIndex);
                            colour.flags.flip(ColourFlag::translucent);
                            ThemeSetColour(wc, _buttonIndex, colour);
                            ColourSchemeUpdateAll();

                            auto* windowMgr = GetWindowManager();
                            windowMgr->InvalidateAll();
                        }
                    }
                }
            }
        }

        void onScrollDraw(int32_t scrollIndex, RenderTarget& rt) override
        {
            ScreenCoordsXY screenCoords;

            if (_selectedTab == WINDOW_THEMES_TAB_SETTINGS || _selectedTab == WINDOW_THEMES_TAB_FEATURES)
                return;

            if (!colours[1].flags.has(ColourFlag::translucent))
                GfxClear(rt, getColourMap(colours[1].colour).midLight);

            screenCoords.y = 0;
            for (int32_t i = 0; i < GetColourSchemeTabCount(); i++)
            {
                WindowClass wc = GetWindowClassTabIndex(i);
                int32_t numColours = ThemeDescGetNumColours(wc);

                // If the window description wraps, make sure the row is high enough.
                bool emptyRow = false;

                int32_t newNumColours = AddGap(numColours, i);

                if (newNumColours != numColours)
                {
                    numColours = newNumColours;
                    emptyRow = true;
                }

                if (screenCoords.y > rt.y + rt.height)
                {
                    break;
                }
                if (screenCoords.y + kMaxRowHeight >= rt.y)
                {
                    if (i + 1 < GetColourSchemeTabCount())
                    {
                        auto colour = colours[1];

                        int8_t colorOffset = (kButtonSize + 2) * (4 - numColours);

                        auto leftTop = ScreenCoordsXY{ 0, screenCoords.y + kMaxRowHeight - colorOffset + kRowSeparatorPadding };
                        auto rightBottom = leftTop + ScreenCoordsXY{ widgets[WIDX_THEMES_LIST].right, 0 };
                        auto yPixelOffset = ScreenCoordsXY{ 0, 1 };

                        if (colour.flags.has(ColourFlag::translucent))
                        {
                            TranslucentWindowPalette windowPalette = kTranslucentWindowPalettes[EnumValue(colour.colour)];

                            Rectangle::filter(rt, { leftTop, rightBottom }, windowPalette.highlight);
                            Rectangle::filter(rt, { leftTop + yPixelOffset, rightBottom + yPixelOffset }, windowPalette.shadow);
                        }
                        else
                        {
                            auto fillColour = getColourMap(colours[1].colour).midDark;
                            Rectangle::fill(rt, { leftTop, rightBottom }, fillColour);

                            fillColour = getColourMap(colours[1].colour).lightest;
                            Rectangle::fill(rt, { leftTop + yPixelOffset, rightBottom + yPixelOffset }, fillColour);
                        }
                    }

                    for (uint8_t j = 0; j < numColours; j++)
                    {
                        drawTextWrapped(
                            rt, { 2, screenCoords.y + 4 }, kWindowHeaderWidth, ThemeDescGetName(wc), { colours[1] });

                        // Don't draw the empty row
                        if (emptyRow && j == 1)
                        {
                            break;
                        }

                        auto colour = ThemeGetColour(wc, j);
                        const bool isPressed = (i == _classIndex && j == _buttonIndex);
                        auto image = ImageId(isPressed ? SPR_PALETTE_BTN_PRESSED : SPR_PALETTE_BTN, colour.colour);
                        GfxDrawSprite(rt, image, { kButtonOffsetX, screenCoords.y + kButtonOffsetY + kButtonSize * j + 1 });

                        ScreenCoordsXY topLeft{ kCheckboxOffsetX, screenCoords.y + kCheckboxOffsetY + kButtonSize * j };
                        ScreenCoordsXY bottomRight{ kCheckboxOffsetX + 10,
                                                    screenCoords.y + kCheckboxOffsetY + 11 + kButtonSize * j };
                        Rectangle::fillInset(
                            rt, { topLeft, bottomRight }, colours[1], Rectangle::BorderStyle::inset,
                            Rectangle::FillBrightness::dark, Rectangle::FillMode::dontLightenWhenInset);
                        if (colour.flags.has(ColourFlag::translucent))
                        {
                            drawText(
                                rt, topLeft, kCheckMarkString, { colours[1].colour, FontStyle::medium, TextDarkness::dark });
                        }
                    }
                }

                screenCoords.y += (kButtonSize + 2) * numColours + kRowSeparatorPadding * 2;
            }
        }

#pragma endregion

        void WindowThemesInitVars()
        {
            _selectedTab = WINDOW_THEMES_TAB_SETTINGS;
        }

        WindowClass GetWindowClassTabIndex(int32_t index)
        {
            auto classes = kThemeTabInfo[_selectedTab].windowClasses;
            return classes[index];
        }

        // If the window description wraps, make sure the row is high enough.
        int32_t AddGap(int32_t numColours, int8_t index)
        {
            if (numColours == 1 && GetTextWidth(index) >= kWindowHeaderWidth)
            {
                numColours++;
            }
            return numColours;
        }

        int8_t GetClassIndex(int32_t y)
        {
            int8_t numRows = 0;
            for (int32_t i = 0; i < GetColourSchemeTabCount(); ++i)
            {
                int32_t numColours = ThemeDescGetNumColours(GetWindowClassTabIndex(i));

                numColours = AddGap(numColours, i);

                numRows += numColours;

                if ((numRows * (kButtonSize + 2)) > y)
                {
                    return i;
                }
            }
            return -1;
        }

        int32_t GetTextWidth(int8_t index)
        {
            WindowClass wc = GetWindowClassTabIndex(index);
            Formatter ft{};

            const void* args{};
            StringId format = ThemeDescGetName(wc);

            std::string str = FormatStringIDLegacy(format, args);

            return getStringWidth(str, FontStyle::medium);
        }

        int8_t GetTotalColoursUpTo(int8_t index)
        {
            int8_t numRows = 0;
            for (int32_t i = 0; i < index; ++i)
            {
                uint8_t numColours = ThemeDescGetNumColours(GetWindowClassTabIndex(i));

                if (numColours == 1 && GetTextWidth(i) >= kWindowHeaderWidth)
                {
                    numColours++;
                }

                numRows += numColours;
            }
            return numRows;
        }

        int32_t GetColourSchemeTabCount()
        {
            auto& tabInfo = kThemeTabInfo[_selectedTab];
            return static_cast<int32_t>(tabInfo.windowClasses.size());
        }

        void WindowThemesDrawTabImages(RenderTarget& rt)
        {
            for (auto& tabInfo : kThemeTabInfo)
            {
                int32_t sprite_idx = tabInfo.baseImageId;
                if (_selectedTab == tabInfo.tabId)
                    sprite_idx += currentFrame / tabInfo.animationDivisor;

                auto& widget = widgets[tabInfo.tabWidgetIndex];
                GfxDrawSprite(rt, ImageId(sprite_idx), windowPos + ScreenCoordsXY{ widget.left, widget.top });
            }
        }
    };

    WindowBase* ThemesOpen()
    {
        // Check if window is already open
        auto* windowMgr = GetWindowManager();
        auto* window = windowMgr->BringToFrontByClass(WindowClass::themes);
        if (window != nullptr)
            return window;

        window = windowMgr->Create<ThemesWindow>(
            WindowClass::themes, { 0, 40 }, kWindowSize, { WindowFlag::higherContrastOnPress, WindowFlag::resizable });

        return window;
    }
} // namespace OpenRCT2::Ui::Windows

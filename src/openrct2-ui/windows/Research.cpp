/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include <iterator>
#include <openrct2-ui/interface/Dropdown.h>
#include <openrct2-ui/interface/Widget.h>
#include <openrct2-ui/interface/Window.h>
#include <openrct2-ui/widget/CheckboxWidget.h>
#include <openrct2-ui/widget/TabWidget.h>
#include <openrct2-ui/windows/Windows.h>
#include <openrct2/GameState.h>
#include <openrct2/SpriteIds.h>
#include <openrct2/actions/GameActionRunner.h>
#include <openrct2/actions/park/ParkSetResearchFundingAction.h>
#include <openrct2/drawing/Drawing.h>
#include <openrct2/drawing/Text.h>
#include <openrct2/localisation/Formatter.h>
#include <openrct2/localisation/Localisation.Date.h>
#include <openrct2/management/Finance.h>
#include <openrct2/management/NewsItem.h>
#include <openrct2/management/Research.h>
#include <openrct2/ride/RideData.h>
#include <openrct2/ui/WindowManager.h>

namespace OpenRCT2::Ui::Windows
{

    static constexpr ScreenSize kWindowSizeDevelopment = { 320, 197 };
    static constexpr ScreenSize kWindowSizePriorities = { 320, 140 };
    static constexpr ScreenSize kWindowSizeFunding = { 320, 80 };

    enum
    {
        WINDOW_RESEARCH_PAGE_DEVELOPMENT,
        WINDOW_RESEARCH_PAGE_PRIORITIES,
        WINDOW_RESEARCH_PAGE_FUNDING,
        WINDOW_RESEARCH_PAGE_COUNT
    };

    enum WindowResearchWidgetIdx : WidgetIndex
    {
        WIDX_BACKGROUND,
        WIDX_TITLE,
        WIDX_CLOSE,
        WIDX_PAGE_BACKGROUND,
        WIDX_TAB_1_DEVELOPMENT,
        WIDX_TAB_2_PRIORITIES,
        WIDX_TAB_3_FUNDING,
        WIDX_START,

        WIDX_CURRENTLY_IN_DEVELOPMENT_GROUP = WIDX_START,
        WIDX_LAST_DEVELOPMENT_GROUP,
        WIDX_LAST_DEVELOPMENT_BUTTON,

        WIDX_TRANSPORT_RIDES = WIDX_START,
        WIDX_GENTLE_RIDES,
        WIDX_ROLLER_COASTERS,
        WIDX_THRILL_RIDES,
        WIDX_WATER_RIDES,
        WIDX_SHOPS_AND_STALLS,
        WIDX_SCENERY_AND_THEMING,

        WIDX_RESEARCH_FUNDING = WIDX_START,
        WIDX_RESEARCH_FUNDING_DROPDOWN_BUTTON,
    };

#pragma region Widgets

    // clang-format off
    static constexpr auto kResearchWindowMainWidgets = makeWidgets(
        makeWindowShim(STR_RESEARCH_AND_DEVELOPMENT, kWindowSizeDevelopment),
        makeWidget({ 0, 43 }, { kWindowSizeDevelopment.width, kWindowSizeDevelopment.height - 43 }, WidgetType::resize,WindowColour::secondary),
        Widgets::Tab({ 3, 17 }, STR_RESEARCH_AND_DEVELOPMENT_TIP),
        Widgets::Tab({ 34, 17 }, STR_RESEARCH_PRIORITIES_TIP),
        Widgets::Tab({ 65, 17 }, STR_RESEARCH_FUNDING_TIP)
    );

    static constexpr auto kResearchWindowDevelopmentWidgets = makeWidgets(
        kResearchWindowMainWidgets,
        makeWidget({  3,  47}, {kWindowSizeDevelopment.width - 10,  70}, WidgetType::groupbox, WindowColour::tertiary,  STR_CURRENTLY_IN_DEVELOPMENT                                   ),
        makeWidget({  3, 124}, {kWindowSizeDevelopment.width - 10,  65}, WidgetType::groupbox, WindowColour::tertiary,  STR_LAST_DEVELOPMENT                                           ),
        makeWidget({265, 161}, {                               24,  24}, WidgetType::flatBtn,  WindowColour::tertiary,  0xFFFFFFFF,                       STR_RESEARCH_SHOW_DETAILS_TIP)
    );

    static constexpr auto kResearchWindowPrioritiesWidgets = makeWidgets(
        kResearchWindowMainWidgets,
        Widgets::Checkbox({  8, 47}, {kWindowSizePriorities.width - 16,  12},                    WindowColour::tertiary, STR_RESEARCH_NEW_TRANSPORT_RIDES,     STR_RESEARCH_NEW_TRANSPORT_RIDES_TIP        ),
        Widgets::Checkbox({  8, 60}, {kWindowSizePriorities.width - 16,  12},                    WindowColour::tertiary, STR_RESEARCH_NEW_GENTLE_RIDES,        STR_RESEARCH_NEW_GENTLE_RIDES_TIP           ),
        Widgets::Checkbox({  8, 73}, {kWindowSizePriorities.width - 16,  12},                    WindowColour::tertiary, STR_RESEARCH_NEW_ROLLER_COASTERS,     STR_RESEARCH_NEW_ROLLER_COASTERS_TIP        ),
        Widgets::Checkbox({  8, 86}, {kWindowSizePriorities.width - 16,  12},                    WindowColour::tertiary, STR_RESEARCH_NEW_THRILL_RIDES,        STR_RESEARCH_NEW_THRILL_RIDES_TIP           ),
        Widgets::Checkbox({  8, 99}, {kWindowSizePriorities.width - 16,  12},                    WindowColour::tertiary, STR_RESEARCH_NEW_WATER_RIDES,         STR_RESEARCH_NEW_WATER_RIDES_TIP            ),
        Widgets::Checkbox({  8, 112}, {kWindowSizePriorities.width - 16,  12},                    WindowColour::tertiary, STR_RESEARCH_NEW_SHOPS_AND_STALLS,    STR_RESEARCH_NEW_SHOPS_AND_STALLS_TIP       ),
        Widgets::Checkbox({  8, 125}, {kWindowSizePriorities.width - 16,  12},                    WindowColour::tertiary, STR_RESEARCH_NEW_SCENERY_AND_THEMING, STR_RESEARCH_NEW_SCENERY_AND_THEMING_TIP    )
    );
    
    static constexpr auto kResearchWindowFundingWidgets = makeWidgets(
        kResearchWindowMainWidgets,
        // N.B.: 2 widgets
        makeDropdownWidgets({ 3, 47}, { kWindowSizeFunding.width - 6, 14 }, WidgetType::dropdownMenu, WindowColour::tertiary, kStringIdEmpty, STR_SELECT_LEVEL_OF_RESEARCH_AND_DEVELOPMENT)
    );

    static constexpr std::span<const Widget> kResearchWindowPageWidgets[] = {
        kResearchWindowDevelopmentWidgets,
        kResearchWindowPrioritiesWidgets,
        kResearchWindowFundingWidgets,
    };
    // clang-format on

#pragma endregion

    static constexpr int32_t kResearchWindowTabAnimationDivisors[] = {
        2,
        2,
        2,
    };
    static_assert(std::size(kResearchWindowTabAnimationDivisors) == WINDOW_RESEARCH_PAGE_COUNT);

    static constexpr int32_t kResearchWindowTabAnimationLoops[] = {
        8 * 2,
        7 * 2,
        8 * 2,
    };

    static constexpr StringId kResearchStageNames[] = {
        STR_RESEARCH_STAGE_INITIAL_RESEARCH,
        STR_RESEARCH_STAGE_DESIGNING,
        STR_RESEARCH_STAGE_COMPLETING_DESIGN,
        STR_RESEARCH_STAGE_UNKNOWN,
    };

    class ResearchWindow final : public Window
    {
    public:
        void onOpen() override
        {
            setPage(WINDOW_RESEARCH_PAGE_DEVELOPMENT);
            ResearchUpdateUncompletedTypes();
        }

        void setPage(int32_t newPageIndex)
        {
            if (page == newPageIndex && !widgets.empty())
                return;

            page = newPageIndex;
            currentFrame = 0;

            invalidate();

            if (newPageIndex == WINDOW_RESEARCH_PAGE_DEVELOPMENT)
                height = kWindowSizeDevelopment.height;
            else if (newPageIndex == WINDOW_RESEARCH_PAGE_PRIORITIES)
                height = kWindowSizePriorities.height;
            else
                height = kWindowSizeFunding.height;

            invalidate();

            setWidgets(kResearchWindowPageWidgets[newPageIndex]);
        }

        void onUpdate() override
        {
            // Tab animation
            if (++currentFrame >= kResearchWindowTabAnimationLoops[page])
                currentFrame = 0;

            invalidateWidget(WIDX_TAB_1_DEVELOPMENT + page);
        }

        void onMouseDown(WidgetIndex widgetIndex) override
        {
            if (page == WINDOW_RESEARCH_PAGE_FUNDING)
            {
                onMouseDownFunding(widgetIndex);
            }
        }

        void onMouseUp(WidgetIndex widgetIndex) override
        {
            // Switch tab or close
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                {
                    close();
                    break;
                }
                case WIDX_TAB_1_DEVELOPMENT:
                case WIDX_TAB_2_PRIORITIES:
                case WIDX_TAB_3_FUNDING:
                {
                    setPage(widgetIndex - WIDX_TAB_1_DEVELOPMENT);
                    break;
                }
            }

            // Process mouse up for specific tab
            switch (page)
            {
                case WINDOW_RESEARCH_PAGE_DEVELOPMENT:
                {
                    onMouseUpDevelopment(widgetIndex);
                    break;
                }
                case WINDOW_RESEARCH_PAGE_PRIORITIES:
                {
                    onMouseUpPriorities(widgetIndex);
                    break;
                }
            }
        }

        void onDropdown(WidgetIndex widgetIndex, int32_t selectedIndex) override
        {
            if (page == WINDOW_RESEARCH_PAGE_FUNDING)
            {
                onDropdownFunding(widgetIndex, selectedIndex);
            }
        }

        void onPrepareDraw() override
        {
            const auto& gameState = getGameState();
            const bool canSetPriorities = gameState.researchProgressStage != RESEARCH_STAGE_FINISHED_ALL;
            const bool canSetFunding = !gameState.park.flags.has(ParkFlag::noMoney) && canSetPriorities;

            setWidgetEnabled(WIDX_TAB_2_PRIORITIES, canSetPriorities);
            setWidgetEnabled(WIDX_TAB_3_FUNDING, canSetFunding);

            if ((!canSetPriorities && page == WINDOW_RESEARCH_PAGE_PRIORITIES)
                || (!canSetFunding && page == WINDOW_RESEARCH_PAGE_FUNDING))
            {
                setPage(WINDOW_RESEARCH_PAGE_DEVELOPMENT);
                return;
            }

            for (auto i = 0; i < WINDOW_RESEARCH_PAGE_COUNT; i++)
            {
                setWidgetPressed(WIDX_TAB_1_DEVELOPMENT + i, false);
            }

            setWidgetPressed(WIDX_TAB_1_DEVELOPMENT + page, true);

            switch (page)
            {
                case WINDOW_RESEARCH_PAGE_DEVELOPMENT:
                {
                    onPrepareDrawDevelopment();
                    break;
                }
                case WINDOW_RESEARCH_PAGE_PRIORITIES:
                {
                    onPrepareDrawPriorities();
                    break;
                }
                case WINDOW_RESEARCH_PAGE_FUNDING:
                {
                    onPrepareDrawFunding();
                    break;
                }
            }
        }

        void onDraw(Drawing::RenderTarget& rt) override
        {
            drawWidgets(rt);
            drawTabImages(rt);

            switch (page)
            {
                case WINDOW_RESEARCH_PAGE_DEVELOPMENT:
                {
                    onDrawDevelopment(rt);
                    break;
                }
                case WINDOW_RESEARCH_PAGE_FUNDING:
                {
                    onDrawFunding(rt);
                    break;
                }
            }
        }

    private:
        void drawTabImage(Drawing::RenderTarget& rt, int32_t tabPage, int32_t spriteIndex)
        {
            WidgetIndex widgetIndex = WIDX_TAB_1_DEVELOPMENT + tabPage;

            if (!isWidgetDisabled(widgetIndex))
            {
                if (page == tabPage)
                {
                    int32_t frame = currentFrame / kResearchWindowTabAnimationDivisors[page];
                    if (tabPage == WINDOW_RESEARCH_PAGE_DEVELOPMENT)
                        frame %= 8;
                    spriteIndex += frame;
                }

                GfxDrawSprite(
                    rt, ImageId(spriteIndex),
                    windowPos + ScreenCoordsXY{ widgets[widgetIndex].left, widgets[widgetIndex].top });
            }
        }

        void drawTabImages(Drawing::RenderTarget& rt)
        {
            drawTabImage(rt, WINDOW_RESEARCH_PAGE_DEVELOPMENT, SPR_TAB_FINANCES_RESEARCH_0);
            drawTabImage(rt, WINDOW_RESEARCH_PAGE_PRIORITIES, SPR_TAB_STAFF_OPTIONS_0);
            drawTabImage(rt, WINDOW_RESEARCH_PAGE_FUNDING, SPR_TAB_FINANCES_SUMMARY_0);
        }

#pragma region Development page

        void onMouseUpDevelopment(WidgetIndex widgetIndex) const
        {
            if (widgetIndex == WIDX_LAST_DEVELOPMENT_BUTTON)
            {
                const auto& gameState = getGameState();
                News::OpenSubject(News::ItemType::research, gameState.researchLastItem->rawValue);
            }
        }

        void onPrepareDrawDevelopment()
        {
            widgets[WIDX_LAST_DEVELOPMENT_BUTTON].setHidden();

            // Display button to link to the last development, if there is one
            const auto& gameState = getGameState();
            if (gameState.researchLastItem.has_value())
            {
                auto type = gameState.researchLastItem->type;
                widgets[WIDX_LAST_DEVELOPMENT_BUTTON].setVisible();
                const auto image = type == Research::EntryType::ride ? SPR_NEW_RIDE : SPR_NEW_SCENERY;
                widgets[WIDX_LAST_DEVELOPMENT_BUTTON].image = ImageId(image);
            }
        }

        void onDrawDevelopment(Drawing::RenderTarget& rt)
        {
            const auto& gameState = getGameState();

            auto screenCoords = windowPos + ScreenCoordsXY{ 10, widgets[WIDX_CURRENTLY_IN_DEVELOPMENT_GROUP].top + 12 };

            if (gameState.researchProgressStage == RESEARCH_STAGE_FINISHED_ALL)
            {
                // Research type
                auto ft = Formatter();
                ft.Add<StringId>(STR_RESEARCH_UNKNOWN);
                drawTextWrapped(rt, screenCoords, 296, STR_RESEARCH_TYPE_LABEL, ft);
                screenCoords.y += 25;

                // Progress
                ft = Formatter();
                ft.Add<StringId>(STR_RESEARCH_COMPLETED_AL);
                drawTextWrapped(rt, screenCoords, 296, STR_RESEARCH_PROGRESS_LABEL, ft);
                screenCoords.y += 15;

                // Expected
                ft = Formatter();
                ft.Add<StringId>(STR_RESEARCH_STAGE_UNKNOWN);
                drawText(rt, screenCoords, STR_RESEARCH_EXPECTED_LABEL, ft);
            }
            else
            {
                // Research type
                auto ft = Formatter();
                StringId label = STR_RESEARCH_TYPE_LABEL;
                if (gameState.researchProgressStage == RESEARCH_STAGE_INITIAL_RESEARCH)
                {
                    ft.Add<StringId>(STR_RESEARCH_UNKNOWN);
                }
                else if (gameState.researchProgressStage == RESEARCH_STAGE_DESIGNING)
                {
                    ft.Add<StringId>(gameState.researchNextItem->getCategoryName());
                }
                else if (gameState.researchNextItem->type == Research::EntryType::ride)
                {
                    const auto& rtd = GetRideTypeDescriptor(gameState.researchNextItem->baseRideType);
                    if (rtd.flags.has(RtdFlag::listVehiclesSeparately))
                    {
                        ft.Add<StringId>(gameState.researchNextItem->getName());
                    }
                    else if (gameState.researchNextItem->flags & RESEARCH_ENTRY_FLAG_FIRST_OF_TYPE)
                    {
                        ft.Add<StringId>(rtd.Naming.Name);
                    }
                    else
                    {
                        ft.Add<StringId>(gameState.researchNextItem->getName());
                        ft.Add<StringId>(rtd.Naming.Name);
                        label = STR_RESEARCH_TYPE_LABEL_VEHICLE;
                    }
                }
                else
                {
                    ft.Add<StringId>(gameState.researchNextItem->getName());
                }
                drawTextWrapped(rt, screenCoords, 296, label, ft);
                screenCoords.y += 25;

                // Progress
                ft = Formatter();
                ft.Add<StringId>(kResearchStageNames[gameState.researchProgressStage]);
                drawTextWrapped(rt, screenCoords, 296, STR_RESEARCH_PROGRESS_LABEL, ft);
                screenCoords.y += 15;

                // Expected
                ft = Formatter();
                if (gameState.researchProgressStage != RESEARCH_STAGE_INITIAL_RESEARCH && gameState.researchExpectedDay != 255)
                {
                    // TODO: Should probably use game date format setting
                    ft.Add<StringId>(STR_RESEARCH_EXPECTED_FORMAT);
                    ft.Add<StringId>(DateDayNames[gameState.researchExpectedDay]);
                    ft.Add<StringId>(DateGameMonthNames[gameState.researchExpectedMonth]);
                }
                else
                {
                    ft.Add<StringId>(STR_RESEARCH_STAGE_UNKNOWN);
                }
                drawText(rt, screenCoords, STR_RESEARCH_EXPECTED_LABEL, ft);
            }

            // Last development
            screenCoords = windowPos + ScreenCoordsXY{ 10, widgets[WIDX_LAST_DEVELOPMENT_GROUP].top + 12 };

            if (gameState.researchLastItem.has_value())
            {
                StringId lastDevelopmentFormat = kStringIdEmpty;
                auto ft = Formatter();
                if (gameState.researchLastItem->type == Research::EntryType::scenery)
                {
                    lastDevelopmentFormat = STR_RESEARCH_SCENERY_LABEL;
                    ft.Add<StringId>(gameState.researchLastItem->getName());
                }
                else
                {
                    lastDevelopmentFormat = STR_RESEARCH_RIDE_LABEL;
                    const auto& rtd = GetRideTypeDescriptor(gameState.researchLastItem->baseRideType);
                    if (rtd.flags.has(RtdFlag::listVehiclesSeparately))
                    {
                        ft.Add<StringId>(gameState.researchLastItem->getName());
                    }
                    else if (gameState.researchLastItem->flags & RESEARCH_ENTRY_FLAG_FIRST_OF_TYPE)
                    {
                        ft.Add<StringId>(rtd.Naming.Name);
                    }
                    else
                    {
                        ft.Add<StringId>(gameState.researchLastItem->getName());
                        ft.Add<StringId>(rtd.Naming.Name);
                        lastDevelopmentFormat = STR_RESEARCH_VEHICLE_LABEL;
                    }
                }

                drawTextWrapped(rt, screenCoords, 266, lastDevelopmentFormat, ft);
            }
        }
#pragma endregion

#pragma region Priorities page

        void onMouseUpPriorities(WidgetIndex widgetIndex) const
        {
            switch (widgetIndex)
            {
                case WIDX_TRANSPORT_RIDES:
                case WIDX_GENTLE_RIDES:
                case WIDX_ROLLER_COASTERS:
                case WIDX_THRILL_RIDES:
                case WIDX_WATER_RIDES:
                case WIDX_SHOPS_AND_STALLS:
                case WIDX_SCENERY_AND_THEMING:
                {
                    auto category = static_cast<ResearchCategory>(widgetIndex - WIDX_TRANSPORT_RIDES);

                    const auto& gameState = getGameState();
                    auto activeResearchTypes = gameState.researchPriorities;
                    activeResearchTypes.flip(category);
                    auto gameAction = GameActions::ParkSetResearchFundingAction(
                        activeResearchTypes, gameState.researchFundingLevel);
                    GameActions::Execute(&gameAction, getGameState());
                    break;
                }
            }
        }

        void onPrepareDrawPriorities()
        {
            const auto& gameState = getGameState();

            // Checkboxes
            const ResearchPriorities activeResearchTypes = gameState.researchPriorities;
            int32_t uncompletedResearchTypes = gameState.researchUncompletedCategories;
            for (int32_t i = 0; i < 7; i++)
            {
                auto researchCategory = static_cast<ResearchCategory>(i);
                int32_t mask = 1 << i;
                const WidgetIndex widgetIdx = WIDX_TRANSPORT_RIDES + i;
                const bool uncompleted = (uncompletedResearchTypes & mask) != 0;
                setWidgetDisabled(widgetIdx, !uncompleted);
                setWidgetPressed(widgetIdx, uncompleted && activeResearchTypes.has(researchCategory));
            }
        }

#pragma endregion

#pragma region Funding page

        void onMouseDownFunding(WidgetIndex widgetIndex)
        {
            if (widgetIndex != WIDX_RESEARCH_FUNDING_DROPDOWN_BUTTON)
                return;

            Widget* dropdownWidget = &widgets[widgetIndex - 1];

            for (std::size_t i = 0; i < std::size(kResearchFundingLevelNames); i++)
            {
                gDropdown.items[i] = Dropdown::MenuLabel(kResearchFundingLevelNames[i]);
            }
            WindowDropdownShowTextCustomWidth(
                { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(), colours[1],
                0, {}, 4, dropdownWidget->width() - 4);

            const auto& gameState = getGameState();
            int32_t currentResearchLevel = gameState.researchFundingLevel;
            gDropdown.items[currentResearchLevel].setChecked(true);
        }

        void onDropdownFunding(WidgetIndex widgetIndex, int32_t selectedIndex) const
        {
            if (widgetIndex != WIDX_RESEARCH_FUNDING_DROPDOWN_BUTTON)
                return;

            if (selectedIndex == -1)
                return;

            const auto& gameState = getGameState();
            auto gameAction = GameActions::ParkSetResearchFundingAction(gameState.researchPriorities, selectedIndex);
            GameActions::Execute(&gameAction, getGameState());
        }

        void onPrepareDrawFunding()
        {
            const auto& gameState = getGameState();

            // Current funding
            int32_t currentResearchLevel = gameState.researchFundingLevel;
            widgets[WIDX_RESEARCH_FUNDING].text = kResearchFundingLevelNames[currentResearchLevel];
        }

        void onDrawFunding(Drawing::RenderTarget& rt) const
        {
            const auto& gameState = getGameState();
            int32_t currentResearchLevel = gameState.researchFundingLevel;
            auto ft = Formatter();
            ft.Add<money64>(kResearchCosts[currentResearchLevel]);
            drawText(
                rt, windowPos + ScreenCoordsXY{ 10, widgets[WIDX_RESEARCH_FUNDING].bottom + 3 }, STR_RESEARCH_COST_PER_MONTH,
                ft);
        }

#pragma endregion
    };

    WindowBase* ResearchOpen()
    {
        auto* windowMgr = GetWindowManager();
        auto* window = windowMgr->FocusOrCreate<ResearchWindow>(
            WindowClass::research, kWindowSizeDevelopment, WindowFlag::higherContrastOnPress);
        window->setPage(WINDOW_RESEARCH_PAGE_DEVELOPMENT);
        return window;
    }
} // namespace OpenRCT2::Ui::Windows

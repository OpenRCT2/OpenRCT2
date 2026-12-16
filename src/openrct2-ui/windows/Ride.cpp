/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include <cassert>
#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <openrct2-ui/UiStringIds.h>
#include <openrct2-ui/interface/Dropdown.h>
#include <openrct2-ui/interface/Theme.h>
#include <openrct2-ui/interface/Widget.h>
#include <openrct2-ui/interface/Window.h>
#include <openrct2-ui/widget/CheckboxWidget.h>
#include <openrct2-ui/widget/TabWidget.h>
#include <openrct2-ui/windows/Windows.h>
#include <openrct2/Cheats.h>
#include <openrct2/Context.h>
#include <openrct2/Diagnostic.h>
#include <openrct2/Game.h>
#include <openrct2/GameState.h>
#include <openrct2/Limits.h>
#include <openrct2/OpenRCT2.h>
#include <openrct2/SpriteIds.h>
#include <openrct2/actions/GameActionResult.h>
#include <openrct2/actions/GameActionRunner.h>
#include <openrct2/actions/ResultWithMessage.h>
#include <openrct2/actions/park/ParkSetParameterAction.h>
#include <openrct2/actions/ride/RideSetAppearanceAction.h>
#include <openrct2/actions/ride/RideSetColourSchemeAction.h>
#include <openrct2/actions/ride/RideSetNameAction.h>
#include <openrct2/actions/ride/RideSetPriceAction.h>
#include <openrct2/actions/ride/RideSetSettingAction.h>
#include <openrct2/actions/ride/RideSetStatusAction.h>
#include <openrct2/actions/ride/RideSetVehicleAction.h>
#include <openrct2/actions/ride/RideSetVisibilityAction.h>
#include <openrct2/audio/Audio.h>
#include <openrct2/config/Config.h>
#include <openrct2/core/String.hpp>
#include <openrct2/core/UnitConversion.h>
#include <openrct2/drawing/ColourMap.h>
#include <openrct2/drawing/Drawing.Screen.h>
#include <openrct2/drawing/Drawing.Sprite.h>
#include <openrct2/drawing/Drawing.String.h>
#include <openrct2/drawing/Drawing.h>
#include <openrct2/drawing/Rectangle.h>
#include <openrct2/drawing/Text.h>
#include <openrct2/entity/EntityList.h>
#include <openrct2/entity/Staff.h>
#include <openrct2/interface/Viewport.h>
#include <openrct2/localisation/Currency.h>
#include <openrct2/localisation/Formatter.h>
#include <openrct2/localisation/Formatting.h>
#include <openrct2/localisation/LocalisationService.h>
#include <openrct2/network/Network.h>
#include <openrct2/object/MusicObject.h>
#include <openrct2/object/ObjectLimits.h>
#include <openrct2/object/ObjectManager.h>
#include <openrct2/object/PeepAnimationsObject.h>
#include <openrct2/object/StationObject.h>
#include <openrct2/ride/RideConstruction.h>
#include <openrct2/ride/RideData.h>
#include <openrct2/ride/ShopItem.h>
#include <openrct2/ride/TrackData.h>
#include <openrct2/ride/TrackDesign.h>
#include <openrct2/ride/TrackDesignRepository.h>
#include <openrct2/ride/Vehicle.h>
#include <openrct2/ride/ted/TrackElementDescriptor.h>
#include <openrct2/ui/WindowManager.h>
#include <openrct2/util/Util.h>
#include <openrct2/windows/Intent.h>
#include <openrct2/world/Map.h>
#include <openrct2/world/Park.h>
#include <openrct2/world/tile_element/EntranceElement.h>
#include <openrct2/world/tile_element/TrackElement.h>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace OpenRCT2::Drawing;
using namespace OpenRCT2::TrackMetadata;

namespace OpenRCT2::Ui::Windows
{
    static constexpr int32_t kMinimumWindowWidth = 316;

    static constexpr StringId kWindowTitle = STR_RIDE_WINDOW_TITLE;
    static constexpr ScreenSize kWindowSize = { kMinimumWindowWidth, 207 };

    enum
    {
        WINDOW_RIDE_PAGE_MAIN,
        WINDOW_RIDE_PAGE_VEHICLE,
        WINDOW_RIDE_PAGE_OPERATING,
        WINDOW_RIDE_PAGE_MAINTENANCE,
        WINDOW_RIDE_PAGE_COLOUR,
        WINDOW_RIDE_PAGE_MUSIC,
        WINDOW_RIDE_PAGE_MEASUREMENTS,
        WINDOW_RIDE_PAGE_GRAPHS,
        WINDOW_RIDE_PAGE_INCOME,
        WINDOW_RIDE_PAGE_CUSTOMER,
        WINDOW_RIDE_PAGE_COUNT
    };

#pragma region Widgets

    enum WindowRideWidgetIdx : WidgetIndex
    {
        WIDX_BACKGROUND,
        WIDX_TITLE,
        WIDX_CLOSE,
        WIDX_PAGE_BACKGROUND,
        WIDX_TAB_1,
        WIDX_TAB_2,
        WIDX_TAB_3,
        WIDX_TAB_4,
        WIDX_TAB_5,
        WIDX_TAB_6,
        WIDX_TAB_7,
        WIDX_TAB_8,
        WIDX_TAB_9,
        WIDX_TAB_10,

        WIDX_VIEWPORT = 14,
        WIDX_VIEW,
        WIDX_VIEW_DROPDOWN,
        WIDX_STATUS,
        WIDX_OPEN,
        WIDX_CONSTRUCTION,
        WIDX_RENAME,
        WIDX_LOCATE,
        WIDX_DEMOLISH,
        WIDX_CLOSE_LIGHT,
        WIDX_SIMULATE_LIGHT,
        WIDX_TEST_LIGHT,
        WIDX_OPEN_LIGHT,

        WIDX_VEHICLE_TYPE = 14,
        WIDX_VEHICLE_TYPE_DROPDOWN,
        WIDX_VEHICLE_REVERSED_TRAINS_CHECKBOX,
        WIDX_VEHICLE_TRAINS_PREVIEW,
        WIDX_VEHICLE_TRAINS,
        WIDX_VEHICLE_TRAINS_INCREASE,
        WIDX_VEHICLE_TRAINS_DECREASE,
        WIDX_VEHICLE_CARS_PER_TRAIN,
        WIDX_VEHICLE_CARS_PER_TRAIN_INCREASE,
        WIDX_VEHICLE_CARS_PER_TRAIN_DECREASE,

        WIDX_MODE_GROUP = 14,
        WIDX_MODE,
        WIDX_MODE_DROPDOWN,
        WIDX_MODE_TWEAK_LABEL,
        WIDX_MODE_TWEAK,
        WIDX_MODE_TWEAK_INCREASE,
        WIDX_MODE_TWEAK_DECREASE,
        WIDX_LIFT_HILL_SPEED_LABEL,
        WIDX_LIFT_HILL_SPEED,
        WIDX_LIFT_HILL_SPEED_INCREASE,
        WIDX_LIFT_HILL_SPEED_DECREASE,
        WIDX_OPERATE_NUMBER_OF_CIRCUITS_LABEL,
        WIDX_OPERATE_NUMBER_OF_CIRCUITS,
        WIDX_OPERATE_NUMBER_OF_CIRCUITS_INCREASE,
        WIDX_OPERATE_NUMBER_OF_CIRCUITS_DECREASE,
        WIDX_LOAD_GROUP,
        WIDX_LOAD_CHECKBOX,
        WIDX_LOAD,
        WIDX_LOAD_DROPDOWN,
        WIDX_LEAVE_WHEN_ANOTHER_ARRIVES_CHECKBOX,
        WIDX_MINIMUM_LENGTH_CHECKBOX,
        WIDX_MINIMUM_LENGTH,
        WIDX_MINIMUM_LENGTH_INCREASE,
        WIDX_MINIMUM_LENGTH_DECREASE,
        WIDX_MAXIMUM_LENGTH_CHECKBOX,
        WIDX_MAXIMUM_LENGTH,
        WIDX_MAXIMUM_LENGTH_INCREASE,
        WIDX_MAXIMUM_LENGTH_DECREASE,
        WIDX_SYNCHRONISE_WITH_ADJACENT_STATIONS_CHECKBOX,
        WIDX_RIDE_TYPE_GROUP,
        WIDX_RIDE_TYPE,
        WIDX_RIDE_TYPE_DROPDOWN,

        WIDX_RELIABILITY_BAR = 14,
        WIDX_DOWN_TIME_BAR,
        WIDX_INSPECTION_INTERVAL,
        WIDX_INSPECTION_INTERVAL_DROPDOWN,
        WIDX_LOCATE_MECHANIC,
        WIDX_REFURBISH_RIDE,
        WIDX_FORCE_BREAKDOWN,

        WIDX_PRIMARY_PREVIEW_GROUP = 14,
        WIDX_PRIMARY_PREVIEW,
        WIDX_TRACK_COLOUR_SCHEME,
        WIDX_TRACK_COLOUR_SCHEME_DROPDOWN,
        WIDX_TRACK_MAIN_COLOUR,
        WIDX_TRACK_ADDITIONAL_COLOUR,
        WIDX_TRACK_SUPPORT_COLOUR,
        WIDX_PAINT_INDIVIDUAL_AREA,
        WIDX_SELL_ITEM_RANDOM_COLOUR_CHECKBOX,
        WIDX_MAZE_STYLE,
        WIDX_MAZE_STYLE_DROPDOWN,
        WIDX_VISIBILITY_DROPDOWN,

        WIDX_SECONDARY_PREVIEW_GROUP,
        WIDX_SECONDARY_PREVIEW,
        WIDX_ENTRANCE_STYLE,
        WIDX_ENTRANCE_STYLE_DROPDOWN,

        WIDX_VEHICLE_PREVIEW_GROUP,
        WIDX_VEHICLE_PREVIEW,
        WIDX_VEHICLE_COLOUR_SCHEME,
        WIDX_VEHICLE_COLOUR_SCHEME_DROPDOWN,
        WIDX_VEHICLE_COLOUR_INDEX,
        WIDX_VEHICLE_COLOUR_INDEX_DROPDOWN,
        WIDX_VEHICLE_BODY_COLOUR,
        WIDX_VEHICLE_TRIM_COLOUR,
        WIDX_VEHICLE_TERTIARY_COLOUR,
        WIDX_RANDOMISE_VEHICLE_COLOURS,

        WIDX_PLAY_MUSIC = 14,
        WIDX_MUSIC,
        WIDX_MUSIC_DROPDOWN,
        WIDX_MUSIC_IMAGE,
        WIDX_MUSIC_DATA,

        WIDX_SAVE_TRACK_DESIGN = 14,
        WIDX_SELECT_NEARBY_SCENERY,
        WIDX_RESET_SELECTION,
        WIDX_SAVE_DESIGN,
        WIDX_CANCEL_DESIGN,

        WIDX_GRAPH = 14,
        WIDX_GRAPH_VELOCITY,
        WIDX_GRAPH_ALTITUDE,
        WIDX_GRAPH_VERTICAL,
        WIDX_GRAPH_LATERAL,

        WIDX_PRIMARY_PRICE_LABEL = 14,
        WIDX_PRIMARY_PRICE,
        WIDX_PRIMARY_PRICE_INCREASE,
        WIDX_PRIMARY_PRICE_DECREASE,
        WIDX_PRIMARY_PRICE_SAME_THROUGHOUT_PARK,
        WIDX_SECONDARY_PRICE_LABEL,
        WIDX_SECONDARY_PRICE,
        WIDX_SECONDARY_PRICE_INCREASE,
        WIDX_SECONDARY_PRICE_DECREASE,
        WIDX_SECONDARY_PRICE_SAME_THROUGHOUT_PARK,

        WIDX_SHOW_GUESTS_THOUGHTS = 14,
        WIDX_SHOW_GUESTS_ON_RIDE,
        WIDX_SHOW_GUESTS_QUEUING
    };

    // clang-format off
    constexpr int32_t kRCT1LightOffset = 4;

    static constexpr auto kMainRideWidgets = makeWidgets(
        makeWindowShim(kWindowTitle, kWindowSize),
        makeWidget({  0, 43}, {kMinimumWindowWidth, 137}, WidgetType::resize, WindowColour::secondary),
        Widgets::Tab({   3, 17 }, STR_VIEW_OF_RIDE_ATTRACTION_TIP),
        Widgets::Tab({  34, 17 }, STR_VEHICLE_DETAILS_AND_OPTIONS_TIP),
        Widgets::Tab({  65, 17 }, STR_OPERATING_OPTIONS_TIP),
        Widgets::Tab({  96, 17 }, STR_MAINTENANCE_OPTIONS_TIP),
        Widgets::Tab({ 127, 17 }, STR_COLOUR_SCHEME_OPTIONS_TIP),
        Widgets::Tab({ 158, 17 }, STR_SOUND_AND_MUSIC_OPTIONS_TIP),
        Widgets::Tab({ 189, 17 }, STR_MEASUREMENTS_AND_TEST_DATA_TIP),
        Widgets::Tab({ 220, 17 }, STR_GRAPHS_TIP),
        Widgets::Tab({ 251, 17 }, STR_INCOME_AND_COSTS_TIP),
        Widgets::Tab({ 282, 17 }, STR_CUSTOMER_INFORMATION_TIP)
    );

    // 0x009ADC34
    static constexpr auto _mainWidgets = makeWidgets(
        kMainRideWidgets,
        makeWidget({  3,  62}, {288, 107}, WidgetType::viewport,      WindowColour::secondary                                                                  ),
        makeWidget({ 35,  46}, {222,  14}, WidgetType::dropdownMenu,  WindowColour::secondary, kWidgetContentEmpty,                 STR_VIEW_SELECTION         ),
        makeWidget({245,  47}, { 11,  12}, WidgetType::button,        WindowColour::secondary, STR_DROPDOWN_GLYPH,                  STR_VIEW_SELECTION         ),
        makeWidget({  3, 167}, {288,  11}, WidgetType::labelCentred,  WindowColour::secondary                                                                  ),
        makeWidget({291,  46}, { 24,  24}, WidgetType::flatBtn,       WindowColour::secondary, kWidgetContentEmpty,                 STR_OPEN_CLOSE_OR_TEST_RIDE),
        makeWidget({291,  70}, { 24,  24}, WidgetType::flatBtn,       WindowColour::secondary, ImageId(SPR_CONSTRUCTION),           STR_CONSTRUCTION           ),
        makeWidget({291,  94}, { 24,  24}, WidgetType::flatBtn,       WindowColour::secondary, ImageId(SPR_RENAME),                 STR_NAME_RIDE_TIP          ),
        makeWidget({291, 118}, { 24,  24}, WidgetType::flatBtn,       WindowColour::secondary, ImageId(SPR_LOCATE),                 STR_LOCATE_SUBJECT_TIP     ),
        makeWidget({291, 142}, { 24,  24}, WidgetType::flatBtn,       WindowColour::secondary, ImageId(SPR_DEMOLISH),               STR_DEMOLISH_RIDE_TIP      ),
        makeWidget({296,  48}, { 14,  14}, WidgetType::imgBtn,        WindowColour::secondary, ImageId(SPR_G2_RCT1_CLOSE_BUTTON_0), STR_CLOSE_RIDE_TIP         ),
        makeWidget({296,  62}, { 14,  14}, WidgetType::imgBtn,        WindowColour::secondary, ImageId(SPR_G2_RCT1_TEST_BUTTON_0),  STR_SIMULATE_RIDE_TIP      ),
        makeWidget({296,  62}, { 14,  14}, WidgetType::imgBtn,        WindowColour::secondary, ImageId(SPR_G2_RCT1_TEST_BUTTON_0),  STR_TEST_RIDE_TIP          ),
        makeWidget({296,  76}, { 14,  14}, WidgetType::imgBtn,        WindowColour::secondary, ImageId(SPR_G2_RCT1_OPEN_BUTTON_0),  STR_OPEN_RIDE_TIP          )
    );

    // 0x009ADDA8
    static constexpr auto _vehicleWidgets = makeWidgets(
        kMainRideWidgets,
        makeWidget        ({  7,  50}, {302, 14}, WidgetType::dropdownMenu, WindowColour::secondary                                                          ),
        makeWidget        ({297,  51}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH                                      ),
        Widgets::Checkbox        ({  7, 137}, {302, 12},                           WindowColour::secondary, STR_OPTION_REVERSE_TRAINS, STR_OPTION_REVERSE_TRAINS_TIP),
        makeWidget        ({  7, 154}, {302, 43}, WidgetType::scroll,       WindowColour::secondary, kStringIdEmpty                                          ),
        makeHoldableSpinnerWidgets({  7, 203}, {145, 14}, WidgetType::spinner,      WindowColour::secondary, STR_RIDE_VEHICLE_COUNT,    STR_MAX_VEHICLES_TIP         ),
        makeHoldableSpinnerWidgets({164, 203}, {145, 14}, WidgetType::spinner,      WindowColour::secondary, kStringIdEmpty,            STR_MAX_CARS_PER_TRAIN_TIP   )
    );

    // 0x009ADEFC
    static constexpr auto _operatingWidgets = makeWidgets(
        kMainRideWidgets,
        // Operating mode group
        makeWidget                ({  3,   0}, {310, 67}, WidgetType::groupbox,     WindowColour::secondary, STR_OPERATING_MODE_GROUP                                                            ),
        makeWidget                ({  7,  47}, {302, 14}, WidgetType::dropdownMenu, WindowColour::secondary, kWidgetContentEmpty,                    STR_SELECT_OPERATING_MODE                   ),
        makeWidget                ({297,  48}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH,                     STR_SELECT_OPERATING_MODE                   ),
        makeWidget                ({ 21,  62}, {129, 12}, WidgetType::label,        WindowColour::secondary                                                                                      ),
        makeHoldableSpinnerWidgets({157,  62}, {152, 14}, WidgetType::spinner,      WindowColour::secondary, kStringIdEmpty                                                                      ), // NB: 3 widgets
        makeWidget                ({ 21,  78}, {129, 12}, WidgetType::label,        WindowColour::secondary, STR_LIFT_HILL_CHAIN_SPEED                                                           ),
        makeHoldableSpinnerWidgets({157,  77}, {152, 14}, WidgetType::spinner,      WindowColour::secondary, kStringIdEmpty                                                                      ), // NB: 3 widgets
        makeWidget                ({ 21,  94}, {129, 12}, WidgetType::label,        WindowColour::secondary, STR_NUMBER_OF_CIRCUITS,                 STR_NUMBER_OF_CIRCUITS_TIP                  ),
        makeHoldableSpinnerWidgets({157,  93}, {152, 14}, WidgetType::spinner,      WindowColour::secondary, kStringIdEmpty                                                                      ), // NB: 3 widgets

        // Load/wait/sync group
        makeWidget                ({  3,   0}, {310, 67}, WidgetType::groupbox,     WindowColour::secondary, STR_WAIT_AND_LOAD_GROUP                                                             ),
        Widgets::Checkbox         ({  7, 118}, { 80, 12},                           WindowColour::secondary, STR_WAIT_FOR,                           STR_WAIT_FOR_PASSENGERS_BEFORE_DEPARTING_TIP),
        makeWidget                ({ 87, 117}, {222, 14}, WidgetType::dropdownMenu, WindowColour::secondary                                                                                      ),
        makeWidget                ({297, 118}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH                                                                  ),
        Widgets::Checkbox         ({  7, 135}, {302, 12},                           WindowColour::secondary                                                                                      ),
        Widgets::Checkbox         ({  7, 151}, {150, 12},                           WindowColour::secondary, STR_MINIMUM_WAITING_TIME,               STR_MINIMUM_LENGTH_BEFORE_DEPARTING_TIP     ),
        makeHoldableSpinnerWidgets({157, 150}, {152, 14}, WidgetType::spinner,      WindowColour::secondary, kStringIdEmpty                                                                      ), // NB: 3 widgets
        Widgets::Checkbox         ({  7, 168}, {150, 12},                           WindowColour::secondary, STR_MAXIMUM_WAITING_TIME,               STR_MAXIMUM_LENGTH_BEFORE_DEPARTING_TIP     ),
        makeHoldableSpinnerWidgets({157, 167}, {152, 14}, WidgetType::spinner,      WindowColour::secondary, kStringIdEmpty                                                                      ), // NB: 3 widgets
        Widgets::Checkbox         ({  7, 184}, {302, 12},                           WindowColour::secondary, STR_SYNCHRONISE_WITH_ADJACENT_STATIONS, STR_SYNCHRONISE_WITH_ADJACENT_STATIONS_TIP  ),

        // Ride type group (cheat)
        makeWidget                ({  3,   0}, {310, 35}, WidgetType::groupbox,     WindowColour::secondary, STR_RIDE_TYPE_GROUP                                                                 ),
        makeWidget                ({  7, 225}, {302, 14}, WidgetType::dropdownMenu, WindowColour::secondary, kStringIdEmpty                                                                      ),
        makeWidget                ({297, 226}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH                                                                  )
    );

    // 0x009AE190
    static constexpr auto _maintenanceWidgets = makeWidgets(
        kMainRideWidgets,
        makeProgressBar({107,  47}, { 147, 12}, Drawing::Colour::brightGreen                                                                                                        ),
        makeProgressBar({107,  62}, { 147, 12}, Drawing::Colour::brightRed                                                                                                          ),
        makeWidget     ({107,  76}, { 202, 14}, WidgetType::dropdownMenu, WindowColour::secondary, kStringIdEmpty,            STR_SELECT_HOW_OFTEN_A_MECHANIC_SHOULD_CHECK_THIS_RIDE),
        makeWidget     ({297,  77}, {  11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH,        STR_SELECT_HOW_OFTEN_A_MECHANIC_SHOULD_CHECK_THIS_RIDE),
        makeWidget     ({289, 123}, {  24, 24}, WidgetType::flatBtn,      WindowColour::secondary, 0xFFFFFFFF,                STR_LOCATE_NEAREST_AVAILABLE_MECHANIC_TIP             ),
        makeWidget     ({265, 123}, {  24, 24}, WidgetType::flatBtn,      WindowColour::secondary, ImageId(SPR_CONSTRUCTION), STR_REFURBISH_RIDE_TIP                                ),
        makeWidget     ({241, 123}, {  24, 24}, WidgetType::flatBtn,      WindowColour::secondary, ImageId(SPR_NO_ENTRY),     STR_DEBUG_FORCE_BREAKDOWN_TIP                         )
    );

    // 0x009AE2A4
    static constexpr auto kVisibilityIcon = ImageId(SPR_G2_ICON_VISIBILITY_TOGGLE);
    static constexpr auto _colourWidgets = makeWidgets(
        kMainRideWidgets,

        // Primary preview area (tracks, mazes, shops)
        makeWidget({  3,   0}, {310, 67}, WidgetType::groupbox,     WindowColour::secondary, STR_TRACK_STYLE_GROUP                                                       ),
        makeWidget({  3,  49}, { 68, 47}, WidgetType::spinner,      WindowColour::secondary                                                                              ),
        makeWidget({ 74,  49}, {229, 14}, WidgetType::dropdownMenu, WindowColour::secondary, kStringIdEmpty                                                           ),
        makeWidget({301,  50}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH,            STR_COLOUR_SCHEME_TO_CHANGE_TIP              ),
        makeWidget({ 79,  74}, { 12, 12}, WidgetType::colourBtn,    WindowColour::secondary, 0xFFFFFFFF,                    STR_SELECT_MAIN_COLOUR_TIP                   ),
        makeWidget({ 99,  74}, { 12, 12}, WidgetType::colourBtn,    WindowColour::secondary, 0xFFFFFFFF,                    STR_SELECT_ADDITIONAL_COLOUR_1_TIP           ),
        makeWidget({119,  74}, { 12, 12}, WidgetType::colourBtn,    WindowColour::secondary, 0xFFFFFFFF,                    STR_SELECT_SUPPORT_STRUCTURE_COLOUR_TIP      ),
        makeWidget({289,  68}, { 24, 24}, WidgetType::flatBtn,      WindowColour::secondary, ImageId(SPR_PAINTBRUSH),       STR_PAINT_INDIVIDUAL_AREA_TIP                ),

        // Shops only
        Widgets::Checkbox({100,  74}, {239, 12},                    WindowColour::secondary, STR_RANDOM_COLOUR                                                           ),

        // Mazes only
        makeWidget({ 74,  49}, {229, 14}, WidgetType::dropdownMenu, WindowColour::secondary                                                                              ),
        makeWidget({301,  50}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH                                                          ),

        // Ride visibility cheat
        makeWidget({259,  68}, { 24, 24}, WidgetType::flatBtn,      WindowColour::secondary, kVisibilityIcon,               STR_MAKE_INVISIBLE_TIP                       ),

        // Secondary preview area (stations)
        makeWidget({  3,   0}, {310, 69}, WidgetType::groupbox,     WindowColour::secondary, STR_STATION_STYLE                                                           ),
        makeWidget({245, 101}, { 68, 49}, WidgetType::spinner,      WindowColour::secondary                                                                              ),
        makeWidget({103, 102}, {229, 14}, WidgetType::dropdownMenu, WindowColour::secondary, kStringIdEmpty                                                              ),
        makeWidget({230, 103}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH,            STR_SELECT_STYLE_OF_ENTRANCE_EXIT_STATION_TIP),

        // Ternary preview area (vehicles)
        makeWidget({  3,   0}, {310, 69}, WidgetType::groupbox,     WindowColour::secondary, STR_VEHICLE_STYLE_GROUP                                                     ),
        makeWidget({  3, 157}, { 68, 49}, WidgetType::scroll,       WindowColour::secondary, kStringIdEmpty                                                              ),
        makeWidget({ 74, 157}, {229, 14}, WidgetType::dropdownMenu, WindowColour::secondary, kStringIdEmpty                                                              ),
        makeWidget({301, 158}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH,            STR_SELECT_VEHICLE_COLOUR_SCHEME_TIP         ),
        makeWidget({ 74, 173}, {229, 14}, WidgetType::dropdownMenu, WindowColour::secondary                                                                              ),
        makeWidget({301, 174}, { 11, 12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH,            STR_SELECT_VEHICLE_TO_MODIFY_TIP             ),
        makeWidget({ 79, 190}, { 12, 12}, WidgetType::colourBtn,    WindowColour::secondary, 0xFFFFFFFF,                    STR_SELECT_MAIN_COLOUR_TIP                   ),
        makeWidget({ 99, 190}, { 12, 12}, WidgetType::colourBtn,    WindowColour::secondary, 0xFFFFFFFF,                    STR_SELECT_ADDITIONAL_COLOUR_1_TIP           ),
        makeWidget({119, 190}, { 12, 12}, WidgetType::colourBtn,    WindowColour::secondary, 0xFFFFFFFF,                    STR_SELECT_ADDITIONAL_COLOUR_2_TIP           ),
        makeWidget({139, 190}, {110, 14}, WidgetType::button,       WindowColour::secondary, STR_RANDOMISE_VEHICLE_COLOURS, STR_RANDOMISE_VEHICLE_COLOURS_TIP            )
    );

    // 0x009AE4C8
    static constexpr auto _musicWidgets = makeWidgets(
        kMainRideWidgets,
        Widgets::Checkbox({  7, 47}, {302,  12},                    WindowColour::secondary, STR_PLAY_MUSIC,     STR_SELECT_MUSIC_TIP      ),
        makeWidget({  7, 62}, {302,  14}, WidgetType::dropdownMenu, WindowColour::secondary, kStringIdEmpty                                ),
        makeWidget({297, 63}, { 11,  12}, WidgetType::button,       WindowColour::secondary, STR_DROPDOWN_GLYPH, STR_SELECT_MUSIC_STYLE_TIP),
        makeWidget({154, 90}, {114, 114}, WidgetType::flatBtn,      WindowColour::secondary                                                ),
        makeWidget({  7, 90}, {500, 450}, WidgetType::scroll,       WindowColour::secondary, SCROLL_BOTH                                   )
    );

    // 0x009AE5DC
    static constexpr auto _measurementWidgets = makeWidgets(
        kMainRideWidgets,
        makeWidget({288, 194}, { 24, 24}, WidgetType::flatBtn, WindowColour::secondary, ImageId(SPR_FLOPPY),       STR_SAVE_TRACK_DESIGN),
        makeWidget({  4, 127}, {154, 14}, WidgetType::button,  WindowColour::secondary, STR_SELECT_NEARBY_SCENERY                       ),
        makeWidget({158, 127}, {154, 14}, WidgetType::button,  WindowColour::secondary, STR_RESET_SELECTION                             ),
        makeWidget({  4, 177}, {154, 14}, WidgetType::button,  WindowColour::secondary, STR_DESIGN_SAVE                                 ),
        makeWidget({158, 177}, {154, 14}, WidgetType::button,  WindowColour::secondary, STR_DESIGN_CANCEL                               )
    );

    // 0x009AE710
    static constexpr auto _graphsWidgets = makeWidgets(
        kMainRideWidgets,
        makeWidget({  3,  46}, {306, 112}, WidgetType::scroll, WindowColour::secondary, SCROLL_HORIZONTAL,       STR_LOGGING_DATA_FROM_TIP                               ),
        makeWidget({  3, 163}, { 73,  14}, WidgetType::button, WindowColour::secondary, STR_RIDE_STATS_VELOCITY, STR_SHOW_GRAPH_OF_VELOCITY_AGAINST_TIME_TIP             ),
        makeWidget({ 76, 163}, { 73,  14}, WidgetType::button, WindowColour::secondary, STR_RIDE_STATS_ALTITUDE, STR_SHOW_GRAPH_OF_ALTITUDE_AGAINST_TIME_TIP             ),
        makeWidget({149, 163}, { 73,  14}, WidgetType::button, WindowColour::secondary, STR_RIDE_STATS_VERT_G,   STR_SHOW_GRAPH_OF_VERTICAL_ACCELERATION_AGAINST_TIME_TIP),
        makeWidget({222, 163}, { 73,  14}, WidgetType::button, WindowColour::secondary, STR_RIDE_STATS_LAT_G,    STR_SHOW_GRAPH_OF_LATERAL_ACCELERATION_AGAINST_TIME_TIP )
    );

    // 0x009AE844
    static constexpr auto _incomeWidgets = makeWidgets(
        kMainRideWidgets,
        makeWidget                ({ 19,  51}, {126, 14}, WidgetType::label,    WindowColour::secondary                                                                    ),
        makeHoldableSpinnerWidgets({147,  50}, {162, 14}, WidgetType::spinner,  WindowColour::secondary, kStringIdEmpty                                            ), // NB: 3 widgets
        Widgets::Checkbox         ({  5,  62}, {306, 13},                       WindowColour::secondary, STR_SAME_PRICE_THROUGHOUT_PARK, STR_SAME_PRICE_THROUGHOUT_PARK_TIP),
        makeWidget                ({ 19,  95}, {126, 14}, WidgetType::label,    WindowColour::secondary                                                            ),
        makeHoldableSpinnerWidgets({147,  94}, {162, 14}, WidgetType::spinner,  WindowColour::secondary, kStringIdEmpty                                            ), // NB: 3 widgets
        Widgets::Checkbox         ({  5, 106}, {306, 13},                       WindowColour::secondary, STR_SAME_PRICE_THROUGHOUT_PARK, STR_SAME_PRICE_THROUGHOUT_PARK_TIP)
    );

    // 0x009AE9C8
    static constexpr auto _customerWidgets = makeWidgets(
        kMainRideWidgets,
        makeWidget({289,  54}, {24, 24}, WidgetType::flatBtn, WindowColour::secondary, ImageId(SPR_SHOW_GUESTS_THOUGHTS_ABOUT_THIS_RIDE_ATTRACTION), STR_SHOW_GUESTS_THOUGHTS_ABOUT_THIS_RIDE_ATTRACTION_TIP),
        makeWidget({289,  78}, {24, 24}, WidgetType::flatBtn, WindowColour::secondary, ImageId(SPR_SHOW_GUESTS_ON_THIS_RIDE_ATTRACTION),             STR_SHOW_GUESTS_ON_THIS_RIDE_ATTRACTION_TIP            ),
        makeWidget({289, 102}, {24, 24}, WidgetType::flatBtn, WindowColour::secondary, ImageId(SPR_SHOW_GUESTS_QUEUING_FOR_THIS_RIDE_ATTRACTION),    STR_SHOW_GUESTS_QUEUING_FOR_THIS_RIDE_ATTRACTION_TIP   )
    );

    static constexpr std::span<const Widget> PageWidgets[] = {
        _mainWidgets,
        _vehicleWidgets,
        _operatingWidgets,
        _maintenanceWidgets,
        _colourWidgets,
        _musicWidgets,
        _measurementWidgets,
        _graphsWidgets,
        _incomeWidgets,
        _customerWidgets,
    };
    static_assert(std::size(PageWidgets) == WINDOW_RIDE_PAGE_COUNT);

    // clang-format on

#pragma endregion

    static void CancelScenerySelection();

    static bool _collectTrackDesignScenery = false;
    static int32_t _lastSceneryX = 0;
    static int32_t _lastSceneryY = 0;
    static std::unique_ptr<TrackDesign> _trackDesign;

    // Cached overall view for each ride
    // (Re)calculated when the ride window is opened
    struct RideOverallView
    {
        CoordsXYZ loc;
        ZoomLevel zoom;
    };

    static std::vector<RideOverallView> _rideOverallViewsCache = {};

    static constexpr std::array PageTabAnimationDivisor = {
        0, // WINDOW_RIDE_PAGE_MAIN
        0, // WINDOW_RIDE_PAGE_VEHICLE
        2, // WINDOW_RIDE_PAGE_OPERATING
        2, // WINDOW_RIDE_PAGE_MAINTENANCE
        4, // WINDOW_RIDE_PAGE_COLOUR
        2, // WINDOW_RIDE_PAGE_MUSIC
        8, // WINDOW_RIDE_PAGE_MEASUREMENTS
        8, // WINDOW_RIDE_PAGE_GRAPHS
        2, // WINDOW_RIDE_PAGE_INCOME
        0, // WINDOW_RIDE_PAGE_CUSTOMER
    };
    static_assert(std::size(PageTabAnimationDivisor) == WINDOW_RIDE_PAGE_COUNT);

    static constexpr std::array PageTabAnimationNumFrames = {
        0,  // WINDOW_RIDE_PAGE_MAIN
        0,  // WINDOW_RIDE_PAGE_VEHICLE
        4,  // WINDOW_RIDE_PAGE_OPERATING
        16, // WINDOW_RIDE_PAGE_MAINTENANCE
        8,  // WINDOW_RIDE_PAGE_COLOUR
        16, // WINDOW_RIDE_PAGE_MUSIC
        8,  // WINDOW_RIDE_PAGE_MEASUREMENTS
        8,  // WINDOW_RIDE_PAGE_GRAPHS
        8,  // WINDOW_RIDE_PAGE_INCOME
        0,  // WINDOW_RIDE_PAGE_CUSTOMER
    };
    static_assert(std::size(PageTabAnimationNumFrames) == WINDOW_RIDE_PAGE_COUNT);

    // clang-format off
    static constexpr std::array RatingNames = {
        STR_RATING_LOW,
        STR_RATING_MEDIUM,
        STR_RATING_HIGH,
        STR_RATING_VERY_HIGH,
        STR_RATING_EXTREME,
        STR_RATING_ULTRA_EXTREME,
    };
    static_assert(std::size(RatingNames) == 6);
    // clang-format on

    static constexpr std::array RideBreakdownReasonNames = {
        STR_RIDE_BREAKDOWN_SAFETY_CUT_OUT,          // BREAKDOWN_SAFETY_CUT_OUT
        STR_RIDE_BREAKDOWN_RESTRAINTS_STUCK_CLOSED, // BREAKDOWN_RESTRAINTS_STUCK_CLOSED
        STR_RIDE_BREAKDOWN_RESTRAINTS_STUCK_OPEN,   // BREAKDOWN_RESTRAINTS_STUCK_OPEN
        STR_RIDE_BREAKDOWN_DOORS_STUCK_CLOSED,      // BREAKDOWN_DOORS_STUCK_CLOSED
        STR_RIDE_BREAKDOWN_DOORS_STUCK_OPEN,        // BREAKDOWN_DOORS_STUCK_OPEN
        STR_RIDE_BREAKDOWN_VEHICLE_MALFUNCTION,     // BREAKDOWN_VEHICLE_MALFUNCTION
        STR_RIDE_BREAKDOWN_BRAKES_FAILURE,          // BREAKDOWN_BRAKES_FAILURE
        STR_RIDE_BREAKDOWN_CONTROL_FAILURE,         // BREAKDOWN_CONTROL_FAILURE
    };
    static_assert(std::size(RideBreakdownReasonNames) == kBreakdownCount);

    // Used in other places as well
    const StringId ColourSchemeNames[4] = {
        STR_MAIN_COLOUR_SCHEME,          // RideColourScheme::main
        STR_ALTERNATIVE_COLOUR_SCHEME_1, // RideColourScheme::additional1
        STR_ALTERNATIVE_COLOUR_SCHEME_2, // RideColourScheme::additional2
        STR_ALTERNATIVE_COLOUR_SCHEME_3, // RideColourScheme::additional3
    };
    static_assert(std::size(ColourSchemeNames) == kNumRideColourSchemes);

    static constexpr std::array VehicleLoadNames = {
        STR_QUARTER_LOAD,       //  WAIT_FOR_LOAD_QUARTER
        STR_HALF_LOAD,          //  WAIT_FOR_LOAD_HALF
        STR_THREE_QUARTER_LOAD, //  WAIT_FOR_LOAD_THREE_QUARTER
        STR_FULL_LOAD,          //  WAIT_FOR_LOAD_FULL
        STR_ANY_LOAD,           //  WAIT_FOR_LOAD_ANY
    };
    static_assert(std::size(VehicleLoadNames) == WAIT_FOR_LOAD_COUNT);

    static constexpr std::array VehicleColourSchemeNames = {
        STR_ALL_VEHICLES_IN_SAME_COLOURS,  // VehicleColourSettings::same,
        STR_DIFFERENT_COLOURS_PER,         // VehicleColourSettings::perTrain,
        STR_DIFFERENT_COLOURS_PER_VEHICLE, // VehicleColourSettings::perCar,
    };
    static_assert(std::size(VehicleColourSchemeNames) == kNumVehicleColourSettings);

    static constexpr std::array VehicleStatusNames = {
        STR_MOVING_TO_END_OF,          // Vehicle::Status::movingToEndOfStation
        STR_WAITING_FOR_PASSENGERS_AT, // Vehicle::Status::waitingForPassengers
        STR_WAITING_TO_DEPART,         // Vehicle::Status::waitingToDepart
        STR_DEPARTING,                 // Vehicle::Status::departing
        STR_TRAVELLING_AT_0,           // Vehicle::Status::travelling
        STR_ARRIVING_AT,               // Vehicle::Status::arriving
        STR_UNLOADING_PASSENGERS_AT,   // Vehicle::Status::unloadingPassengers
        STR_TRAVELLING_AT_1,           // Vehicle::Status::travellingBoat
        STR_CRASHING,                  // Vehicle::Status::crashing
        STR_CRASHED_0,                 // Vehicle::Status::crashed
        STR_TRAVELLING_AT_2,           // Vehicle::Status::travellingDodgems
        STR_SWINGING,                  // Vehicle::Status::swinging
        STR_ROTATING_0,                // Vehicle::Status::rotating
        STR_ROTATING_1,                // Vehicle::Status::ferrisWheelRotating
        STR_OPERATING_0,               // Vehicle::Status::simulatorOperating
        STR_SHOWING_FILM,              // Vehicle::Status::showingFilm
        STR_ROTATING_2,                // Vehicle::Status::spaceRingsOperating
        STR_OPERATING_1,               // Vehicle::Status::topSpinOperating
        STR_OPERATING_2,               // Vehicle::Status::hauntedHouseOperating
        STR_DOING_CIRCUS_SHOW,         // Vehicle::Status::doingCircusShow
        STR_OPERATING_3,               // Vehicle::Status::crookedHouseOperating
        STR_WAITING_FOR_CABLE_LIFT,    // Vehicle::Status::waitingForCableLift
        STR_TRAVELLING_AT_3,           // Vehicle::Status::travellingCableLift
        STR_STOPPING_0,                // Vehicle::Status::stopping
        STR_WAITING_FOR_PASSENGERS,    // Vehicle::Status::waitingForPassengers17
        STR_WAITING_TO_START,          // Vehicle::Status::waitingToStart
        STR_STARTING,                  // Vehicle::Status::starting
        STR_OPERATING,                 // Vehicle::Status::operating1A
        STR_STOPPING_1,                // Vehicle::Status::stopping1B
        STR_UNLOADING_PASSENGERS,      // Vehicle::Status::unloadingPassengers1C
        STR_STOPPED_BY_BLOCK_BRAKES,   // Vehicle::Status::stoppedByBlockBrakes
    };
    static_assert(std::size(VehicleStatusNames) == 31);

    static constexpr std::array SingleSessionVehicleStatusNames = {
        STR_STOPPING_0,             // Vehicle::Status::movingToEndOfStation
        STR_WAITING_FOR_PASSENGERS, // Vehicle::Status::waitingForPassengers
        STR_WAITING_TO_START,       // Vehicle::Status::waitingToDepart
        STR_STARTING,               // Vehicle::Status::departing
        STR_OPERATING,              // Vehicle::Status::travelling
        STR_STOPPING_1,             // Vehicle::Status::arriving
        STR_UNLOADING_PASSENGERS,   // Vehicle::Status::unloadingPassengers
    };
    static_assert(std::size(SingleSessionVehicleStatusNames) == 7);

    struct WindowRideMazeDesignOption
    {
        StringId text;
        uint32_t sprite;
    };

    static constexpr std::array MazeOptions = {
        WindowRideMazeDesignOption{ STR_RIDE_DESIGN_MAZE_BRICK_WALLS, SPR_RIDE_DESIGN_PREVIEW_MAZE_BRICK_WALLS },
        WindowRideMazeDesignOption{ STR_RIDE_DESIGN_MAZE_HEDGES, SPR_RIDE_DESIGN_PREVIEW_MAZE_HEDGES },
        WindowRideMazeDesignOption{ STR_RIDE_DESIGN_MAZE_ICE_BLOCKS, SPR_RIDE_DESIGN_PREVIEW_MAZE_ICE_BLOCKS },
        WindowRideMazeDesignOption{ STR_RIDE_DESIGN_MAZE_WOODEN_FENCES, SPR_RIDE_DESIGN_PREVIEW_MAZE_WOODEN_FENCES },
    };
    static_assert(std::size(MazeOptions) == 4);

    struct GraphsYAxis
    {
        uint8_t interval;
        int8_t unit;
        int8_t unit_interval;
        StringId label;
    };

    static constexpr const std::array GraphsYAxisDetails = {
        GraphsYAxis{ 11, 0, 10, STR_RIDE_STATS_VELOCITY_FORMAT }, // GRAPH_VELOCITY
        GraphsYAxis{ 10, 0, 15, STR_RIDE_STATS_ALTITUDE_FORMAT }, // GRAPH_ALTITUDE
        GraphsYAxis{ 13, -3, 1, STR_RIDE_STATS_G_FORCE_FORMAT },  // GRAPH_VERTICAL
        GraphsYAxis{ 13, -4, 1, STR_RIDE_STATS_G_FORCE_FORMAT },  // GRAPH_LATERAL
    };
    static_assert(std::size(GraphsYAxisDetails) == 4);

    static constexpr auto kRideGForcesRedLateral = MakeFixed16_2dp(2, 80);

    // Used for sorting the ride type cheat dropdown.
    struct RideTypeLabel
    {
        ride_type_t RideTypeId;
        StringId LabelId;
        u8string LabelString;
        bool isDummy;
    };

    // Used for sorting the vehicle type dropdown.
    struct VehicleTypeLabel
    {
        ObjectEntryIndex SubTypeId;
        StringId LabelId;
        u8string_view LabelString;
    };

    // Used for sorting the entrance type dropdown.
    struct EntranceTypeLabel
    {
        ObjectEntryIndex EntranceTypeId;
        StringId LabelId;
    };

    class RideWindow final : public Window
    {
        int16_t _viewIndex;
        std::vector<RideTypeLabel> _rideDropdownData;
        int32_t _rideDropdownDataLanguage = LANGUAGE_UNDEFINED;
        int32_t _vehicleDropdownDataLanguage = LANGUAGE_UNDEFINED;
        int32_t _entranceDropdownDataLanguage = LANGUAGE_UNDEFINED;
        const RideObjectEntry* _vehicleDropdownRideType = nullptr;
        bool _vehicleDropdownExpanded = false;
        std::vector<VehicleTypeLabel> _vehicleDropdownData;
        int16_t _vehicleIndex = 0;
        uint16_t _rideColour = 0;
        int32_t _operatingPanelHeight = kWindowSize.height;
        int32_t _colourPanelHeight = kWindowSize.height;
        std::vector<EntranceTypeLabel> _entranceDropdownData;
        bool _autoScrollGraph = true;
        bool _lastAllowArbitraryRideTypeChanges = false;

        u8string _windowTitle{};
        // Num trains, Tweak mode, track colour scheme, primary price
        u8string _spinnerCaption0{};
        // Cars per train, Lift hill speed, vehicle colour scheme, secondary price
        u8string _spinnerCaption1{};
        // Number of circuits, individual train/vehicle colour
        u8string _spinnerCaption2{};
        // Minimum waiting time
        u8string _spinnerCaption3{};
        // Maximum waiting time
        u8string _spinnerCaption4{};

        uint8_t getNumVisibleCars()
        {
            auto* ride = GetRide(rideId);
            if (ride == nullptr)
                return 0;

            auto* rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return 0;

            uint8_t numItems = 0;
            for (auto i = 0; i < ride->numCarsPerTrain; i++)
            {
                const auto& carEntry = rideEntry->Cars[RideEntryGetVehicleAtPosition(ride->subtype, ride->numCarsPerTrain, i)];
                if (carEntry.isVisible())
                    numItems++;
            }

            return numItems;
        }

        uint8_t dropdownIndexToCarIndex(int32_t dropdownIndex) const
        {
            auto* ride = GetRide(rideId);
            if (ride == nullptr || ride->vehicleColourSettings != VehicleColourSettings::perCar)
                return dropdownIndex;

            auto* rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return dropdownIndex;

            // `dropdownIndex` will contain a number picked from the visible cars.
            // Convert this to the actual index.
            auto carDropdownIndex = -1;
            for (auto carIndex = 0; carIndex < ride->numCarsPerTrain; carIndex++)
            {
                const auto& carEntry = rideEntry->Cars[RideEntryGetVehicleAtPosition(
                    ride->subtype, ride->numCarsPerTrain, carIndex)];
                if (!carEntry.isVisible())
                    continue;

                carDropdownIndex++;
                if (dropdownIndex == carDropdownIndex)
                {
                    return carIndex;
                }
            }

            // Should never happen
            return dropdownIndex;
        }

        int32_t carIndexToDropdownIndex(uint8_t selectedCarIndex) const
        {
            auto* ride = GetRide(rideId);
            if (ride == nullptr || ride->vehicleColourSettings != VehicleColourSettings::perCar)
                return selectedCarIndex;

            auto* rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return selectedCarIndex;

            // `selectedCarIndex` will contain an offset that includes invisible cars.
            // Convert this to the corresponding dropdown index of actually visible cars.
            auto carDropdownIndex = -1;
            for (auto carIndex = 0; carIndex < ride->numCarsPerTrain; carIndex++)
            {
                const auto& carEntry = rideEntry->Cars[RideEntryGetVehicleAtPosition(
                    ride->subtype, ride->numCarsPerTrain, carIndex)];
                if (!carEntry.isVisible())
                    continue;

                carDropdownIndex++;
                if (carIndex == selectedCarIndex)
                {
                    return carDropdownIndex;
                }
            }

            // Should never happen
            return selectedCarIndex;
        }

        static Vehicle* getFirstVisibleCar(EntityId trainHead)
        {
            auto& entities = getGameState().entities;
            auto* head = entities.getEntity<Vehicle>(trainHead);

            auto* vehicle = head;
            for (auto remaining = Limits::kMaxCarsPerTrain; vehicle != nullptr && remaining > 0; remaining--)
            {
                const auto* carEntry = vehicle->Entry();
                if (carEntry == nullptr || carEntry->isVisible())
                    return vehicle;

                vehicle = entities.getEntity<Vehicle>(vehicle->next_vehicle_on_train);
            }

            return head;
        }

    public:
        RideWindow(const Ride& ride)
        {
            rideId = ride.id;
        }

        void onOpen() override
        {
            setPage(WINDOW_RIDE_PAGE_MAIN);
            listInformationType = 0;
            pickedPeepFrame = 0;
            DisableTabs();

            WindowSetResize(*this, { kMinimumWindowWidth, 180 }, { 500, 450 });

            auto ride = GetRide(rideId);
            if (ride == nullptr)
            {
                close();
                return;
            }

            _windowTitle = ride->getName();
            widgets[WIDX_TITLE].setString(_windowTitle.c_str());

            UpdateOverallView(*ride);

            PopulateVehicleTypeDropdown(*ride, true);
            _lastAllowArbitraryRideTypeChanges = getGameState().cheats.allowArbitraryRideTypeChanges;
        }

        void onClose() override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourClose();
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsClose();
                    break;
            }
        }
        void onResize() override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainResize();
                    break;
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleResize();
                    break;
                case WINDOW_RIDE_PAGE_OPERATING:
                    OperatingResize();
                    break;
                case WINDOW_RIDE_PAGE_MAINTENANCE:
                    MaintenanceResize();
                    break;
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourResize();
                    break;
                case WINDOW_RIDE_PAGE_MUSIC:
                    MusicResize();
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsResize();
                    break;
                case WINDOW_RIDE_PAGE_GRAPHS:
                    GraphsResize();
                    break;
                case WINDOW_RIDE_PAGE_INCOME:
                    IncomeResize();
                    break;
                case WINDOW_RIDE_PAGE_CUSTOMER:
                    CustomerResize();
                    break;
            }
        }

        void onUpdate() override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainUpdate();
                    break;
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleUpdate();
                    break;
                case WINDOW_RIDE_PAGE_OPERATING:
                    OperatingUpdate();
                    break;
                case WINDOW_RIDE_PAGE_MAINTENANCE:
                    MaintenanceUpdate();
                    break;
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourUpdate();
                    break;
                case WINDOW_RIDE_PAGE_MUSIC:
                    MusicUpdate();
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsUpdate();
                    break;
                case WINDOW_RIDE_PAGE_GRAPHS:
                    GraphsUpdate();
                    break;
                case WINDOW_RIDE_PAGE_INCOME:
                    IncomeUpdate();
                    break;
                case WINDOW_RIDE_PAGE_CUSTOMER:
                    CustomerUpdate();
                    break;
            }
        }

        void onPrepareDraw() override
        {
            auto ride = GetRide(rideId);
            if (ride != nullptr)
            {
                _windowTitle = ride->getName();
                widgets[WIDX_TITLE].setString(_windowTitle.c_str());
            }

            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_OPERATING:
                    OperatingOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_MAINTENANCE:
                    MaintenanceOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_MUSIC:
                    MusicOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_GRAPHS:
                    GraphsOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_INCOME:
                    IncomeOnPrepareDraw();
                    break;
                case WINDOW_RIDE_PAGE_CUSTOMER:
                    CustomerOnPrepareDraw();
                    break;
            }
        }
        void onDraw(RenderTarget& rt) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_OPERATING:
                    OperatingOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_MAINTENANCE:
                    MaintenanceOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_MUSIC:
                    MusicOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_GRAPHS:
                    GraphsOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_INCOME:
                    IncomeOnDraw(rt);
                    break;
                case WINDOW_RIDE_PAGE_CUSTOMER:
                    CustomerOnDraw(rt);
                    break;
            }
        }

        StringWithArgs onTooltip(WidgetIndex widgetIndex, StringId fallback) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_VEHICLE:
                    return VehicleTooltip(widgetIndex, fallback);
                case WINDOW_RIDE_PAGE_GRAPHS:
                    return GraphsTooltip(widgetIndex, fallback);
            }
            return { fallback, {} };
        }
        void onMouseDown(WidgetIndex widgetIndex) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainOnMouseDown(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleOnMouseDown(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_OPERATING:
                    OperatingOnMouseDown(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_MAINTENANCE:
                    MaintenanceOnMouseDown(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourOnMouseDown(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_MUSIC:
                    MusicOnMouseDown(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsOnMouseDown(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_GRAPHS:
                    GraphsOnMouseDown(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_INCOME:
                    IncomeOnMouseDown(widgetIndex);
                    break;
            }
        }
        void onMouseUp(WidgetIndex widgetIndex) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_OPERATING:
                    OperatingOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_MAINTENANCE:
                    MaintenanceOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_MUSIC:
                    MusicOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_GRAPHS:
                    GraphsOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_INCOME:
                    IncomeOnMouseUp(widgetIndex);
                    break;
                case WINDOW_RIDE_PAGE_CUSTOMER:
                    CustomerOnMouseUp(widgetIndex);
                    break;
            }
        }
        void onDropdown(WidgetIndex widgetIndex, int32_t selectedIndex) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainOnDropdown(widgetIndex, selectedIndex);
                    break;
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleOnDropdown(widgetIndex, selectedIndex);
                    break;
                case WINDOW_RIDE_PAGE_OPERATING:
                    OperatingOnDropdown(widgetIndex, selectedIndex);
                    break;
                case WINDOW_RIDE_PAGE_MAINTENANCE:
                    MaintenanceOnDropdown(widgetIndex, selectedIndex);
                    break;
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourOnDropdown(widgetIndex, selectedIndex);
                    break;
                case WINDOW_RIDE_PAGE_MUSIC:
                    MusicOnDropdown(widgetIndex, selectedIndex);
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsOnDropdown(widgetIndex, selectedIndex);
                    break;
            }
        }
        void onTextInput(WidgetIndex widgetIndex, std::string_view text) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainOnTextInput(widgetIndex, text);
                    break;
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleOnTextInput(widgetIndex, text);
                    break;
                case WINDOW_RIDE_PAGE_OPERATING:
                    OperatingOnTextInput(widgetIndex, text);
                    break;
                case WINDOW_RIDE_PAGE_INCOME:
                    IncomeOnTextInput(widgetIndex, text);
                    break;
            }
        }
        ScreenSize onScrollGetSize(int32_t scrollIndex) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_GRAPHS:
                    return GraphsScrollGetSize(scrollIndex);
                case WINDOW_RIDE_PAGE_MUSIC:
                    return MusicScrollGetSize(scrollIndex);
            }
            return {};
        }
        void onScrollSelect(int32_t scrollIndex, int32_t scrollAreaType) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_GRAPHS:
                    GraphsOnScrollSelect(scrollIndex, scrollAreaType);
                    break;
            }
        }
        void onScrollDraw(int32_t scrollIndex, RenderTarget& rt) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_VEHICLE:
                    VehicleOnScrollDraw(rt, scrollIndex);
                    break;
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourOnScrollDraw(rt, scrollIndex);
                    break;
                case WINDOW_RIDE_PAGE_GRAPHS:
                    GraphsOnScrollDraw(rt, scrollIndex);
                    break;
                case WINDOW_RIDE_PAGE_MUSIC:
                    MusicOnScrollDraw(rt, scrollIndex);
                    break;
            }
        }
        void onToolDown(WidgetIndex widgetIndex, const ScreenCoordsXY& screenCoords) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourOnToolDown(widgetIndex, screenCoords);
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsOnToolDown(widgetIndex, screenCoords);
                    break;
            }
        }
        void onToolDrag(WidgetIndex widgetIndex, const ScreenCoordsXY& screenCoords) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_COLOUR:
                    ColourOnToolDrag(widgetIndex, screenCoords);
                    break;
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsOnToolDrag(widgetIndex, screenCoords);
                    break;
            }
        }
        void onToolAbort(WidgetIndex widgetIndex) override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MEASUREMENTS:
                    MeasurementsOnToolAbort(widgetIndex);
                    break;
            }
        }
        void onViewportRotate() override
        {
            switch (page)
            {
                case WINDOW_RIDE_PAGE_MAIN:
                    MainViewportRotate();
                    break;
            }
        }

        void setPage(int32_t newPage)
        {
            if (isToolActive(classification, number))
                ToolCancel();

            if (newPage == WINDOW_RIDE_PAGE_VEHICLE)
            {
                auto* windowMgr = GetWindowManager();
                auto constructionWindow = windowMgr->FindByClass(WindowClass::rideConstruction);
                if (constructionWindow != nullptr && constructionWindow->number == number)
                {
                    windowMgr->CloseByClass(WindowClass::rideConstruction);
                    // Closing the construction window sets the tab to the first page, which we don't want here,
                    // as user just clicked the Vehicle page
                    setPage(WINDOW_RIDE_PAGE_VEHICLE);
                }
            }

            // Set listen only to viewport
            bool listen = false;
            if (newPage == WINDOW_RIDE_PAGE_MAIN && page == WINDOW_RIDE_PAGE_MAIN && viewport != nullptr)
            {
                viewport->flags.flip(ViewportFlag::soundOn);
                listen = viewport->flags.has(ViewportFlag::soundOn);
            }

            // Skip setting page if we're already on this page, unless we're initialising the window
            if (page == newPage && !widgets.empty())
                return;

            page = newPage;
            currentFrame = 0;
            pickedPeepFrame = 0;

            // There doesn't seem to be any need for this call, and it can sometimes modify the reported number of cars per
            // train, so I've removed it if (newPage == WINDOW_RIDE_PAGE_VEHICLE) { ride_update_max_vehicles(ride);
            //}

            removeViewport();

            setWidgets(PageWidgets[page]);
            widgetSetPressedExclusive(
                *this,
                { WIDX_TAB_1, WIDX_TAB_2, WIDX_TAB_3, WIDX_TAB_4, WIDX_TAB_5, WIDX_TAB_6, WIDX_TAB_7, WIDX_TAB_8, WIDX_TAB_9,
                  WIDX_TAB_10 },
                WIDX_TAB_1 + page);
            DisableTabs();
            invalidate();

            onResize();
            onPrepareDraw();
            initScrollWidgets();
            invalidate();

            if (listen && viewport != nullptr)
                viewport->flags.set(ViewportFlag::soundOn);
        }

        void setViewIndex(int16_t newIndex)
        {
            _viewIndex = newIndex;
            onViewportRotate();
        }
        int16_t getViewIndex() const
        {
            return _viewIndex;
        }

        void resetVehicleIndex()
        {
            _vehicleIndex = dropdownIndexToCarIndex(0);
        }

    private:
        void drawTabImage(RenderTarget& rt, int32_t tab, int32_t spriteIndex)
        {
            WidgetIndex widgetIndex = WIDX_TAB_1 + tab;

            if (!widgetIsDisabled(*this, widgetIndex))
            {
                if (page == tab)
                {
                    int32_t frame = currentFrame / PageTabAnimationDivisor[page];
                    spriteIndex += (frame % PageTabAnimationNumFrames[page]);
                }

                const auto& widget = widgets[widgetIndex];
                GfxDrawSprite(rt, ImageId(spriteIndex), windowPos + ScreenCoordsXY{ widget.left, widget.top });
            }
        }

        void DrawTabMain(RenderTarget& rt)
        {
            WidgetIndex widgetIndex = WIDX_TAB_1 + static_cast<int32_t>(WINDOW_RIDE_PAGE_MAIN);
            if (!widgetIsDisabled(*this, widgetIndex))
            {
                auto ride = GetRide(rideId);
                if (ride != nullptr)
                {
                    int32_t spriteIndex = 0;
                    switch (ride->getClassification())
                    {
                        case RideClassification::ride:
                            spriteIndex = SPR_TAB_RIDE_0;
                            if (page == WINDOW_RIDE_PAGE_MAIN)
                                spriteIndex += (currentFrame / 4) % 16;
                            break;
                        case RideClassification::shopOrStall:
                            spriteIndex = SPR_TAB_SHOPS_AND_STALLS_0;
                            if (page == WINDOW_RIDE_PAGE_MAIN)
                                spriteIndex += (currentFrame / 4) % 16;
                            break;
                        case RideClassification::kioskOrFacility:
                            spriteIndex = SPR_TAB_KIOSKS_AND_FACILITIES_0;
                            if (page == WINDOW_RIDE_PAGE_MAIN)
                                spriteIndex += (currentFrame / 4) % 8;
                            break;
                    }

                    const auto& widget = widgets[widgetIndex];
                    GfxDrawSprite(rt, ImageId(spriteIndex), windowPos + ScreenCoordsXY{ widget.left, widget.top });
                }
            }
        }

        static ImageId applyPreviewVehicleColour(
            ImageIndex imageIndex, const CarEntry& carEntry, const VehicleColour& vehicleColour)
        {
            imageIndex &= carEntry.tabRotationMask;
            imageIndex *= carEntry.baseNumFrames;
            imageIndex += carEntry.baseImageId;

            auto imageId = ImageId(imageIndex);
            if (carEntry.flags.has(CarEntryFlag::enableBodyColour))
                imageId = imageId.WithPrimary(vehicleColour.Body);
            if (carEntry.flags.has(CarEntryFlag::enableTrimColour))
                imageId = imageId.WithSecondary(vehicleColour.Trim);
            if (carEntry.flags.has(CarEntryFlag::enableTertiaryColour))
                imageId = imageId.WithTertiary(vehicleColour.Tertiary);

            return imageId;
        }

        void DrawTabVehicle(RenderTarget& rt)
        {
            WidgetIndex widgetIndex = WIDX_TAB_1 + static_cast<int32_t>(WINDOW_RIDE_PAGE_VEHICLE);
            const auto& widget = widgets[widgetIndex];

            if (!widgetIsDisabled(*this, widgetIndex))
            {
                const Ride* const ride = GetRide(rideId);
                if (ride == nullptr)
                    return;

                const auto* const rideEntry = ride->getRideEntry();
                if (rideEntry == nullptr)
                    return;

                const bool isHalfScale = rideEntry->flags.has(RideEntryFlag::tabIconIsHalfScale);

                auto screenCoords = ScreenCoordsXY{ widget.left + 1, widget.top + 1 };
                int32_t clipWidth = widget.right - screenCoords.x;
                int32_t clipHeight = widget.bottom - screenCoords.y;
                if (page == WINDOW_RIDE_PAGE_VEHICLE && !isHalfScale)
                {
                    clipHeight += 4;
                }

                screenCoords += windowPos;

                RenderTarget clipRT;
                if (!ClipRenderTarget(clipRT, rt, screenCoords, clipWidth, clipHeight))
                {
                    return;
                }

                auto spriteCoords = ScreenCoordsXY{ widget.width() / 2, 17 };

                if (isHalfScale)
                {
                    clipRT.zoom_level = ZoomLevel{ 1 };
                    spriteCoords.x *= 2;
                    spriteCoords.y *= 2;
                }

                const auto vehicle = RideEntryGetVehicleAtPosition(ride->subtype, rideEntry->zero_cars + 1, rideEntry->TabCar);
                const auto& carEntry = rideEntry->Cars[vehicle];

                spriteCoords.y += carEntry.tabHeight;

                auto vehicleId = (ride->vehicleColourSettings == VehicleColourSettings::perCar) ? rideEntry->TabCar : 0;
                VehicleColour vehicleColour = RideGetVehicleColour(*ride, vehicleId);

                // imageIndex represents a precision of 64
                auto imageIndex = Entity::Yaw::YawFrom4(2) * 2;
                if (page == WINDOW_RIDE_PAGE_VEHICLE)
                    imageIndex += currentFrame;
                imageIndex = carEntry.spriteByYaw(imageIndex / 2, SpriteGroupType::slopeFlat);

                auto imageId = applyPreviewVehicleColour(imageIndex, carEntry, vehicleColour);
                GfxDrawSprite(clipRT, imageId, spriteCoords);
            }
        }

        void DrawTabCustomer(RenderTarget& rt)
        {
            WidgetIndex widgetIndex = WIDX_TAB_1 + static_cast<int32_t>(WINDOW_RIDE_PAGE_CUSTOMER);

            if (!widgetIsDisabled(*this, widgetIndex))
            {
                const auto& widget = widgets[widgetIndex];
                int32_t spriteIndex = 0;
                if (page == WINDOW_RIDE_PAGE_CUSTOMER)
                    spriteIndex = pickedPeepFrame & ~3;

                auto* animObj = findPeepAnimationsObjectForType(AnimationPeepType::guest);
                spriteIndex += animObj->GetPeepAnimation(PeepAnimationGroup::normal).baseImage + 1;

                GfxDrawSprite(
                    rt, ImageId(spriteIndex, Drawing::Colour::brightRed, Drawing::Colour::darkWater),
                    windowPos + ScreenCoordsXY{ widget.midX(), widget.bottom - 6 });
            }
        }

        void drawTabImages(RenderTarget& rt)
        {
            DrawTabVehicle(rt);
            drawTabImage(rt, WINDOW_RIDE_PAGE_OPERATING, SPR_TAB_GEARS_0);
            drawTabImage(rt, WINDOW_RIDE_PAGE_MAINTENANCE, SPR_TAB_WRENCH_0);
            drawTabImage(rt, WINDOW_RIDE_PAGE_INCOME, SPR_TAB_ADMISSION_0);
            DrawTabMain(rt);
            drawTabImage(rt, WINDOW_RIDE_PAGE_MEASUREMENTS, SPR_TAB_TIMER_0);
            drawTabImage(rt, WINDOW_RIDE_PAGE_COLOUR, SPR_TAB_PAINT_0);
            drawTabImage(rt, WINDOW_RIDE_PAGE_GRAPHS, SPR_TAB_GRAPH_A_0);
            DrawTabCustomer(rt);
            drawTabImage(rt, WINDOW_RIDE_PAGE_MUSIC, SPR_TAB_MUSIC_0);
        }

        void DisableTabs()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto& rtd = ride->getRideTypeDescriptor();
            const auto* rideEntry = GetRideEntryByIndex(ride->subtype);
            const bool noRideEntry = rideEntry == nullptr;

            const bool disableTab2 = noRideEntry || rtd.specialType == RtdSpecialType::miniGolf
                || rtd.flags.has(RtdFlag::noVehicles);
            const bool disableTab3 = noRideEntry || rtd.specialType == RtdSpecialType::miniGolf
                || rtd.flags.has(RtdFlag::isShopOrFacility);
            const bool disableTab4 = noRideEntry || rtd.specialType == RtdSpecialType::miniGolf
                || rtd.flags.has(RtdFlag::isShopOrFacility) || gLegacyScene == LegacyScene::trackDesigner;
            const bool disableTab5 = noRideEntry
                || !rtd.flags.hasAny(
                    RtdFlag::hasTrackColourMain, RtdFlag::hasTrackColourAdditional, RtdFlag::hasTrackColourSupports,
                    RtdFlag::hasVehicleColours, RtdFlag::hasEntranceAndExit)
                || (!noRideEntry && rideEntry->flags.has(RideEntryFlag::disableColourTab));
            const bool disableTab6 = noRideEntry || !rtd.flags.has(RtdFlag::allowMusic)
                || gLegacyScene == LegacyScene::trackDesigner;
            const bool disableTab7 = noRideEntry || rtd.flags.has(RtdFlag::isShopOrFacility);
            const bool disableTab8 = noRideEntry || !rtd.flags.has(RtdFlag::hasDataLogging);
            const bool disableTab9 = noRideEntry || rtd.specialType == RtdSpecialType::cashMachine
                || rtd.specialType == RtdSpecialType::firstAid || getGameState().park.flags.has(ParkFlag::noMoney)
                || gLegacyScene == LegacyScene::trackDesigner;
            const bool disableTab10 = noRideEntry || gLegacyScene == LegacyScene::trackDesigner;

            setWidgetDisabled(WIDX_TAB_2, disableTab2);
            setWidgetDisabled(WIDX_TAB_3, disableTab3);
            setWidgetDisabled(WIDX_TAB_4, disableTab4);
            setWidgetDisabled(WIDX_TAB_5, disableTab5);
            setWidgetDisabled(WIDX_TAB_6, disableTab6);
            setWidgetDisabled(WIDX_TAB_7, disableTab7);
            setWidgetDisabled(WIDX_TAB_8, disableTab8);
            setWidgetDisabled(WIDX_TAB_9, disableTab9);
            setWidgetDisabled(WIDX_TAB_10, disableTab10);

            if (getGameState().cheats.allowArbitraryRideTypeChanges)
            {
                // Keep operation and colour tabs visible for ride type cheats
                setWidgetDisabled(WIDX_TAB_3, false);
                setWidgetDisabled(WIDX_TAB_5, false);
            }
        }

        void UpdateOverallView(const Ride& ride) const
        {
            // Calculate x, y, z bounds of the entire ride using its track elements
            TileElementIterator it;

            TileElementIteratorBegin(&it);

            CoordsXYZ min = { std::numeric_limits<int32_t>::max(), std::numeric_limits<int32_t>::max(),
                              std::numeric_limits<int32_t>::max() };
            CoordsXYZ max = { std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::min(),
                              std::numeric_limits<int32_t>::min() };

            while (TileElementIteratorNext(&it))
            {
                if (it.element->getType() != TileElementType::track)
                    continue;

                if (it.element->asTrack()->getRideIndex() != ride.id)
                    continue;

                auto location = TileCoordsXY(it.x, it.y).toCoordsXY();
                int32_t baseZ = it.element->getBaseZ();
                int32_t clearZ = it.element->getClearanceZ();

                min.x = std::min(min.x, location.x);
                min.y = std::min(min.y, location.y);
                min.z = std::min(min.z, baseZ);

                max.x = std::max(max.x, location.x);
                max.y = std::max(max.y, location.y);
                max.z = std::max(max.z, clearZ);
            }

            const auto rideIndex = ride.id.ToUnderlying();
            if (rideIndex >= _rideOverallViewsCache.size())
            {
                _rideOverallViewsCache.resize(rideIndex + 1);
            }

            auto& view = _rideOverallViewsCache[rideIndex];
            view.loc = CoordsXYZ{ (min.x + max.x) / 2, (min.y + max.y) / 2, (min.z + max.z) / 2 } + CoordsXYZ{ 16, 16, -8 };

            // Calculate size to determine from how far away to view the ride
            const auto diff = max - min;

            const int32_t size = static_cast<int32_t>(std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z));

            if (size >= 80)
            {
                // Each farther zoom level shows twice as many tiles (log)
                // Appropriate zoom is lowered by one to fill the entire view with the ride
                const auto zoomValue = static_cast<int8_t>(std::ceil(std::log(size / 80)) - 1);
                view.zoom = std::clamp(ZoomLevel{ zoomValue }, ZoomLevel{ 0 }, ZoomLevel::max());
            }
            else
            {
                // Small rides or stalls are zoomed in all the way.
                view.zoom = ZoomLevel{ 0 };
            }
        }

#pragma region Main

        std::optional<StationIndex> GetStationIndexFromViewSelection() const
        {
            const auto* ride = GetRide(RideId::FromUnderlying(number));
            if (ride == nullptr)
                return std::nullopt;

            int32_t viewSelectionIndex = _viewIndex - 1 - ride->numTrains;
            if (viewSelectionIndex < 0)
            {
                return std::nullopt;
            }

            for (const auto& station : ride->getStations())
            {
                if (!station.start.isNull() && viewSelectionIndex-- == 0)
                {
                    const auto stationIndex = ride->getStationIndex(&station);
                    return std::make_optional(stationIndex);
                }
            }
            return std::nullopt;
        }

        void initViewport()
        {
            if (page != WINDOW_RIDE_PAGE_MAIN)
                return;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            int32_t viewSelectionIndex = _viewIndex - 1;

            std::optional<Focus> newFocus;

            if (viewSelectionIndex >= 0 && viewSelectionIndex < ride->numTrains && ride->flags.has(RideFlag::onTrack))
            {
                const auto* vehicle = getFirstVisibleCar(ride->vehicles[viewSelectionIndex]);
                if (vehicle != nullptr)
                {
                    newFocus = Focus(vehicle->id);
                }
            }
            else if (viewSelectionIndex >= ride->numTrains && viewSelectionIndex < (ride->numTrains + ride->numStations))
            {
                auto stationIndex = GetStationIndexFromViewSelection();
                if (stationIndex)
                {
                    const auto location = ride->getStation(*stationIndex).getStart();
                    newFocus = Focus(location);
                }
            }
            else
            {
                if (viewSelectionIndex > 0)
                {
                    _viewIndex = 0;
                }
                if (static_cast<uint16_t>(number) < _rideOverallViewsCache.size())
                {
                    const auto& view = _rideOverallViewsCache[number];
                    newFocus = Focus(view.loc, view.zoom);
                }
            }

            ViewportFlags newViewportFlags;
            if (viewport != nullptr)
            {
                if (focus == newFocus)
                {
                    return;
                }
                newViewportFlags = viewport->flags;
                removeViewport();
            }
            else if (Config::Get().general.alwaysShowGridlines)
            {
                newViewportFlags.set(ViewportFlag::gridlines);
            }

            onPrepareDraw();

            focus = newFocus;

            // rct2: 0x006aec9c only used here so brought it into the function
            if (viewport == nullptr && !ride->overallView.isNull() && focus.has_value())
            {
                const auto& viewWidget = widgets[WIDX_VIEWPORT];

                auto screenPos = windowPos + ScreenCoordsXY{ viewWidget.left + 1, viewWidget.top + 1 };
                int32_t viewWidth = viewWidget.width() - 2;
                int32_t viewHeight = viewWidget.height() - 2;

                ViewportCreate(*this, screenPos, viewWidth, viewHeight, focus.value());

                flags |= WindowFlag::noScrolling;
                invalidate();
            }
            if (viewport != nullptr)
            {
                viewport->flags = newViewportFlags;
                invalidate();
            }
        }

        void Rename()
        {
            auto ride = GetRide(rideId);
            if (ride != nullptr)
            {
                auto rideName = ride->getName();
                WindowTextInputRawOpen(
                    this, WIDX_RENAME, STR_RIDE_ATTRACTION_NAME, STR_ENTER_NEW_NAME_FOR_THIS_RIDE_ATTRACTION, {},
                    rideName.c_str(), 32);
            }
        }

        void MainOnMouseUp(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
                case WIDX_CONSTRUCTION:
                {
                    auto ride = GetRide(rideId);
                    if (ride != nullptr)
                    {
                        // Auto close shops if required
                        if (ride->mode == RideMode::shopStall && ride->status == RideStatus::open
                            && Config::Get().general.autoOpenShops)
                        {
                            auto gameAction = GameActions::RideSetStatusAction(ride->id, RideStatus::closed);
                            gameAction.SetCallback(
                                [ride](const GameActions::GameAction* ga, const GameActions::Result* result) {
                                    if (result->error != GameActions::Status::ok)
                                        return;
                                    RideConstructionStart(*ride);
                                    // Close ride window if construction window opened
                                    auto* windowMgr = GetWindowManager();
                                    const auto id = ride->id.ToUnderlying();
                                    if (windowMgr->FindByNumber(WindowClass::rideConstruction, id) != nullptr)
                                        windowMgr->CloseByNumber(WindowClass::ride, id);
                                });
                            GameActions::Execute(&gameAction, getGameState());
                        }
                        else
                        {
                            RideConstructionStart(*ride);
                            // Close ride window if construction window opened
                            auto* windowMgr = GetWindowManager();
                            if (windowMgr->FindByNumber(WindowClass::rideConstruction, ride->id.ToUnderlying()) != nullptr)
                                close();
                        }
                    }
                    break;
                }
                case WIDX_RENAME:
                    Rename();
                    break;
                case WIDX_DEMOLISH:
                    ContextOpenDetailWindow(WindowDetail::demolishRide, number);
                    break;
                case WIDX_CLOSE_LIGHT:
                case WIDX_SIMULATE_LIGHT:
                case WIDX_TEST_LIGHT:
                case WIDX_OPEN_LIGHT:
                {
                    auto ride = GetRide(rideId);
                    if (ride != nullptr)
                    {
                        RideStatus status;
                        switch (widgetIndex)
                        {
                            default:
                            case WIDX_CLOSE_LIGHT:
                                status = RideStatus::closed;
                                break;
                            case WIDX_SIMULATE_LIGHT:
                                status = RideStatus::simulating;
                                break;
                            case WIDX_TEST_LIGHT:
                                status = RideStatus::testing;
                                break;
                            case WIDX_OPEN_LIGHT:
                                status = RideStatus::open;
                                break;
                        }
                        auto gameAction = GameActions::RideSetStatusAction(ride->id, status);
                        GameActions::Execute(&gameAction, getGameState());
                    }
                    break;
                }
            }
        }

        void MainResize()
        {
            int32_t newMinHeight = 180;
            if (ThemeGetFlags() & UITHEME_FLAG_USE_LIGHTS_RIDE)
            {
                newMinHeight += 20 + kRCT1LightOffset;

                auto ride = GetRide(rideId);
                if (ride != nullptr)
                {
#ifdef __SIMULATE_IN_RIDE_WINDOW__
                    if (ride->supportsStatus(RideStatus::simulating))
                    {
                        newMinHeight += 14;
                    }
#endif
                    if (ride->supportsStatus(RideStatus::testing))
                    {
                        newMinHeight += 14;
                    }
                }
            }

            flags |= WindowFlag::resizable;
            WindowSetResize(*this, { kMinimumWindowWidth, newMinHeight }, { 500, 450 });
            // Unlike with other windows, the focus needs to be recentred so it’s best to just reset it.
            focus = std::nullopt;
            initViewport();
        }

        size_t GetNumPeepsInTrain(const Ride& ride, int32_t trainIndex) const
        {
            auto numPeepsInTrain = 0;
            const auto* vehicle = TryGetVehicle(ride.vehicles[trainIndex]);
            while (vehicle != nullptr)
            {
                numPeepsInTrain += vehicle->num_peeps;
                vehicle = TryGetVehicle(vehicle->next_vehicle_on_train);
            }
            return numPeepsInTrain;
        }

        bool TrainMustBeHidden(const Ride& ride, int32_t trainIndex) const
        {
            if (!ride.flags.has(RideFlag::onTrack))
                return true;

            const auto* rideEntry = ride.getRideEntry();
            if (rideEntry == nullptr)
                return false;

            if (!rideEntry->flags.has(RideEntryFlag::hideEmptyTrains))
                return false;

            return GetNumPeepsInTrain(ride, trainIndex) == 0;
        }

        void ShowViewDropdown(Widget* widget)
        {
            Widget* dropdownWidget = widget - 1;
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto& rtd = ride->getRideTypeDescriptor();

            int32_t numItems = 1;
            if (!rtd.flags.has(RtdFlag::noVehicles))
            {
                numItems += ride->numStations;
                numItems += ride->numTrains;
            }

            WindowDropdownShowTextCustomWidth(
                { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(), colours[1],
                0, { Dropdown::Flag::autoClose }, numItems, widget->right - dropdownWidget->left);

            // First item
            gDropdown.items[0] = Dropdown::MenuLabel(STR_OVERALL_VIEW);
            int32_t currentItem = 1;

            // Vehicles
            int32_t name = GetRideComponentName(rtd.NameConvention.vehicle).number;
            for (int32_t i = 0; i < ride->numTrains; i++)
            {
                Formatter ft;
                ft.Add<uint16_t>(i + 1);
                gDropdown.items[currentItem] = Dropdown::MenuLabel(name, ft);

                if (TrainMustBeHidden(*ride, i))
                {
                    gDropdown.items[currentItem].setDisabled(true);
                }
                currentItem++;
            }

            // Stations
            name = GetRideComponentName(rtd.NameConvention.station).number;
            for (int32_t i = 0; i < ride->numStations; i++)
            {
                Formatter ft;
                ft.Add<uint16_t>(i + 1);
                gDropdown.items[currentItem] = Dropdown::MenuLabel(name, ft);
                currentItem++;
            }

            // Set checked item
            gDropdown.items[_viewIndex].setChecked(true);
        }

        RideStatus GetNextDefaultStatus(const Ride& ride) const
        {
            switch (ride.status)
            {
                default:
                case RideStatus::closed:
                    if (ride.flags.hasAny(RideFlag::crashed, RideFlag::hasStalledVehicle))
                    {
                        return RideStatus::closed;
                    }
                    if (ride.supportsStatus(RideStatus::testing) && !ride.flags.has(RideFlag::tested))
                    {
                        return RideStatus::testing;
                    }
                    return RideStatus::open;
                case RideStatus::simulating:
                    return RideStatus::testing;
                case RideStatus::testing:
                    return ride.flags.has(RideFlag::tested) ? RideStatus::open : RideStatus::closed;
                case RideStatus::open:
                    return RideStatus::closed;
            }
        }

        struct RideStatusDropdownInfo
        {
            struct Ride* Ride{};
            RideStatus CurrentStatus{};
            RideStatus DefaultStatus{};

            int32_t NumItems{};
            int32_t CheckedIndex = -1;
            int32_t DefaultIndex = -1;
        };

        void SetDropdown(RideStatusDropdownInfo& info, RideStatus status, StringId text) const
        {
            if (info.Ride->supportsStatus(status))
            {
                auto index = info.NumItems;
                gDropdown.items[index] = Dropdown::MenuLabel(text);
                gDropdown.items[index].value = EnumValue(status);
                if (info.CurrentStatus == status)
                {
                    info.CheckedIndex = index;
                }
                if (info.DefaultStatus == status)
                {
                    info.DefaultIndex = index;
                }
                info.NumItems++;
            }
        }

        void ShowOpenDropdown(Widget* widget)
        {
            RideStatusDropdownInfo info;
            info.Ride = GetRide(rideId);
            if (info.Ride == nullptr)
                return;

            info.CurrentStatus = info.Ride->status;
            info.DefaultStatus = GetNextDefaultStatus(*info.Ride);
            SetDropdown(info, RideStatus::closed, STR_CLOSE_RIDE);
#ifdef __SIMULATE_IN_RIDE_WINDOW__
            SetDropdown(info, RideStatus::simulating, STR_SIMULATE_RIDE);
#endif
            SetDropdown(info, RideStatus::testing, STR_TEST_RIDE);
            SetDropdown(info, RideStatus::open, STR_OPEN_RIDE);
            WindowDropdownShowText(
                { windowPos.x + widget->left, windowPos.y + widget->top }, widget->height(), colours[1],
                { Dropdown::Flag::autoClose }, info.NumItems);
            if (info.CheckedIndex != -1)
            {
                gDropdown.items[info.CheckedIndex].setChecked(true);
            }
            gDropdown.defaultIndex = info.DefaultIndex;
        }

        static constexpr StringId GetRideTypeNameForDropdown(ride_type_t rideType)
        {
            auto stringId = GetRideTypeDescriptor(rideType).Naming.Name;
            if (stringId == STR_UNKNOWN_RIDE)
            {
                stringId = STR_RIDE_NAME_UNKNOWN_INT32;
            }
            return stringId;
        }

        void PopulateRideTypeDropdown()
        {
            auto& ls = GetContext()->GetLocalisationService();
            if (_rideDropdownDataLanguage == ls.GetCurrentLanguage())
                return;

            _rideDropdownData.clear();

            for (uint8_t i = 0; i < RIDE_TYPE_COUNT; i++)
            {
                // Will return the actual name for most rides, but a special string "Unknown Ride ({INT32})" for unknown ones.
                // The placeholder will then be filled with the ID.
                auto name = GetRideTypeNameForDropdown(i);
                bool isDummy = GetRideTypeDescriptor(i).flags.has(RtdFlag::isDummyType);
                auto ft = Formatter();
                ft.Add<int32_t>(i);
                auto label = FormatStringIDLegacy(name, ft.Data());
                _rideDropdownData.push_back({ i, name, label, isDummy });
            }

            std::sort(_rideDropdownData.begin(), _rideDropdownData.end(), [](auto& a, auto& b) {
                return a.LabelString.compare(b.LabelString) < 0;
            });

            _rideDropdownDataLanguage = ls.GetCurrentLanguage();
        }

        void ShowRideTypeDropdown(Widget* widget)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            PopulateRideTypeDropdown();

            std::vector<size_t> indicesToDisable{};
            for (size_t i = 0; i < _rideDropdownData.size(); i++)
            {
                gDropdown.items[i] = Dropdown::MenuLabel(_rideDropdownData[i].LabelString);

                if (_rideDropdownData[i].isDummy)
                    indicesToDisable.push_back(i);
            }

            Widget* dropdownWidget = widget - 1;
            WindowDropdownShowText(
                { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(), colours[1],
                {}, RIDE_TYPE_COUNT);

            // Find the current ride type in the ordered list.
            int32_t pos = 0;
            for (int32_t i = 0; i < RIDE_TYPE_COUNT; i++)
            {
                if (_rideDropdownData[i].RideTypeId == ride->type)
                {
                    pos = i;
                    break;
                }
            }

            gDropdown.highlightedIndex = pos;
            gDropdown.defaultIndex = pos;
            gDropdown.items[pos].setChecked(true);
            for (auto i : indicesToDisable)
            {
                gDropdown.items[i].setDisabled(true);
            }
        }

        void ShowLocateDropdown(Widget* widget)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            gDropdown.items[0] = Dropdown::PlainMenuLabel(STR_LOCATE_SUBJECT_TIP);
            gDropdown.items[1] = Dropdown::PlainMenuLabel(STR_FOLLOW_SUBJECT_TIP);

            WindowDropdownShowText(
                { windowPos.x + widget->left, windowPos.y + widget->top }, widget->height(), colours[1],
                { Dropdown::Flag::autoClose }, 2);
            gDropdown.defaultIndex = 0;
            if (!ride->getRideTypeDescriptor().flags.has(RtdFlag::hasTrack) || _viewIndex == 0 || _viewIndex > ride->numTrains)
            {
                // Disable if we're a flat ride, 'overall view' is selected or a station is selected
                gDropdown.items[1].setDisabled(true);
            }
        }

        void MainFollowRide()
        {
            auto* ride = GetRide(rideId);
            if (ride != nullptr)
            {
                if (!ride->windowInvalidateFlags.has(RideInvalidateFlag::main))
                {
                    if (_viewIndex > 0)
                    {
                        if (_viewIndex <= ride->numTrains)
                        {
                            const auto* vehicle = getFirstVisibleCar(ride->vehicles[_viewIndex - 1]);
                            if (vehicle != nullptr)
                            {
                                WindowBase* w_main = WindowGetMain();
                                WindowFollowSprite(*w_main, vehicle->id);
                            }
                        }
                    }
                }
            }
        }

        void PopulateVehicleTypeDropdown(const Ride& ride, bool forceRefresh = false)
        {
            auto& objManager = GetContext()->GetObjectManager();
            const auto* rideEntry = ride.getRideEntry();

            bool selectionShouldBeExpanded;
            ride_type_t rideTypeIterator, rideTypeIteratorMax;

            const auto& gameState = getGameState();
            const auto& rtd = ride.getRideTypeDescriptor();
            if (gameState.cheats.showVehiclesFromOtherTrackTypes
                && !(
                    rtd.flags.has(RtdFlag::isFlatRide) || rtd.specialType == RtdSpecialType::maze
                    || rtd.specialType == RtdSpecialType::miniGolf))
            {
                selectionShouldBeExpanded = true;
                rideTypeIterator = 0;
                rideTypeIteratorMax = RIDE_TYPE_COUNT - 1;
            }
            else
            {
                selectionShouldBeExpanded = false;
                rideTypeIterator = ride.type;
                rideTypeIteratorMax = ride.type;
            }

            // Don't repopulate the list if we just did.
            auto& ls = GetContext()->GetLocalisationService();
            if (!forceRefresh && _vehicleDropdownExpanded == selectionShouldBeExpanded && _vehicleDropdownRideType == rideEntry
                && _vehicleDropdownDataLanguage == ls.GetCurrentLanguage())
                return;

            _vehicleDropdownData.clear();

            for (; rideTypeIterator <= rideTypeIteratorMax; rideTypeIterator++)
            {
                const auto& rtdIterator = GetRideTypeDescriptor(rideTypeIterator);
                if (selectionShouldBeExpanded && rtdIterator.flags.has(RtdFlag::isFlatRide))
                    continue;
                if (selectionShouldBeExpanded
                    && (rtdIterator.specialType == RtdSpecialType::maze || rtd.specialType == RtdSpecialType::miniGolf))
                    continue;

                auto& rideEntries = objManager.GetAllRideEntries(rideTypeIterator);
                for (auto rideEntryIndex : rideEntries)
                {
                    const auto* currentRideEntry = GetRideEntryByIndex(rideEntryIndex);
                    if (currentRideEntry == nullptr)
                        continue;

                    // Skip if vehicle type has not been invented yet
                    if (!RideEntryIsInvented(rideEntryIndex) && !gameState.cheats.ignoreResearchStatus)
                        continue;

                    auto name = currentRideEntry->naming.Name;
                    _vehicleDropdownData.push_back({ rideEntryIndex, name, u8string_view{ ls.GetString(name) } });
                }
            }

            std::sort(_vehicleDropdownData.begin(), _vehicleDropdownData.end(), [](auto& a, auto& b) {
                return a.LabelString.compare(b.LabelString) < 0;
            });

            _vehicleDropdownExpanded = selectionShouldBeExpanded;
            _vehicleDropdownRideType = rideEntry;
            _vehicleDropdownDataLanguage = ls.GetCurrentLanguage();
        }

        void ShowVehicleTypeDropdown(Widget* widget)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            PopulateVehicleTypeDropdown(*ride);

            size_t numItems = std::min<size_t>(_vehicleDropdownData.size(), Dropdown::kItemsMaxSize);

            for (size_t i = 0; i < numItems; i++)
            {
                gDropdown.items[i] = Dropdown::MenuLabel(_vehicleDropdownData[i].LabelId);
            }

            Widget* dropdownWidget = widget - 1;
            WindowDropdownShowTextCustomWidth(
                { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(), colours[1],
                0, {}, numItems, dropdownWidget->width() - 3);

            // Find the current vehicle type in the ordered list.
            int32_t pos = 0;
            for (int32_t i = 0; i < static_cast<int32_t>(_vehicleDropdownData.size()); i++)
            {
                if (_vehicleDropdownData[i].SubTypeId == ride->subtype)
                {
                    pos = i;
                    break;
                }
            }

            gDropdown.highlightedIndex = pos;
            gDropdown.defaultIndex = pos;
            gDropdown.items[pos].setChecked(true);
        }

        void PopulateEntranceStyleDropdown()
        {
            auto& ls = GetContext()->GetLocalisationService();
            if (_entranceDropdownDataLanguage == ls.GetCurrentLanguage())
                return;

            _entranceDropdownData.clear();

            auto& objManager = GetContext()->GetObjectManager();

            for (ObjectEntryIndex i = 0; i < kMaxStationObjects; i++)
            {
                auto stationObj = objManager.GetLoadedObject<StationObject>(i);
                if (stationObj != nullptr)
                {
                    _entranceDropdownData.push_back({ i, stationObj->NameStringId });
                }
            }

            std::sort(_entranceDropdownData.begin(), _entranceDropdownData.end(), [&ls](auto& a, auto& b) {
                u8string_view stringA = ls.GetString(a.LabelId);
                u8string_view stringB = ls.GetString(b.LabelId);
                return stringA.compare(stringB) < 0;
            });

            _entranceDropdownDataLanguage = ls.GetCurrentLanguage();
        }

        void drawEntranceStyleIcon(Drawing::RenderTarget& rt, ScreenCoordsXY coords, ObjectEntryIndex stationObjectIndex)
        {
            // Find station object
            auto& objManager = GetContext()->GetObjectManager();
            auto* stationObj = objManager.GetLoadedObject<StationObject>(stationObjectIndex);
            if (stationObj == nullptr || stationObj->iconIndex == kImageIndexUndefined)
                return;

            // Draw icon in front of the label
            auto* ride = GetRide(rideId);
            int32_t colourScheme = _rideColour;
            auto& trackColour = ride->trackColours[colourScheme];
            GfxDrawSprite(rt, ImageId(stationObj->iconIndex, trackColour.main, trackColour.additional), coords);
        }

        void drawEntranceStyleDropdownItem(
            Drawing::RenderTarget& rt, const Dropdown::Item& item, bool highlighted, int32_t ddWidth)
        {
            auto formatString = item.isChecked() ? STR_OPTIONS_DROPDOWN_ITEM_SELECTED : STR_OPTIONS_DROPDOWN_ITEM;

            ColourWithFlags colour = colours[1];
            if (highlighted)
                colour.colour = Colour::white;
            if (item.isDisabled())
                colour = colour.withFlag(ColourFlag::inset, true);

            bool isEnlarged = Config::Get().interface.enlargedUi;
            auto yOffset = isEnlarged ? 6 : 3;
            Formatter ft;
            ft.Add<const utf8*>(item.text);

            // Draw text label
            drawTextEllipsised(rt, ScreenCoordsXY{ 2, yOffset }, ddWidth - 7, formatString, ft, { colour });

            // Draw icon in front of the label
            auto stationObjectIndex = item.value;
            drawEntranceStyleIcon(rt, ScreenCoordsXY{ 12, yOffset - 3 }, stationObjectIndex);
        }

        void ShowEntranceStyleDropdown()
        {
            auto& dropdownWidget = widgets[WIDX_ENTRANCE_STYLE_DROPDOWN - 1];
            auto* ride = GetRide(rideId);

            PopulateEntranceStyleDropdown();

            for (size_t i = 0; i < _entranceDropdownData.size(); i++)
            {
                auto& item = _entranceDropdownData[i];

                Formatter ft;
                ft.Add<StringId>(item.LabelId);

                gDropdown.items[i] = Dropdown::MenuLabel(STR_STATION_STYLE_DROPDOWN, ft);
                gDropdown.items[i].value = item.EntranceTypeId;

                if (item.EntranceTypeId == ride->entranceStyle)
                    gDropdown.items[i].setChecked(true);
            }

            const bool isEnlarged = Config::Get().interface.enlargedUi;
            const auto previewHeight = isEnlarged ? 24 : 17;
            const auto previewWidth = dropdownWidget.width() + 25;

            auto numItems = static_cast<uint32_t>(std::size(_entranceDropdownData));
            auto itemsPerRow = 1;
            auto drawingFunction = [this, previewWidth](Drawing::RenderTarget& rt, const Dropdown::Item& item, bool hover) {
                drawEntranceStyleDropdownItem(rt, item, hover, previewWidth);
            };

            WindowDropdownShowCustom(
                windowPos + ScreenCoordsXY{ dropdownWidget.left, dropdownWidget.top }, dropdownWidget.height(), colours[1], {},
                drawingFunction, numItems, previewWidth, previewHeight, itemsPerRow);
        }

        void MainOnMouseDown(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_VIEW_DROPDOWN:
                    ShowViewDropdown(&widgets[widgetIndex]);
                    break;
                case WIDX_OPEN:
                    ShowOpenDropdown(&widgets[widgetIndex]);
                    break;
                case WIDX_LOCATE:
                    ShowLocateDropdown(&widgets[widgetIndex]);
                    break;
            }
        }

        void MainOnDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex)
        {
            auto& gameState = getGameState();
            switch (widgetIndex)
            {
                case WIDX_VIEW_DROPDOWN:
                    if (dropdownIndex == -1)
                    {
                        dropdownIndex = _viewIndex + 1;
                        auto ride = GetRide(rideId);
                        if (ride != nullptr)
                        {
                            if (dropdownIndex != 0 && dropdownIndex <= ride->numTrains && !ride->flags.has(RideFlag::onTrack))
                            {
                                dropdownIndex = ride->numTrains + 1;
                            }
                            if (dropdownIndex >= gDropdown.numItems)
                            {
                                dropdownIndex = 0;
                            }
                        }
                    }

                    _viewIndex = dropdownIndex;
                    initViewport();
                    invalidate();
                    break;
                case WIDX_OPEN:
                {
                    auto ride = GetRide(rideId);
                    if (ride != nullptr)
                    {
                        auto status = RideStatus::closed;
                        if (dropdownIndex < 0)
                        {
                            dropdownIndex = gDropdown.highlightedIndex;
                        }
                        if (dropdownIndex < static_cast<int32_t>(std::size(gDropdown.items)))
                        {
                            status = static_cast<RideStatus>(gDropdown.items[dropdownIndex].value);
                        }
                        auto gameAction = GameActions::RideSetStatusAction(ride->id, status);
                        GameActions::Execute(&gameAction, gameState);
                    }
                    break;
                }
                case WIDX_LOCATE:
                {
                    if (dropdownIndex == 0)
                    {
                        scrollToViewport();
                    }
                    else if (dropdownIndex == 1)
                    {
                        MainFollowRide();
                    }
                    break;
                }
            }
        }

        void MainUpdate()
        {
            // Update tab animation
            currentFrame++;
            onPrepareDraw();
            invalidateWidget(WIDX_TAB_1);

            // Update status
            auto& gameState = getGameState();
            auto ride = GetRide(rideId);
            if (ride != nullptr)
            {
                if (!ride->windowInvalidateFlags.has(RideInvalidateFlag::main))
                {
                    if (_viewIndex == 0)
                        return;

                    if (_viewIndex <= ride->numTrains)
                    {
                        Vehicle* vehicle = gameState.entities.getEntity<Vehicle>(ride->vehicles[_viewIndex - 1]);
                        if (vehicle == nullptr
                            || (vehicle->status != Vehicle::Status::travelling
                                && vehicle->status != Vehicle::Status::travellingCableLift
                                && vehicle->status != Vehicle::Status::travellingDodgems
                                && vehicle->status != Vehicle::Status::travellingBoat))
                        {
                            return;
                        }
                    }
                }
                ride->windowInvalidateFlags.unset(RideInvalidateFlag::main);
            }
            invalidateWidget(WIDX_STATUS);
        }

        void MainOnTextInput(WidgetIndex widgetIndex, std::string_view text)
        {
            if (widgetIndex != WIDX_RENAME || text.empty())
                return;

            auto ride = GetRide(rideId);
            if (ride != nullptr)
            {
                auto strText = std::string(text);
                auto gameAction = GameActions::RideSetNameAction(ride->id, strText);
                GameActions::Execute(&gameAction, getGameState());
            }
        }

        void MainViewportRotate()
        {
            focus = std::nullopt;
            initViewport();
        }

        void MainOnPrepareDraw()
        {
            int32_t i, widgetHeight;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto& gameState = getGameState();
            setWidgetDisabled(WIDX_CONSTRUCTION, false);
            setWidgetDisabled(
                WIDX_DEMOLISH,
                ride->flags.hasAny(RideFlag::indestructible, RideFlag::indestructibleTrack)
                    && !gameState.cheats.makeAllDestructible);

            uint32_t spriteIds[] = {
                SPR_CLOSED,
                SPR_OPEN,
                SPR_TESTING,
                SPR_G2_SIMULATE,
            };
            widgets[WIDX_OPEN].image = ImageId(spriteIds[EnumValue(ride->status)]);

#ifdef __SIMULATE_IN_RIDE_WINDOW__
            widgets[WIDX_CLOSE_LIGHT].image = SPR_G2_RCT1_CLOSE_BUTTON_0 + (ride->status == RideStatus::closed) * 2
                + widgetIsPressed(*this, WIDX_CLOSE_LIGHT);
            widgets[WIDX_SIMULATE_LIGHT].image = SPR_G2_RCT1_SIMULATE_BUTTON_0 + (ride->status == RideStatus::simulating) * 2
                + widgetIsPressed(*w, WIDX_SIMULATE_LIGHT);
            widgets[WIDX_TEST_LIGHT].image = SPR_G2_RCT1_TEST_BUTTON_0 + (ride->status == RideStatus::testing) * 2
                + widgetIsPressed(*this, WIDX_TEST_LIGHT);
#else
            const auto closeLightImage = SPR_G2_RCT1_CLOSE_BUTTON_0 + (ride->status == RideStatus::closed) * 2
                + widgetIsPressed(*this, WIDX_CLOSE_LIGHT);
            widgets[WIDX_CLOSE_LIGHT].image = ImageId(closeLightImage);

            auto baseSprite = ride->status == RideStatus::simulating ? SPR_G2_RCT1_SIMULATE_BUTTON_0
                                                                     : SPR_G2_RCT1_TEST_BUTTON_0;
            const auto testLightImage = baseSprite
                + (ride->status == RideStatus::testing || ride->status == RideStatus::simulating) * 2
                + widgetIsPressed(*this, WIDX_TEST_LIGHT);
            widgets[WIDX_TEST_LIGHT].image = ImageId(testLightImage);
#endif
            const auto openLightImage = SPR_G2_RCT1_OPEN_BUTTON_0 + (ride->status == RideStatus::open) * 2
                + widgetIsPressed(*this, WIDX_OPEN_LIGHT);
            widgets[WIDX_OPEN_LIGHT].image = ImageId(openLightImage);

            // Anchor main page specific widgets
            widgets[WIDX_VIEWPORT].right = width - 26;
            widgets[WIDX_VIEWPORT].bottom = height - 14;
            widgets[WIDX_STATUS].right = width - 26;
            widgets[WIDX_STATUS].top = height - 13;
            widgets[WIDX_STATUS].bottom = height - 3;
            widgets[WIDX_VIEW].right = width - 60;
            widgets[WIDX_VIEW_DROPDOWN].right = width - 61;
            widgets[WIDX_VIEW_DROPDOWN].left = width - 71;

            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);

            if (ThemeGetFlags() & UITHEME_FLAG_USE_LIGHTS_RIDE)
            {
                widgets[WIDX_OPEN].setHidden();
                widgets[WIDX_CLOSE_LIGHT].setVisible();
                widgets[WIDX_SIMULATE_LIGHT].setHidden();
#ifdef __SIMULATE_IN_RIDE_WINDOW__
                if (ride->supportsStatus(RideStatus::simulating))
                    widgets[WIDX_SIMULATE_LIGHT].setVisible();
#endif
                widgets[WIDX_TEST_LIGHT].setVisible(ride->supportsStatus(RideStatus::testing));
                widgets[WIDX_OPEN_LIGHT].setVisible();

                widgetHeight = widgets[WIDX_PAGE_BACKGROUND].top + 19;
                if (widgets[WIDX_SIMULATE_LIGHT].isVisible())
                {
                    widgets[WIDX_SIMULATE_LIGHT].top = widgetHeight;
                    widgets[WIDX_SIMULATE_LIGHT].bottom = widgetHeight + 13;
                    widgetHeight += 14;
                }
                if (widgets[WIDX_TEST_LIGHT].isVisible())
                {
                    widgets[WIDX_TEST_LIGHT].top = widgetHeight;
                    widgets[WIDX_TEST_LIGHT].bottom = widgetHeight + 13;
                    widgetHeight += 14;
                }
                widgets[WIDX_OPEN_LIGHT].top = widgetHeight;
                widgets[WIDX_OPEN_LIGHT].bottom = widgetHeight + 13;
                widgetHeight += 14 - 24 + kRCT1LightOffset;
            }
            else
            {
                widgets[WIDX_OPEN].setVisible();
                widgets[WIDX_CLOSE_LIGHT].setHidden();
                widgets[WIDX_SIMULATE_LIGHT].setHidden();
                widgets[WIDX_TEST_LIGHT].setHidden();
                widgets[WIDX_OPEN_LIGHT].setHidden();
                widgetHeight = widgets[WIDX_PAGE_BACKGROUND].top + 3;
            }

            for (i = WIDX_CLOSE_LIGHT; i <= WIDX_OPEN_LIGHT; i++)
            {
                widgets[i].left = width - 20;
                widgets[i].right = width - 7;
            }
            for (i = WIDX_OPEN; i <= WIDX_DEMOLISH; i++, widgetHeight += 24)
            {
                widgets[i].left = width - 25;
                widgets[i].right = width - 2;
                widgets[i].top = widgetHeight;
                widgets[i].bottom = widgetHeight + 23;
            }
        }

        StringId GetStatusOverallView(Formatter& ft) const
        {
            auto stringId = kStringIdNone;
            auto ride = GetRide(rideId);
            if (ride != nullptr)
            {
                ride->formatStatusTo(ft);
                stringId = STR_BLACK_STRING;
                if (ride->flags.hasAny(RideFlag::brokenDown, RideFlag::crashed))
                {
                    stringId = STR_RED_OUTLINED_STRING;
                }
            }
            return stringId;
        }

        StringId GetStatusVehicle(Formatter& ft) const
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return kStringIdEmpty;

            auto vehicle = getGameState().entities.getEntity<Vehicle>(ride->vehicles[_viewIndex - 1]);
            if (vehicle == nullptr)
                return kStringIdEmpty;

            auto& rtd = ride->getRideTypeDescriptor();
            if (vehicle->status != Vehicle::Status::crashing && vehicle->status != Vehicle::Status::crashed)
            {
                auto trackType = vehicle->GetTrackType();
                if (trackType == TrackElemType::blockBrakes || trackType == TrackElemType::cableLiftHill
                    || trackType == TrackElemType::up25ToFlat || trackType == TrackElemType::up60ToFlat
                    || trackType == TrackElemType::diagUp25ToFlat || trackType == TrackElemType::diagUp60ToFlat
                    || trackType == TrackElemType::diagBlockBrakes)
                {
                    if (rtd.SupportsTrackGroup(TrackGroup::blockBrakes) && vehicle->velocity == 0)
                    {
                        ft.Add<StringId>(STR_STOPPED_BY_BLOCK_BRAKES);
                        return STR_BLACK_STRING;
                    }
                }
            }

            if (rtd.specialType == RtdSpecialType::miniGolf)
                return kStringIdEmpty;

            auto stringId = VehicleStatusNames[EnumValue(vehicle->status)];
            if (ride->getRideTypeDescriptor().flags.has(RtdFlag::singleSession)
                && vehicle->status <= Vehicle::Status::unloadingPassengers)
            {
                stringId = SingleSessionVehicleStatusNames[EnumValue(vehicle->status)];
            }

            ft.Add<StringId>(stringId);
            uint16_t speedInMph = ToHumanReadableSpeed(abs(vehicle->velocity));
            ft.Add<uint16_t>(speedInMph);
            const RideComponentName stationName = GetRideComponentName(ride->getRideTypeDescriptor().NameConvention.station);
            ft.Add<StringId>(ride->numStations > 1 ? stationName.number : stationName.singular);
            ft.Add<uint16_t>(vehicle->current_station.ToUnderlying() + 1);

            if (stringId != STR_CRASHING && stringId != STR_CRASHED_0)
                return STR_BLACK_STRING;
            else
                return STR_RED_OUTLINED_STRING;
        }

        StringId GetStatusStation(Formatter& ft) const
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return kStringIdNone;

            const auto stationIndex = GetStationIndexFromViewSelection();
            if (!stationIndex)
            {
                return kStringIdNone;
            }

            const auto& station = ride->getStation(*stationIndex);
            StringId stringId = kStringIdEmpty;
            // Entrance / exit
            if (ride->status == RideStatus::closed)
            {
                if (station.entrance.isNull())
                    stringId = STR_NO_ENTRANCE;
                else if (station.exit.isNull())
                    stringId = STR_NO_EXIT;
            }
            else
            {
                if (station.entrance.isNull())
                    stringId = STR_EXIT_ONLY;
            }
            // Queue length
            if (stringId == kStringIdEmpty)
            {
                stringId = STR_QUEUE_EMPTY;
                uint16_t queueLength = ride->getStation(*stationIndex).queueLength;
                if (queueLength == 1)
                    stringId = STR_QUEUE_ONE_PERSON;
                else if (queueLength > 1)
                    stringId = STR_QUEUE_PEOPLE;

                ft.Add<StringId>(stringId);
                ft.Add<uint16_t>(queueLength);
            }
            else
            {
                ft.Add<StringId>(stringId);
            }

            return STR_BLACK_STRING;
        }

        StringId GetStatus(Formatter& ft) const
        {
            auto ride = GetRide(rideId);
            if (_viewIndex == 0)
                return GetStatusOverallView(ft);
            if (ride != nullptr && _viewIndex <= ride->numTrains)
                return GetStatusVehicle(ft);
            if (ride != nullptr && ride->flags.has(RideFlag::brokenDown))
                return GetStatusOverallView(ft);
            return GetStatusStation(ft);
        }

        void MainOnDraw(RenderTarget& rt)
        {
            WindowDrawWidgets(*this, rt);
            drawTabImages(rt);

            // Viewport and ear icon
            if (viewport != nullptr)
            {
                WindowDrawViewport(rt, *this);
                if (viewport->flags.has(ViewportFlag::soundOn))
                    GfxDrawSprite(rt, ImageId(SPR_HEARING_VIEWPORT), WindowGetViewportSoundIconPos(*this));
            }

            // View dropdown
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto ft = Formatter();
            if (_viewIndex != 0)
            {
                if (_viewIndex > ride->numTrains)
                {
                    ft.Add<StringId>(GetRideComponentName(ride->getRideTypeDescriptor().NameConvention.station).number);
                    ft.Add<uint16_t>(_viewIndex - ride->numTrains);
                }
                else
                {
                    ft.Add<StringId>(GetRideComponentName(ride->getRideTypeDescriptor().NameConvention.vehicle).number);
                    ft.Add<uint16_t>(_viewIndex);
                }
            }
            else
            {
                ft.Add<StringId>(STR_OVERALL_VIEW);
            }

            auto* widget = &widgets[WIDX_VIEW];
            drawText(
                rt, { windowPos.x + (widget->left + widget->right - 11) / 2, windowPos.y + widget->textTop() },
                STR_WINDOW_COLOUR_2_STRINGID, ft, { TextAlignment::centre });

            // Status
            ft = Formatter();
            widget = &widgets[WIDX_STATUS];
            StringId rideStatus = GetStatus(ft);
            drawTextEllipsised(
                rt, windowPos + ScreenCoordsXY{ (widget->left + widget->right) / 2, widget->top }, widget->width() - 1,
                rideStatus, ft, { TextAlignment::centre });
        }

#pragma endregion

#pragma region Vehicle

        void VehicleOnMouseUp(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
            }
        }

        void VehicleResize()
        {
            auto bottom = widgets[WIDX_VEHICLE_TRAINS].bottom + 6 - getTitleBarDiffNormal();
            WindowSetResize(*this, { kMinimumWindowWidth, bottom }, { kMinimumWindowWidth, bottom });
        }

        void VehicleOnMouseDown(WidgetIndex widgetIndex)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            switch (widgetIndex)
            {
                case WIDX_VEHICLE_TYPE_DROPDOWN:
                    ShowVehicleTypeDropdown(&widgets[widgetIndex]);
                    break;
                case WIDX_VEHICLE_REVERSED_TRAINS_CHECKBOX:
                    ride->setReversedTrains(!ride->flags.has(RideFlag::reversedTrains));
                    break;
                case WIDX_VEHICLE_TRAINS:
                {
                    const auto rideSetVehicleAction = GameActions::RideSetVehicleAction(
                        ride->id, GameActions::RideSetVehicleType::numTrains, ride->numTrains);
                    const auto result = GameActions::Query(&rideSetVehicleAction, getGameState());
                    if (result.error == GameActions::Status::ok)
                    {
                        bool limit = !getGameState().cheats.disableTrainLengthLimit;
                        uint8_t minValue = 1;
                        uint8_t maxValue = limit ? ride->maxTrains : Limits::kMaxTrainsPerRide;

                        RideComponentType vehicleType = ride->getRideTypeDescriptor().NameConvention.vehicle;
                        StringId title = GetRideComponentName(vehicleType).capitalised_plural;

                        Formatter ft;
                        ft.Add<int16_t>(minValue);
                        ft.Add<int16_t>(maxValue);

                        uint8_t value = ride->numTrains;
                        std::string text = FormatStringID(STR_COMMA16, static_cast<int16_t>(value));

                        int32_t maxLength = static_cast<int32_t>(std::to_string(maxValue).length());
                        WindowTextInputRawOpen(this, WIDX_VEHICLE_TRAINS, title, STR_ENTER_VALUE, ft, text.c_str(), maxLength);
                    }
                    else
                    {
                        auto* windowManager = Ui::GetWindowManager();
                        windowManager->ShowError(result.getErrorTitle(), result.getErrorMessage());
                    }
                    break;
                }
                case WIDX_VEHICLE_TRAINS_INCREASE:
                    if (ride->numTrains < Limits::kMaxTrainsPerRide)
                        ride->setNumTrains(ride->numTrains + 1);
                    break;
                case WIDX_VEHICLE_TRAINS_DECREASE:
                    if (ride->numTrains > 1)
                        ride->setNumTrains(ride->numTrains - 1);
                    break;
                case WIDX_VEHICLE_CARS_PER_TRAIN:
                {
                    const auto rideSetVehicleAction = GameActions::RideSetVehicleAction(
                        ride->id, GameActions::RideSetVehicleType::numCarsPerTrain, ride->numCarsPerTrain);
                    const auto result = GameActions::Query(&rideSetVehicleAction, getGameState());
                    if (result.error == GameActions::Status::ok)
                    {
                        bool limit = !getGameState().cheats.disableTrainLengthLimit;
                        auto rideEntry = ride->getRideEntry();
                        int16_t minValue = (limit ? ride->minCarsPerTrain : 1) - rideEntry->zero_cars;
                        int16_t maxValue;
                        if (rideEntry->cars_per_flat_ride == kNoFlatRideCars)
                            maxValue = (limit ? ride->maxCarsPerTrain : Limits::kMaxCarsPerTrain) - rideEntry->zero_cars;
                        else
                            maxValue = rideEntry->max_cars_in_train;

                        StringId title = STR_CARS_PER_TRAIN;

                        Formatter ft;
                        ft.Add<int16_t>(minValue);
                        ft.Add<int16_t>(maxValue);

                        int16_t value = ride->numCarsPerTrain - rideEntry->zero_cars;
                        std::string text = FormatStringID(STR_COMMA16, value);

                        int32_t maxLength = static_cast<int32_t>(std::to_string(maxValue).length());
                        WindowTextInputRawOpen(
                            this, WIDX_VEHICLE_CARS_PER_TRAIN, title, STR_ENTER_VALUE, ft, text.c_str(), maxLength);
                    }
                    else
                    {
                        auto* windowManager = Ui::GetWindowManager();
                        windowManager->ShowError(result.getErrorTitle(), result.getErrorMessage());
                    }
                    break;
                }
                case WIDX_VEHICLE_CARS_PER_TRAIN_INCREASE:
                    if (ride->numCarsPerTrain < Limits::kMaxCarsPerTrain)
                        ride->setNumCarsPerTrain(ride->numCarsPerTrain + 1);
                    break;
                case WIDX_VEHICLE_CARS_PER_TRAIN_DECREASE:
                    if (ride->numCarsPerTrain > 1)
                        ride->setNumCarsPerTrain(ride->numCarsPerTrain - 1);
                    break;
            }
        }

        void VehicleOnDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex)
        {
            if (dropdownIndex == -1)
                return;

            switch (widgetIndex)
            {
                case WIDX_VEHICLE_TYPE_DROPDOWN:
                    if (dropdownIndex >= 0 && static_cast<std::size_t>(dropdownIndex) < _vehicleDropdownData.size())
                    {
                        auto ride = GetRide(rideId);
                        if (ride != nullptr)
                        {
                            auto newRideType = _vehicleDropdownData[dropdownIndex].SubTypeId;
                            ride->setRideEntry(newRideType);
                        }
                    }
                    break;
            }
        }

        void VehicleUpdate()
        {
            currentFrame++;
            onPrepareDraw();
            invalidateWidget(WIDX_TAB_2);
        }

        void VehicleOnTextInput(WidgetIndex widgetIndex, std::string_view text)
        {
            if (text.empty())
                return;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            if (widgetIndex == WIDX_VEHICLE_TRAINS)
            {
                bool limit = !getGameState().cheats.disableTrainLengthLimit;
                uint8_t minValue = 1;
                uint8_t maxValue = limit ? ride->maxTrains : Limits::kMaxTrainsPerRide;
                try
                {
                    int32_t input = std::stoi(std::string(text));
                    uint8_t value = std::clamp<int32_t>(input, minValue, maxValue);
                    ride->setNumTrains(value);
                }
                catch (const std::logic_error&)
                {
                    // std::stoi can throw std::out_of_range or std::invalid_argument
                }
            }
            else if (widgetIndex == WIDX_VEHICLE_CARS_PER_TRAIN)
            {
                bool limit = !getGameState().cheats.disableTrainLengthLimit;
                auto rideEntry = ride->getRideEntry();
                uint8_t minValue = limit ? ride->minCarsPerTrain : 1;
                uint8_t maxValue;
                if (rideEntry->cars_per_flat_ride == kNoFlatRideCars)
                    maxValue = limit ? ride->maxCarsPerTrain : Limits::kMaxCarsPerTrain;
                else
                    maxValue = rideEntry->max_cars_in_train;
                try
                {
                    int32_t input = std::stoi(std::string(text)) + rideEntry->zero_cars;
                    uint8_t value = std::clamp<int32_t>(input, minValue, maxValue);
                    ride->setNumCarsPerTrain(value);
                }
                catch (const std::logic_error&)
                {
                    // std::stoi can throw std::out_of_range or std::invalid_argument
                }
            }
        }

        StringWithArgs VehicleTooltip(const WidgetIndex widgetIndex, StringId fallback)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return { kStringIdNone, {} };

            switch (widgetIndex)
            {
                case WIDX_VEHICLE_TRAINS:
                case WIDX_VEHICLE_TRAINS_DECREASE:
                case WIDX_VEHICLE_TRAINS_INCREASE:
                {
                    auto ft = Formatter();

                    RideComponentType vehicleType = ride->getRideTypeDescriptor().NameConvention.vehicle;
                    StringId stringId = GetRideComponentName(vehicleType).count;
                    if (ride->maxTrains > 1)
                    {
                        stringId = GetRideComponentName(vehicleType).count_plural;
                    }
                    ft.Add<StringId>(stringId);
                    ft.Add<uint16_t>(ride->maxTrains);
                    return { fallback, ft };
                }
                case WIDX_VEHICLE_CARS_PER_TRAIN:
                case WIDX_VEHICLE_CARS_PER_TRAIN_DECREASE:
                case WIDX_VEHICLE_CARS_PER_TRAIN_INCREASE:
                {
                    auto rideEntry = ride->getRideEntry();
                    if (rideEntry == nullptr)
                        return { kStringIdNone, {} };

                    auto ft = Formatter();
                    ft.Add<uint16_t>(std::max(uint8_t(1), ride->maxCarsPerTrain) - rideEntry->zero_cars);

                    StringId stringId = GetRideComponentName(RideComponentType::car).singular;
                    if (ride->maxCarsPerTrain - rideEntry->zero_cars > 1)
                    {
                        stringId = GetRideComponentName(RideComponentType::car).plural;
                    }
                    ft.Add<StringId>(stringId);
                    return { fallback, ft };
                }
            }
            return { fallback, {} };
        }

        void VehicleOnPrepareDraw()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto* rideEntry = ride->getRideEntry();

            // Widget setup
            int16_t carsPerTrain = ride->numCarsPerTrain - rideEntry->zero_cars;

            // Vehicle type
            widgets[WIDX_VEHICLE_TYPE].text = rideEntry->naming.Name;

            const auto& gameState = getGameState();

            // Trains
            const bool showTrains = rideEntry->cars_per_flat_ride > 1 || gameState.cheats.disableTrainLengthLimit;
            widgets[WIDX_VEHICLE_TRAINS].setVisible(showTrains);
            widgets[WIDX_VEHICLE_TRAINS_INCREASE].setVisible(showTrains);
            widgets[WIDX_VEHICLE_TRAINS_DECREASE].setVisible(showTrains);

            // Cars per train
            const bool showCarsPerTrain = rideEntry->zero_cars + 1 < rideEntry->max_cars_in_train
                || gameState.cheats.disableTrainLengthLimit;
            widgets[WIDX_VEHICLE_CARS_PER_TRAIN].setVisible(showCarsPerTrain);
            widgets[WIDX_VEHICLE_CARS_PER_TRAIN_INCREASE].setVisible(showCarsPerTrain);
            widgets[WIDX_VEHICLE_CARS_PER_TRAIN_DECREASE].setVisible(showCarsPerTrain);

            const bool showReversed = (ride->getRideTypeDescriptor().flags.has(RtdFlag::allowReversedTrains)
                                       && !rideEntry->flags.has(RideEntryFlag::noReverseOption))
                || (gameState.cheats.disableTrainLengthLimit && !ride->getRideTypeDescriptor().flags.has(RtdFlag::isFlatRide));

            widgets[WIDX_VEHICLE_REVERSED_TRAINS_CHECKBOX].setVisible(showReversed);
            setWidgetPressed(WIDX_VEHICLE_REVERSED_TRAINS_CHECKBOX, ride->flags.has(RideFlag::reversedTrains));

            RideComponentType vehicleType = ride->getRideTypeDescriptor().NameConvention.vehicle;
            auto stringId = GetRideComponentName(vehicleType).count;
            if (ride->numTrains > 1)
            {
                stringId = GetRideComponentName(vehicleType).count_plural;
            }
            _spinnerCaption0 = FormatStringID(stringId, static_cast<uint16_t>(ride->numTrains));
            widgets[WIDX_VEHICLE_TRAINS].setString(_spinnerCaption0.c_str());

            _windowTitle = ride->getName();
            widgets[WIDX_TITLE].setString(_windowTitle.c_str());

            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);

            auto carsPerTrainStringId = abs(carsPerTrain) == 1 ? STR_1_CAR_PER_TRAIN : STR_X_CARS_PER_TRAIN;
            _spinnerCaption1 = FormatStringID(carsPerTrainStringId, carsPerTrain);
            widgets[WIDX_VEHICLE_CARS_PER_TRAIN].setString(_spinnerCaption1.c_str());
        }

        void VehicleOnDraw(RenderTarget& rt)
        {
            WindowDrawWidgets(*this, rt);
            drawTabImages(rt);

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return;

            auto screenCoords = windowPos + ScreenCoordsXY{ 8, widgets[WIDX_VEHICLE_TYPE_DROPDOWN].bottom + 5 };
            // Description
            auto ft = Formatter();
            ft.Add<StringId>(rideEntry->naming.Description);
            screenCoords.y += drawTextWrapped(rt, screenCoords, 300, STR_BLACK_STRING, ft, { TextAlignment::left });
            screenCoords.y += 2;

            // Capacity
            ft = Formatter();
            ft.Add<StringId>(rideEntry->capacity);
            drawText(rt, screenCoords, STR_CAPACITY, ft);

            // Excitement Factor
            if (rideEntry->excitement_multiplier != 0)
            {
                screenCoords.y += kListRowHeight;

                ft = Formatter();
                ft.Add<int16_t>(abs(rideEntry->excitement_multiplier));
                StringId stringId = rideEntry->excitement_multiplier > 0 ? STR_EXCITEMENT_FACTOR
                                                                         : STR_EXCITEMENT_FACTOR_NEGATIVE;
                drawText(rt, screenCoords, stringId, ft);
            }

            // Intensity Factor
            if (rideEntry->intensity_multiplier != 0)
            {
                int32_t lineHeight = FontGetLineHeight(FontStyle::medium);
                if (lineHeight != 10)
                    screenCoords.x += 150;
                else
                    screenCoords.y += kListRowHeight;

                ft = Formatter();
                ft.Add<int16_t>(abs(rideEntry->intensity_multiplier));
                StringId stringId = rideEntry->intensity_multiplier > 0 ? STR_INTENSITY_FACTOR : STR_INTENSITY_FACTOR_NEGATIVE;
                drawText(rt, screenCoords, stringId, ft);

                if (lineHeight != 10)
                    screenCoords.x -= 150;
            }

            // Nausea Factor
            if (rideEntry->nausea_multiplier != 0)
            {
                screenCoords.y += kListRowHeight;

                ft = Formatter();
                ft.Add<int16_t>(abs(rideEntry->nausea_multiplier));
                StringId stringId = rideEntry->nausea_multiplier > 0 ? STR_NAUSEA_FACTOR : STR_NAUSEA_FACTOR_NEGATIVE;
                drawText(rt, screenCoords, stringId, ft);
            }

            const auto minimumPreviewStart = screenCoords.y - windowPos.y + kListRowHeight + 5;
            if (minimumPreviewStart > widgets[WIDX_VEHICLE_TRAINS_PREVIEW].top)
            {
                auto heightIncrease = minimumPreviewStart - widgets[WIDX_VEHICLE_TRAINS_PREVIEW].top;
                height += heightIncrease;
                resizeFrame();

                for (auto i = EnumValue(WIDX_VEHICLE_TRAINS_PREVIEW); i <= WIDX_VEHICLE_CARS_PER_TRAIN_DECREASE; i++)
                {
                    widgets[i].moveDown(heightIncrease);
                }
            }
        }

        static ImageId getVehiclePreviewImageId(
            const Ride& ride, const CarEntry& carEntry, int32_t trainIndex, int32_t carIndex, bool isReversed)
        {
            int32_t vehicleColourIndex = 0;

            switch (ride.vehicleColourSettings)
            {
                case VehicleColourSettings::same:
                    vehicleColourIndex = 0;
                    break;

                case VehicleColourSettings::perTrain:
                    vehicleColourIndex = trainIndex;
                    break;

                case VehicleColourSettings::perCar:
                    vehicleColourIndex = carIndex;
                    break;
            }

            VehicleColour vehicleColour = RideGetVehicleColour(ride, vehicleColourIndex);

            ImageIndex imageIndex = carEntry.spriteByYaw(Entity::Yaw::kBaseRotation / 2, SpriteGroupType::slopeFlat);

            if (isReversed)
            {
                auto baseRotation = carEntry.numRotationSprites(SpriteGroupType::slopeFlat);
                imageIndex = carEntry.spriteByYaw(
                    (imageIndex + (baseRotation / 2)) & (baseRotation - 1), SpriteGroupType::slopeFlat);
            }

            return applyPreviewVehicleColour(imageIndex, carEntry, vehicleColour);
        }

        struct VehicleDrawInfo
        {
            int16_t x;
            int16_t y;
            ImageId imageId;
        };

        static size_t prepareTrainCarImages(
            const Ride& ride, const RideObjectEntry& rideEntry, int32_t trainIndex, bool isReversed, int32_t x, int32_t y,
            std::span<VehicleDrawInfo> out)
        {
            size_t count = 0;

            for (int32_t j = 0; j < ride.numCarsPerTrain; ++j)
            {
                const int32_t carIndex = isReversed ? (ride.numCarsPerTrain - 1 - j) : j;

                const auto vehicleIndex = RideEntryGetVehicleAtPosition(ride.subtype, ride.numCarsPerTrain, carIndex);
                const auto& carEntry = rideEntry.Cars[vehicleIndex];

                const int32_t dx = carEntry.spacing / 17432;
                const int32_t dy = (carEntry.spacing / 2) / 17432;

                x += dx;
                y -= dy;

                auto imageId = getVehiclePreviewImageId(ride, carEntry, trainIndex, carIndex, isReversed);

                out[count++] = VehicleDrawInfo{ .x = static_cast<int16_t>(x),
                                                .y = static_cast<int16_t>(y),
                                                .imageId = imageId };

                x += dx;
                y -= dy;
            }

            return count;
        }

        void VehicleOnScrollDraw(RenderTarget& rt, int32_t scrollIndex)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto* rideEntry = ride->getRideEntry();

            // Background
            Rectangle::fill(rt, { { rt.x, rt.y }, { rt.x + rt.width, rt.y + rt.height } }, PaletteIndex::pi12);

            const Widget& widget = widgets[WIDX_VEHICLE_TRAINS_PREVIEW];
            int32_t startX = std::max(2, (widget.width() - 1 - ((ride->numTrains - 1) * 36)) / 2 - 25);
            int32_t startY = widget.height() - 5;

            bool isReversed = ride->flags.has(RideFlag::reversedTrains);
            const int32_t firstCarIndex = (isReversed) ? ride->numCarsPerTrain - 1 : 0;
            const auto& firstCarEntry = rideEntry->Cars[RideEntryGetVehicleAtPosition(
                ride->subtype, ride->numCarsPerTrain, firstCarIndex)];
            startY += firstCarEntry.tabHeight;

            // Prepare and draw each train
            for (int32_t i = 0; i < ride->numTrains; i++)
            {
                VehicleDrawInfo trainCarImages[Limits::kMaxCarsPerTrain];

                std::span images(trainCarImages);
                auto count = prepareTrainCarImages(*ride, *rideEntry, i, isReversed, startX, startY, images);

                if (ride->getRideTypeDescriptor().flags.has(RtdFlag::layeredVehiclePreview) && count >= 2)
                {
                    std::swap(images[count - 1], images[count - 2]);
                }

                // Draw each car in the train
                for (auto& image : std::views::reverse(images.first(count)))
                {
                    GfxDrawSprite(rt, image.imageId, { image.x, image.y });
                }

                startX += 36;
            }
        }

#pragma endregion

#pragma region Operating

        static std::string formatSpeed(int32_t internalSpeed)
        {
            // Calculate unit-based measured speed.
            int32_t measuredSpeed;
            switch (Config::Get().general.measurementFormat)
            {
                default:
                case MeasurementFormat::imperial:
                    measuredSpeed = internalSpeed;
                    break;
                case MeasurementFormat::metric:
                    measuredSpeed = MphToKmph(internalSpeed);
                    break;
                case MeasurementFormat::SI:
                    measuredSpeed = MphToDmps(internalSpeed);
                    break;
            }

            // Format measured speed to text.
            switch (Config::Get().general.measurementFormat)
            {
                default:
                case MeasurementFormat::imperial:
                    return FormatStringID(STR_COMMA16, measuredSpeed);
                case MeasurementFormat::metric:
                    return FormatStringID(STR_COMMA16, measuredSpeed);
                case MeasurementFormat::SI:
                    return FormatStringID(STR_UNIT1DP_NO_SUFFIX, measuredSpeed);
            }
        }

        static double parseDecimal(std::string_view text)
        {
            // Parse decimal number (similar to StringToMoney).
            const char* decimalPoint = LanguageGetString(STR_LOCALE_DECIMAL_POINT);
            char processedString[128] = {};

            Guard::Assert(text.length() < sizeof(processedString));

            uint32_t numNumbers = 0;
            bool hasMinus = false;
            bool hasDecSep = false;
            const char* src_ptr = text.data();
            char* dst_ptr = processedString;

            // Process the string, keeping only numbers decimal, and minus sign(s).
            while (*src_ptr != '\0')
            {
                if (*src_ptr >= '0' && *src_ptr <= '9')
                {
                    numNumbers++;
                }
                else if (*src_ptr == decimalPoint[0])
                {
                    if (hasDecSep)
                        return 0;
                    hasDecSep = true;

                    // Replace localised decimal separator with an English one.
                    *dst_ptr++ = '.';
                    src_ptr++;
                    continue;
                }
                else if (*src_ptr == '-')
                {
                    if (hasMinus)
                        return 0;
                    hasMinus = true;
                }
                else
                {
                    // Skip invalid characters.
                    src_ptr++;
                    continue;
                }

                // Copy numeric values.
                *dst_ptr++ = *src_ptr;
                src_ptr++;
            }

            // Terminate destination string.
            *dst_ptr = '\0';

            if (numNumbers == 0)
                return 0;

            if (hasMinus && processedString[0] != '-')
            {
                // If there is a minus sign, it has to be at position 0 in order to be valid.
                return 0;
            }

            // Due to the nature of strstr and strtok, decimals at the very beginning will be ignored, causing
            // ".1" to be interpreted as "1". To prevent this, prefix with "0" if decimal is at the beginning.
            if (processedString[0] == decimalPoint[0])
            {
                for (size_t i = strlen(processedString); i >= 1; i--)
                    processedString[i] = processedString[i - 1];
                processedString[0] = '0';
            }

            try
            {
                return std::stod(processedString, nullptr);
            }
            catch (const std::logic_error&)
            {
                // std::stod can throw std::out_of_range or std::invalid_argument
                return 0;
            }
        }

        static int32_t parseSpeed(std::string_view text, double factor, int32_t minValue, int32_t maxValue)
        {
            double input = parseDecimal(text);

            // Convert to internal speed. Factors from UnitConversion.cpp
            switch (Config::Get().general.measurementFormat)
            {
                case MeasurementFormat::imperial:
                    break;
                case MeasurementFormat::metric:
                    factor /= 1.609375;
                    break;
                case MeasurementFormat::SI:
                    input *= 10;
                    factor /= 4.4704;
                    break;
            }
            int32_t internalSpeed = input * factor;

            // Fix UI rounding by choosing internal speed most accurate to input
            int32_t value = internalSpeed;
            double dev = std::abs(input - value / factor);
            double prevDev = std::abs(input - (value - 1) / factor);
            double nextDev = std::abs(input - (value + 1) / factor);
            if (prevDev < dev)
            {
                value = internalSpeed - 1;
                dev = prevDev;
            }
            if (nextDev < dev)
            {
                value = internalSpeed + 1;
            }

            return std::clamp(value, minValue, maxValue);
        }

        void ModeTweakIncrease()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto& operatingSettings = ride->getRideTypeDescriptor().OperatingSettings;
            const auto& gameState = getGameState();
            uint8_t maxValue = operatingSettings.MaxValue;
            uint8_t minValue = gameState.cheats.unlockOperatingLimits ? 0 : operatingSettings.MinValue;

            if (gameState.cheats.unlockOperatingLimits)
            {
                maxValue = Limits::kCheatsMaxOperatingLimit;
            }

            uint8_t increment = ride->mode == RideMode::dodgems ? 10 : 1;

            SetOperatingSetting(
                rideId, GameActions::RideSetSetting::operation,
                std::clamp<int16_t>(ride->operationOption + increment, minValue, maxValue));
        }

        void ModeTweakDecrease()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto& operatingSettings = ride->getRideTypeDescriptor().OperatingSettings;
            const auto& gameState = getGameState();
            uint8_t maxValue = operatingSettings.MaxValue;
            uint8_t minValue = gameState.cheats.unlockOperatingLimits ? 0 : operatingSettings.MinValue;
            if (gameState.cheats.unlockOperatingLimits)
            {
                maxValue = Limits::kCheatsMaxOperatingLimit;
            }

            uint8_t decrement = ride->mode == RideMode::dodgems ? 10 : 1;

            SetOperatingSetting(
                rideId, GameActions::RideSetSetting::operation,
                std::clamp<int16_t>(ride->operationOption - decrement, minValue, maxValue));
        }

        void ModeDropdown(Widget* widget)
        {
            Widget* dropdownWidget;

            dropdownWidget = widget - 1;
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            RideModes availableModes = ride->getAvailableModes();

            // Create dropdown list
            auto numAvailableModes = 0;
            auto checkedIndex = -1;
            for (auto i = 0; i < static_cast<uint8_t>(RideMode::count); i++)
            {
                if (availableModes.has(static_cast<RideMode>(i)))
                {
                    gDropdown.items[numAvailableModes] = Dropdown::MenuLabel(kRideModeNames[i]);

                    if (ride->mode == static_cast<RideMode>(i))
                        checkedIndex = numAvailableModes;

                    numAvailableModes++;
                }
            }

            WindowDropdownShowTextCustomWidth(
                { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(), colours[1],
                0, {}, numAvailableModes, widget->right - dropdownWidget->left);

            if (checkedIndex != -1)
            {
                gDropdown.items[checkedIndex].setChecked(true);
            }
        }

        void LoadDropdown(Widget* widget)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto dropdownWidget = widget - 1;
            for (auto i = 0; i < 5; i++)
            {
                gDropdown.items[i] = Dropdown::MenuLabel(VehicleLoadNames[i]);
            }
            WindowDropdownShowTextCustomWidth(
                { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(), colours[1],
                0, {}, 5, widget->right - dropdownWidget->left);

            gDropdown.items[ride->departFlags & RIDE_DEPART_WAIT_FOR_LOAD_MASK].setChecked(true);
        }

        void OperatingOnMouseUp(WidgetIndex widgetIndex)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
                case WIDX_LOAD_CHECKBOX:
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::departure, ride->departFlags ^ RIDE_DEPART_WAIT_FOR_LOAD);
                    break;
                case WIDX_LEAVE_WHEN_ANOTHER_ARRIVES_CHECKBOX:
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::departure,
                        ride->departFlags ^ RIDE_DEPART_LEAVE_WHEN_ANOTHER_ARRIVES);
                    break;
                case WIDX_MINIMUM_LENGTH_CHECKBOX:
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::departure,
                        ride->departFlags ^ RIDE_DEPART_WAIT_FOR_MINIMUM_LENGTH);
                    break;
                case WIDX_MAXIMUM_LENGTH_CHECKBOX:
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::departure,
                        ride->departFlags ^ RIDE_DEPART_WAIT_FOR_MAXIMUM_LENGTH);
                    break;
                case WIDX_SYNCHRONISE_WITH_ADJACENT_STATIONS_CHECKBOX:
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::departure,
                        ride->departFlags ^ RIDE_DEPART_SYNCHRONISE_WITH_ADJACENT_STATIONS);
                    break;
            }
        }

        void OperatingResize()
        {
            auto bottom = _operatingPanelHeight - getTitleBarDiffNormal();
            WindowSetResize(*this, { kMinimumWindowWidth, bottom }, { kMinimumWindowWidth, bottom });
        }

        void OperatingOnMouseDown(WidgetIndex widgetIndex)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            uint8_t upperBound, lowerBound;
            switch (widgetIndex)
            {
                case WIDX_MODE_TWEAK:
                    OperatingTweakTextInput(*ride);
                    break;
                case WIDX_MODE_TWEAK_INCREASE:
                    ModeTweakIncrease();
                    break;
                case WIDX_MODE_TWEAK_DECREASE:
                    ModeTweakDecrease();
                    break;
                case WIDX_LIFT_HILL_SPEED:
                    OperatingLiftHillSpeedTextInput(*ride);
                    break;
                case WIDX_LIFT_HILL_SPEED_INCREASE:
                    upperBound = getGameState().cheats.unlockOperatingLimits
                        ? Limits::kCheatsMaxOperatingLimit
                        : ride->getRideTypeDescriptor().LiftData.maximum_speed;
                    lowerBound = getGameState().cheats.unlockOperatingLimits
                        ? 0
                        : ride->getRideTypeDescriptor().LiftData.minimum_speed;
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::liftHillSpeed,
                        std::clamp<int16_t>(ride->liftHillSpeed + 1, lowerBound, upperBound));
                    break;
                case WIDX_LIFT_HILL_SPEED_DECREASE:
                    upperBound = getGameState().cheats.unlockOperatingLimits
                        ? Limits::kCheatsMaxOperatingLimit
                        : ride->getRideTypeDescriptor().LiftData.maximum_speed;
                    lowerBound = getGameState().cheats.unlockOperatingLimits
                        ? 0
                        : ride->getRideTypeDescriptor().LiftData.minimum_speed;
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::liftHillSpeed,
                        std::clamp<int16_t>(ride->liftHillSpeed - 1, lowerBound, upperBound));
                    break;
                case WIDX_MINIMUM_LENGTH:
                    OperatingLengthWindow(WIDX_MINIMUM_LENGTH);
                    break;
                case WIDX_MAXIMUM_LENGTH:
                    OperatingLengthWindow(WIDX_MAXIMUM_LENGTH);
                    break;
                case WIDX_MINIMUM_LENGTH_INCREASE:
                    upperBound = Limits::kMaxWaitingTime;
                    lowerBound = 0;
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::minWaitingTime,
                        std::clamp<int16_t>(ride->minWaitingTime + 1, lowerBound, upperBound));
                    break;
                case WIDX_MINIMUM_LENGTH_DECREASE:
                    upperBound = Limits::kMaxWaitingTime;
                    lowerBound = 0;
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::minWaitingTime,
                        std::clamp<int16_t>(ride->minWaitingTime - 1, lowerBound, upperBound));
                    break;
                case WIDX_MAXIMUM_LENGTH_INCREASE:
                    upperBound = Limits::kMaxWaitingTime;
                    lowerBound = 0;
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::maxWaitingTime,
                        std::clamp<int16_t>(ride->maxWaitingTime + 1, lowerBound, upperBound));
                    break;
                case WIDX_MAXIMUM_LENGTH_DECREASE:
                    upperBound = Limits::kMaxWaitingTime;
                    lowerBound = 0;
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::maxWaitingTime,
                        std::clamp<int16_t>(ride->maxWaitingTime - 1, lowerBound, upperBound));
                    break;
                case WIDX_MODE_DROPDOWN:
                    ModeDropdown(&widgets[widgetIndex]);
                    break;
                case WIDX_LOAD_DROPDOWN:
                    LoadDropdown(&widgets[widgetIndex]);
                    break;
                case WIDX_OPERATE_NUMBER_OF_CIRCUITS:
                    OperatingNumberOfCircuitsTextInput(*ride);
                    break;
                case WIDX_OPERATE_NUMBER_OF_CIRCUITS_INCREASE:
                    upperBound = getGameState().cheats.unlockOperatingLimits ? Limits::kCheatsMaxOperatingLimit
                                                                             : Limits::kMaxCircuitsPerRide;
                    lowerBound = 1;
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::numCircuits,
                        std::clamp<int16_t>(ride->numCircuits + 1, lowerBound, upperBound));
                    break;
                case WIDX_OPERATE_NUMBER_OF_CIRCUITS_DECREASE:
                    upperBound = getGameState().cheats.unlockOperatingLimits ? Limits::kCheatsMaxOperatingLimit
                                                                             : Limits::kMaxCircuitsPerRide;
                    lowerBound = 1;
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::numCircuits,
                        std::clamp<int16_t>(ride->numCircuits - 1, lowerBound, upperBound));
                    break;
                case WIDX_RIDE_TYPE_DROPDOWN:
                    ShowRideTypeDropdown(&widgets[widgetIndex]);
                    break;
            }
        }

        void OperatingLengthWindow(WidgetIndex widgetIndex)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            uint8_t upperBound = Limits::kMaxWaitingTime;
            uint8_t lowerBound = 0;
            Formatter ft;
            ft.Add<int16_t>(lowerBound);
            ft.Add<int16_t>(upperBound);
            auto title = (widgetIndex == WIDX_MINIMUM_LENGTH) ? STR_MINIMUM_WAITING_TIME : STR_MAXIMUM_WAITING_TIME;
            auto currentValue = (widgetIndex == WIDX_MINIMUM_LENGTH) ? ride->minWaitingTime : ride->maxWaitingTime;
            char buffer[5]{};
            snprintf(buffer, std::size(buffer), "%u", currentValue);
            WindowTextInputRawOpen(this, widgetIndex, title, STR_ENTER_VALUE, ft, buffer, 4);
        }

        void OperatingTweakTextInput(const Ride& ride)
        {
            switch (ride.mode)
            {
                case RideMode::poweredLaunchPassthrough:
                case RideMode::poweredLaunch:
                case RideMode::upwardLaunch:
                case RideMode::poweredLaunchBlockSectioned:
                {
                    // Launch speed
                    const auto rideSetSettingAction = GameActions::RideSetSettingAction(
                        ride.id, GameActions::RideSetSetting::operation, ride.launchSpeed);
                    const auto result = GameActions::Query(&rideSetSettingAction, getGameState());
                    if (result.error == GameActions::Status::ok)
                    {
                        // Show text input
                        const bool limit = !getGameState().cheats.unlockOperatingLimits;
                        const auto& operation = ride.getRideTypeDescriptor().OperatingSettings;
                        const uint8_t minValue = limit ? operation.MinValue : 0;
                        const uint8_t maxValue = limit ? operation.MaxValue : Limits::kCheatsMaxOperatingLimit;

                        const auto& title = widgets[WIDX_MODE_TWEAK_LABEL].text;
                        Formatter ft;
                        ft.Add<int16_t>(minValue * 9 / 4);
                        ft.Add<int16_t>(maxValue * 9 / 4);

                        const auto text = formatSpeed(ride.launchSpeed * 9 / 4);
                        const auto maxLength = static_cast<int32_t>(formatSpeed(maxValue * 9 / 4).length());
                        WindowTextInputRawOpen(this, WIDX_MODE_TWEAK, title, STR_ENTER_VELOCITY, ft, text.c_str(), maxLength);
                    }
                    else
                    {
                        auto* windowManager = Ui::GetWindowManager();
                        windowManager->ShowError(result.getErrorTitle(), result.getErrorMessage());
                    }
                    break;
                }
                case RideMode::stationToStation:
                {
                    // Ride speed
                    const auto rideSetSettingAction = GameActions::RideSetSettingAction(
                        ride.id, GameActions::RideSetSetting::operation, ride.speed);
                    const auto result = GameActions::Query(&rideSetSettingAction, getGameState());
                    if (result.error == GameActions::Status::ok)
                    {
                        const bool limit = !getGameState().cheats.unlockOperatingLimits;
                        const auto& operation = ride.getRideTypeDescriptor().OperatingSettings;
                        const uint8_t minValue = limit ? operation.MinValue : 0;
                        const uint8_t maxValue = limit ? operation.MaxValue : Limits::kCheatsMaxOperatingLimit;

                        const auto& title = widgets[WIDX_MODE_TWEAK_LABEL].text;
                        Formatter ft;
                        ft.Add<int16_t>(minValue * 9 / 4);
                        ft.Add<int16_t>(maxValue * 9 / 4);

                        const auto text = formatSpeed(ride.speed * 9 / 4);
                        const auto maxLength = static_cast<int32_t>(formatSpeed(maxValue * 9 / 4).length());
                        WindowTextInputRawOpen(this, WIDX_MODE_TWEAK, title, STR_ENTER_VELOCITY, ft, text.c_str(), maxLength);
                    }
                    else
                    {
                        auto* windowManager = Ui::GetWindowManager();
                        windowManager->ShowError(result.getErrorTitle(), result.getErrorMessage());
                    }
                    break;
                }
                case RideMode::dodgems:
                {
                    // TODO: Make time entry editable.
                    break;
                }
                default:
                {
                    const auto& operatingSettings = ride.getRideTypeDescriptor().OperatingSettings;
                    const auto& gameState = getGameState();
                    int16_t maxValue = gameState.cheats.unlockOperatingLimits ? Limits::kCheatsMaxOperatingLimit
                                                                              : operatingSettings.MaxValue;
                    int16_t minValue = gameState.cheats.unlockOperatingLimits ? 0 : operatingSettings.MinValue;

                    const auto& title = widgets[WIDX_MODE_TWEAK_LABEL].text;
                    Formatter ft;
                    ft.Add<int16_t>(minValue * operatingSettings.OperatingSettingMultiplier);
                    ft.Add<int16_t>(maxValue * operatingSettings.OperatingSettingMultiplier);

                    uint16_t currentValue = static_cast<uint16_t>(ride.operationOption)
                        * operatingSettings.OperatingSettingMultiplier;
                    char buffer[6]{};
                    snprintf(buffer, std::size(buffer), "%u", currentValue);

                    WindowTextInputRawOpen(this, WIDX_MODE_TWEAK, title, STR_ENTER_VALUE, ft, buffer, 4);
                    break;
                }
            }
        }

        void OperatingLiftHillSpeedTextInput(const Ride& ride)
        {
            const auto rideSetSettingAction = GameActions::RideSetSettingAction(
                ride.id, GameActions::RideSetSetting::liftHillSpeed, ride.liftHillSpeed);
            const auto result = GameActions::Query(&rideSetSettingAction, getGameState());
            if (result.error == GameActions::Status::ok)
            {
                const bool limit = !getGameState().cheats.unlockOperatingLimits;
                const auto& liftData = ride.getRideTypeDescriptor().LiftData;
                const uint8_t minValue = limit ? liftData.minimum_speed : 0;
                const uint8_t maxValue = limit ? liftData.maximum_speed : Limits::kCheatsMaxOperatingLimit;

                const auto& title = widgets[WIDX_LIFT_HILL_SPEED_LABEL].text;
                Formatter ft;
                ft.Add<uint16_t>(minValue);
                ft.Add<uint16_t>(maxValue);

                const auto text = formatSpeed(ride.liftHillSpeed);
                const auto maxLength = static_cast<int32_t>(formatSpeed(maxValue).length());
                WindowTextInputRawOpen(this, WIDX_LIFT_HILL_SPEED, title, STR_ENTER_VELOCITY, ft, text.c_str(), maxLength);
            }
            else
            {
                auto* windowManager = Ui::GetWindowManager();
                windowManager->ShowError(result.getErrorTitle(), result.getErrorMessage());
            }
        }

        void OperatingNumberOfCircuitsTextInput(const Ride& ride)
        {
            const auto rideSetSettingAction = GameActions::RideSetSettingAction(
                ride.id, GameActions::RideSetSetting::numCircuits, ride.numCircuits);
            const auto result = GameActions::Query(&rideSetSettingAction, getGameState());
            if (result.error == GameActions::Status::ok)
            {
                const bool limit = !getGameState().cheats.unlockOperatingLimits;
                const uint8_t minValue = 1;
                const uint8_t maxValue = limit ? Limits::kMaxCircuitsPerRide : Limits::kCheatsMaxOperatingLimit;

                const auto& title = widgets[WIDX_OPERATE_NUMBER_OF_CIRCUITS_LABEL].text;
                Formatter ft;
                ft.Add<uint16_t>(minValue);
                ft.Add<uint16_t>(maxValue);

                const auto text = std::to_string(ride.numCircuits);
                const auto maxLength = static_cast<int32_t>(std::to_string(maxValue).length());
                WindowTextInputRawOpen(
                    this, WIDX_OPERATE_NUMBER_OF_CIRCUITS, title, STR_ENTER_VALUE, ft, text.c_str(), maxLength);
            }
            else
            {
                auto* windowManager = Ui::GetWindowManager();
                windowManager->ShowError(result.getErrorTitle(), result.getErrorMessage());
            }
        }

        void OperatingOnDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex)
        {
            if (dropdownIndex == -1)
                return;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            switch (widgetIndex)
            {
                case WIDX_MODE_DROPDOWN:
                {
                    RideMode rideMode = RideMode::nullMode;
                    RideModes availableModes = ride->getAvailableModes();
                    auto modeInDropdownIndex = -1;
                    for (RideMode rideModeIndex = RideMode::normal; rideModeIndex < RideMode::count; rideModeIndex++)
                    {
                        if (availableModes.has(rideModeIndex))
                        {
                            modeInDropdownIndex++;
                            if (modeInDropdownIndex == dropdownIndex)
                            {
                                rideMode = rideModeIndex;
                                break;
                            }
                        }
                    }
                    if (rideMode != RideMode::nullMode)
                        SetOperatingSetting(rideId, GameActions::RideSetSetting::mode, static_cast<uint8_t>(rideMode));
                    break;
                }
                case WIDX_LOAD_DROPDOWN:
                {
                    SetOperatingSetting(
                        rideId, GameActions::RideSetSetting::departure,
                        (ride->departFlags & ~RIDE_DEPART_WAIT_FOR_LOAD_MASK) | dropdownIndex);
                    break;
                }
                case WIDX_RIDE_TYPE_DROPDOWN:
                {
                    if (dropdownIndex != -1 && dropdownIndex < RIDE_TYPE_COUNT)
                    {
                        auto rideLabelId = std::clamp(dropdownIndex, 0, RIDE_TYPE_COUNT - 1);
                        auto rideType = _rideDropdownData[rideLabelId].RideTypeId;
                        if (rideType < RIDE_TYPE_COUNT)
                        {
                            auto rideSetSetting = GameActions::RideSetSettingAction(
                                rideId, GameActions::RideSetSetting::rideType, rideType);
                            rideSetSetting.SetCallback(
                                [](const GameActions::GameAction* ga, const GameActions::Result* result) {
                                    // Reset ghost track if ride construction window is open, prevents a crash
                                    // Will get set to the correct Alternative variable during set_default_next_piece.
                                    // TODO: Rework construction window to prevent the need for this.
                                    _currentTrackAlternative.clearAll();
                                    RideConstructionSetDefaultNextPiece();
                                });
                            GameActions::Execute(&rideSetSetting, getGameState());
                        }
                    }
                    break;
                }
            }
        }

        void OperatingUpdate()
        {
            currentFrame++;
            onPrepareDraw();
            invalidateWidget(WIDX_TAB_3);

            auto ride = GetRide(rideId);
            if (ride != nullptr && ride->windowInvalidateFlags.has(RideInvalidateFlag::operatingSettings))
            {
                ride->windowInvalidateFlags.unset(RideInvalidateFlag::operatingSettings);
                invalidate();
            }

            // Resize window if cheat state changed
            auto& gameState = getGameState();
            if (_lastAllowArbitraryRideTypeChanges != gameState.cheats.allowArbitraryRideTypeChanges)
            {
                _lastAllowArbitraryRideTypeChanges = gameState.cheats.allowArbitraryRideTypeChanges;
                invalidate();
                onResize();
                onPrepareDraw();
                invalidate();
            }
        }

        void OperatingOnTextInput(WidgetIndex widgetIndex, std::string_view text)
        {
            if (text.empty())
                return;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            if (widgetIndex == WIDX_MODE_TWEAK)
            {
                switch (ride->mode)
                {
                    case RideMode::poweredLaunchPassthrough:
                    case RideMode::poweredLaunch:
                    case RideMode::upwardLaunch:
                    case RideMode::poweredLaunchBlockSectioned:
                    case RideMode::stationToStation:
                    {
                        // Launch / ride speed
                        const bool limit = !getGameState().cheats.unlockOperatingLimits;
                        const auto& operation = ride->getRideTypeDescriptor().OperatingSettings;
                        const uint8_t minValue = limit ? operation.MinValue : 0;
                        const uint8_t maxValue = limit ? operation.MaxValue : Limits::kCheatsMaxOperatingLimit;

                        int32_t value = parseSpeed(text, 4 / 9.0, minValue, maxValue);
                        SetOperatingSetting(ride->id, GameActions::RideSetSetting::operation, value);
                        break;
                    }
                    case RideMode::dodgems:
                    {
                        // TODO: Make time entry editable.
                        break;
                    }
                    default:
                    {
                        const auto& operatingSettings = ride->getRideTypeDescriptor().OperatingSettings;
                        const auto& gameState = getGameState();
                        uint32_t maxValue = gameState.cheats.unlockOperatingLimits ? Limits::kCheatsMaxOperatingLimit
                                                                                   : operatingSettings.MaxValue;
                        uint32_t minValue = gameState.cheats.unlockOperatingLimits ? 0 : operatingSettings.MinValue;
                        auto multiplier = ride->getRideTypeDescriptor().OperatingSettings.OperatingSettingMultiplier;

                        try
                        {
                            uint32_t origSize = std::stol(std::string(text)) / multiplier;
                            uint8_t size = static_cast<uint8_t>(std::clamp(origSize, minValue, maxValue));
                            SetOperatingSetting(ride->id, GameActions::RideSetSetting::operation, size);
                        }
                        catch (const std::logic_error&)
                        {
                            // std::stol can throw std::out_of_range or std::invalid_argument
                        }
                        break;
                    }
                }
            }
            else if (widgetIndex == WIDX_LIFT_HILL_SPEED)
            {
                const bool limit = !getGameState().cheats.unlockOperatingLimits;
                const auto& liftData = ride->getRideTypeDescriptor().LiftData;
                const uint8_t minValue = limit ? liftData.minimum_speed : 0;
                const uint8_t maxValue = limit ? liftData.maximum_speed : Limits::kCheatsMaxOperatingLimit;

                int32_t value = parseSpeed(text, 1, minValue, maxValue);
                SetOperatingSetting(ride->id, GameActions::RideSetSetting::liftHillSpeed, value);
            }
            else if (widgetIndex == WIDX_OPERATE_NUMBER_OF_CIRCUITS)
            {
                const bool limit = !getGameState().cheats.unlockOperatingLimits;
                const uint8_t minValue = 1;
                const uint8_t maxValue = limit ? Limits::kMaxCircuitsPerRide : Limits::kCheatsMaxOperatingLimit;

                try
                {
                    int32_t value = std::stoi(std::string(text));
                    value = std::clamp<int32_t>(value, minValue, maxValue);

                    SetOperatingSetting(ride->id, GameActions::RideSetSetting::numCircuits, value);
                }
                catch (const std::logic_error&)
                {
                    // std::stoi can throw std::out_of_range or std::invalid_argument
                }
            }
            else if (widgetIndex == WIDX_MINIMUM_LENGTH || widgetIndex == WIDX_MAXIMUM_LENGTH)
            {
                try
                {
                    auto rideSetSetting = widgetIndex == WIDX_MINIMUM_LENGTH ? GameActions::RideSetSetting::minWaitingTime
                                                                             : GameActions::RideSetSetting::maxWaitingTime;

                    uint16_t upperBound = Limits::kMaxWaitingTime;
                    uint16_t lowerBound = 0;
                    uint16_t size = std::stol(std::string(text));
                    size = std::clamp(size, lowerBound, upperBound);
                    SetOperatingSetting(ride->id, rideSetSetting, size);
                }
                catch (const std::logic_error&)
                {
                    // std::stol can throw std::out_of_range or std::invalid_argument
                }
            }
        }

        uint16_t operatingOnPrepareDrawMode(uint16_t startY, const Ride* ride, const RideTypeDescriptor& rtd)
        {
            const auto initStartY = startY;

            widgets[WIDX_MODE_GROUP].setVisible();
            widgets[WIDX_MODE_GROUP].moveTo({ 3, startY });
            startY += 15;

            // Mode
            widgets[WIDX_MODE].text = kRideModeNames[EnumValue(ride->mode)];
            widgets[WIDX_MODE].moveTo({ 7, startY });
            widgets[WIDX_MODE_DROPDOWN].moveTo({ 297, startY + 1 });
            startY += 17;

            const bool poweredLaunch = ride->mode == RideMode::poweredLaunchBlockSectioned;
            if (ride->isBlockSectioned() && !poweredLaunch)
            {
                startY += 17;
            }

            // Sometimes, only one of the alternatives support lift hill pieces. Make sure to check both.
            const bool hasAlternativeType = rtd.flags.has(RtdFlag::hasInvertedVariant);
            const bool hasLiftHillControl = rtd.TrackPaintFunctions.Regular.SupportsTrackGroup(TrackGroup::liftHill)
                || (hasAlternativeType && rtd.InvertedTrackPaintFunctions.Regular.SupportsTrackGroup(TrackGroup::liftHill));

            widgets[WIDX_LIFT_HILL_SPEED_LABEL].setVisible(hasLiftHillControl);
            widgets[WIDX_LIFT_HILL_SPEED].setVisible(hasLiftHillControl);
            widgets[WIDX_LIFT_HILL_SPEED_INCREASE].setVisible(hasLiftHillControl);
            widgets[WIDX_LIFT_HILL_SPEED_DECREASE].setVisible(hasLiftHillControl);

            if (hasLiftHillControl)
            {
                _spinnerCaption1 = FormatStringID(STR_VELOCITY, static_cast<uint16_t>(ride->liftHillSpeed));
                widgets[WIDX_LIFT_HILL_SPEED].setString(_spinnerCaption1.c_str());

                widgets[WIDX_LIFT_HILL_SPEED_LABEL].moveTo({ 21, startY + 1 });
                resizeSpinner(WIDX_LIFT_HILL_SPEED, { 157, startY }, { 152, 14 });
                startY += 17;
            }

            // Number of circuits
            const bool canHaveMultipleCircuits = ride->canHaveMultipleCircuits();
            widgets[WIDX_OPERATE_NUMBER_OF_CIRCUITS_LABEL].setVisible(canHaveMultipleCircuits);
            widgets[WIDX_OPERATE_NUMBER_OF_CIRCUITS].setVisible(canHaveMultipleCircuits);
            widgets[WIDX_OPERATE_NUMBER_OF_CIRCUITS_INCREASE].setVisible(canHaveMultipleCircuits);
            widgets[WIDX_OPERATE_NUMBER_OF_CIRCUITS_DECREASE].setVisible(canHaveMultipleCircuits);

            if (canHaveMultipleCircuits)
            {
                _spinnerCaption2 = std::to_string(ride->numCircuits);
                widgets[WIDX_OPERATE_NUMBER_OF_CIRCUITS].setString(_spinnerCaption2.c_str());

                widgets[WIDX_OPERATE_NUMBER_OF_CIRCUITS_LABEL].moveTo({ 21, startY + 1 });
                resizeSpinner(WIDX_OPERATE_NUMBER_OF_CIRCUITS, { 157, startY }, { 152, 14 });
                startY += 17;
            }

            // Mode specific functionality
            auto multiplier = rtd.OperatingSettings.OperatingSettingMultiplier;
            uint16_t tweakValue = static_cast<uint16_t>(ride->operationOption) * multiplier;

            StringId format, caption, tooltip;
            switch (ride->mode)
            {
                case RideMode::poweredLaunchPassthrough:
                case RideMode::poweredLaunch:
                case RideMode::upwardLaunch:
                case RideMode::poweredLaunchBlockSectioned:
                    tweakValue = ((ride->launchSpeed * 9) / 4);
                    format = STR_VELOCITY;
                    caption = STR_LAUNCH_SPEED;
                    tooltip = STR_LAUNCH_SPEED_TIP;
                    break;
                case RideMode::stationToStation:
                    tweakValue = ((ride->speed * 9) / 4);
                    format = STR_VELOCITY;
                    caption = STR_SPEED;
                    tooltip = STR_SPEED_TIP;
                    break;
                case RideMode::race:
                    tweakValue = ride->numLaps;
                    format = STR_COMMA16;
                    caption = STR_NUMBER_OF_LAPS;
                    tooltip = STR_NUMBER_OF_LAPS_TIP;
                    break;
                case RideMode::dodgems:
                    format = STR_RIDE_TIME_ENTRY;
                    caption = STR_TIME_LIMIT;
                    tooltip = STR_TIME_LIMIT_TIP;
                    break;
                case RideMode::swing:
                    format = STR_COMMA16;
                    caption = STR_NUMBER_OF_SWINGS;
                    tooltip = STR_NUMBER_OF_SWINGS_TIP;
                    break;
                case RideMode::rotation:
                case RideMode::forwardRotation:
                case RideMode::backwardRotation:
                    format = STR_COMMA16;
                    caption = STR_NUMBER_OF_ROTATIONS;
                    tooltip = STR_NUMBER_OF_ROTATIONS_TIP;
                    break;
                case RideMode::shopStall:
                    format = kStringIdEmpty;
                    caption = kStringIdEmpty;
                    tooltip = kStringIdEmpty;
                    break;
                default:
                    format = STR_COMMA16;
                    caption = STR_MAX_PEOPLE_ON_RIDE;
                    tooltip = STR_MAX_PEOPLE_ON_RIDE_TIP;
                    if (!rtd.flags.has(RtdFlag::noVehicles))
                        format = kStringIdEmpty;
                    break;
            }

            const bool hasTweakSetting = format != kStringIdEmpty;
            widgets[WIDX_MODE_TWEAK_LABEL].setVisible(hasTweakSetting);
            widgets[WIDX_MODE_TWEAK].setVisible(hasTweakSetting);
            widgets[WIDX_MODE_TWEAK_INCREASE].setVisible(hasTweakSetting);
            widgets[WIDX_MODE_TWEAK_DECREASE].setVisible(hasTweakSetting);

            if (hasTweakSetting)
            {
                widgets[WIDX_MODE_TWEAK_LABEL].text = caption;
                widgets[WIDX_MODE_TWEAK_LABEL].tooltip = tooltip;
                widgets[WIDX_MODE_TWEAK_LABEL].moveTo({ 21, startY + 1 });

                _spinnerCaption0 = FormatStringID(format, tweakValue);
                widgets[WIDX_MODE_TWEAK].setString(_spinnerCaption0.c_str());
                resizeSpinner(WIDX_MODE_TWEAK, { 157, startY }, { 152, 14 });
                startY += 17;
            }

            if (ride->isBlockSectioned() && poweredLaunch)
            {
                startY += 17;
            }

            if (startY != initStartY + 15)
            {
                widgets[WIDX_MODE_GROUP].bottom = startY + 2;
                return startY + 7;
            }
            else
            {
                widgets[WIDX_MODE_GROUP].setHidden();
                return initStartY;
            }
        }

        uint16_t operatingOnPrepareDrawLoad(uint16_t startY, const Ride* ride, const RideTypeDescriptor& rtd)
        {
            const auto initStartY = startY;

            widgets[WIDX_LOAD_GROUP].setVisible();
            widgets[WIDX_LOAD_GROUP].moveTo({ 3, startY });
            startY += 15;

            const bool hasLoadOptions = rtd.flags.has(RtdFlag::hasLoadOptions);
            widgets[WIDX_LOAD_CHECKBOX].setVisible(hasLoadOptions);
            widgets[WIDX_LOAD].setVisible(hasLoadOptions);
            widgets[WIDX_LOAD_DROPDOWN].setVisible(hasLoadOptions);

            // Waiting
            if (hasLoadOptions)
            {
                widgets[WIDX_LOAD].text = VehicleLoadNames[(ride->departFlags & RIDE_DEPART_WAIT_FOR_LOAD_MASK)];

                setWidgetPressed(WIDX_LOAD_CHECKBOX, (ride->departFlags & RIDE_DEPART_WAIT_FOR_LOAD) != 0);

                widgets[WIDX_LOAD_CHECKBOX].moveTo({ 7, startY + 1 });
                resizeDropdown(WIDX_LOAD, { 87, startY }, { 222, 14 });
                startY += 17;
            }

            // Leave if another vehicle arrives at station
            if (rtd.flags.has(RtdFlag::hasLeaveWhenAnotherVehicleArrivesAtStation) && ride->numTrains > 1
                && !ride->isBlockSectioned())
            {
                widgets[WIDX_LEAVE_WHEN_ANOTHER_ARRIVES_CHECKBOX].setVisible();
                widgets[WIDX_LEAVE_WHEN_ANOTHER_ARRIVES_CHECKBOX].tooltip = STR_LEAVE_IF_ANOTHER_VEHICLE_ARRIVES_TIP;
                widgets[WIDX_LEAVE_WHEN_ANOTHER_ARRIVES_CHECKBOX].text = rtd.NameConvention.vehicle == RideComponentType::boat
                    ? STR_LEAVE_IF_ANOTHER_BOAT_ARRIVES
                    : STR_LEAVE_IF_ANOTHER_TRAIN_ARRIVES;

                setWidgetPressed(
                    WIDX_LEAVE_WHEN_ANOTHER_ARRIVES_CHECKBOX,
                    (ride->departFlags & RIDE_DEPART_LEAVE_WHEN_ANOTHER_ARRIVES) != 0);

                widgets[WIDX_LEAVE_WHEN_ANOTHER_ARRIVES_CHECKBOX].moveTo({ 7, startY });
                startY += 17;
            }
            else
            {
                widgets[WIDX_LEAVE_WHEN_ANOTHER_ARRIVES_CHECKBOX].setHidden();
            }

            // Min/max waiting length
            widgets[WIDX_MINIMUM_LENGTH_CHECKBOX].setVisible(hasLoadOptions);
            widgets[WIDX_MINIMUM_LENGTH].setVisible(hasLoadOptions);
            widgets[WIDX_MINIMUM_LENGTH_INCREASE].setVisible(hasLoadOptions);
            widgets[WIDX_MINIMUM_LENGTH_DECREASE].setVisible(hasLoadOptions);

            widgets[WIDX_MAXIMUM_LENGTH_CHECKBOX].setVisible(hasLoadOptions);
            widgets[WIDX_MAXIMUM_LENGTH].setVisible(hasLoadOptions);
            widgets[WIDX_MAXIMUM_LENGTH_INCREASE].setVisible(hasLoadOptions);
            widgets[WIDX_MAXIMUM_LENGTH_DECREASE].setVisible(hasLoadOptions);

            if (hasLoadOptions)
            {
                _spinnerCaption3 = FormatStringID(STR_FORMAT_SECONDS, static_cast<uint16_t>(ride->minWaitingTime));
                widgets[WIDX_MINIMUM_LENGTH].setString(_spinnerCaption3.c_str());
                _spinnerCaption4 = FormatStringID(STR_FORMAT_SECONDS, static_cast<uint16_t>(ride->maxWaitingTime));
                widgets[WIDX_MAXIMUM_LENGTH].setString(_spinnerCaption4.c_str());

                setWidgetPressed(WIDX_MINIMUM_LENGTH_CHECKBOX, (ride->departFlags & RIDE_DEPART_WAIT_FOR_MINIMUM_LENGTH) != 0);
                setWidgetPressed(WIDX_MAXIMUM_LENGTH_CHECKBOX, (ride->departFlags & RIDE_DEPART_WAIT_FOR_MAXIMUM_LENGTH) != 0);

                widgets[WIDX_MINIMUM_LENGTH_CHECKBOX].moveTo({ 7, startY + 1 });
                resizeSpinner(WIDX_MINIMUM_LENGTH, { 157, startY }, { 152, 14 });
                startY += 17;

                widgets[WIDX_MAXIMUM_LENGTH_CHECKBOX].moveTo({ 7, startY + 1 });
                resizeSpinner(WIDX_MAXIMUM_LENGTH, { 157, startY }, { 152, 14 });
                startY += 17;
            }

            // Synchronise with adjacent stations
            if (rtd.flags.has(RtdFlag::canSynchroniseWithAdjacentStations))
            {
                widgets[WIDX_SYNCHRONISE_WITH_ADJACENT_STATIONS_CHECKBOX].setVisible();
                widgets[WIDX_SYNCHRONISE_WITH_ADJACENT_STATIONS_CHECKBOX].text = STR_SYNCHRONISE_WITH_ADJACENT_STATIONS;
                widgets[WIDX_SYNCHRONISE_WITH_ADJACENT_STATIONS_CHECKBOX].tooltip = STR_SYNCHRONISE_WITH_ADJACENT_STATIONS_TIP;

                setWidgetPressed(
                    WIDX_SYNCHRONISE_WITH_ADJACENT_STATIONS_CHECKBOX,
                    (ride->departFlags & RIDE_DEPART_SYNCHRONISE_WITH_ADJACENT_STATIONS) != 0);

                widgets[WIDX_SYNCHRONISE_WITH_ADJACENT_STATIONS_CHECKBOX].moveTo({ 7, startY + 1 });
                startY += 17;
            }
            else
            {
                widgets[WIDX_SYNCHRONISE_WITH_ADJACENT_STATIONS_CHECKBOX].setHidden();
            }

            if (startY != initStartY + 15)
            {
                widgets[WIDX_LOAD_GROUP].bottom = startY + 2;
                return startY + 7;
            }
            else
            {
                widgets[WIDX_LOAD_GROUP].setHidden();
                return initStartY;
            }
        }

        int32_t operatingOnPrepareDrawRideType(int32_t startY, const Ride* ride)
        {
            const bool showRideTypeCheat = getGameState().cheats.allowArbitraryRideTypeChanges;
            widgets[WIDX_RIDE_TYPE_GROUP].setVisible(showRideTypeCheat);
            widgets[WIDX_RIDE_TYPE].setVisible(showRideTypeCheat);
            widgets[WIDX_RIDE_TYPE_DROPDOWN].setVisible(showRideTypeCheat);

            if (!showRideTypeCheat)
                return startY;

            widgets[WIDX_RIDE_TYPE].text = ride->getRideTypeDescriptor().Naming.Name;

            // clang-format off
            widgets[WIDX_RIDE_TYPE_GROUP].moveTo   ({  3, startY + 0});
            widgets[WIDX_RIDE_TYPE].moveTo         ({  7, startY + 15 + 0});
            widgets[WIDX_RIDE_TYPE_DROPDOWN].moveTo({297, startY + 15 + 1});
            // clang-format on

            return startY + 40;
        }

        void OperatingOnPrepareDraw()
        {
            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto& rtd = ride->getRideTypeDescriptor();

            auto startY = 49 + getTitleBarDiffNormal();
            startY = operatingOnPrepareDrawRideType(startY, ride);
            startY = operatingOnPrepareDrawMode(startY, ride, rtd);
            startY = operatingOnPrepareDrawLoad(startY, ride, rtd);

            _operatingPanelHeight = startY;
            if (_operatingPanelHeight != height)
                onResize();
        }

        void OperatingOnDraw(RenderTarget& rt)
        {
            drawWidgets(rt);
            drawTabImages(rt);

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            // Number of block sections
            if (ride->isBlockSectioned())
            {
                auto ft = Formatter();
                ft.Add<uint16_t>(ride->numBlockBrakes + ride->numStations);

                bool poweredLaunch = ride->mode == RideMode::poweredLaunchBlockSectioned;
                auto& refWidget = widgets[poweredLaunch ? WIDX_MODE_TWEAK : WIDX_MODE];
                auto& labelWidget = widgets[WIDX_MODE_TWEAK_LABEL];
                drawText(
                    rt, windowPos + ScreenCoordsXY{ labelWidget.left + 1, refWidget.bottom + 6 }, STR_BLOCK_SECTIONS, ft,
                    { Drawing::Colour::black });
            }
        }

#pragma endregion

#pragma region Maintenance

        void LocateMechanic()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            // First check if there is a mechanic assigned
            Peep* mechanic = RideGetAssignedMechanic(*ride);

            // Otherwise find the closest mechanic
            if (mechanic == nullptr)
                mechanic = RideFindClosestMechanic(*ride, 1);

            if (mechanic == nullptr)
                ContextShowError(STR_UNABLE_TO_LOCATE_MECHANIC, kStringIdNone, {});
            else
            {
                auto intent = Intent(WindowClass::peep);
                intent.PutExtra(INTENT_EXTRA_PEEP, mechanic);
                ContextOpenIntent(&intent);
            }
        }

        void MaintenanceOnMouseUp(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
                case WIDX_LOCATE_MECHANIC:
                    LocateMechanic();
                    break;
                case WIDX_REFURBISH_RIDE:
                    ContextOpenDetailWindow(WindowDetail::refurbishRide, number);
                    break;
            }
        }

        void MaintenanceResize()
        {
            auto bottom = widgets[WIDX_LOCATE_MECHANIC].bottom + 6 - getTitleBarDiffNormal();
            WindowSetResize(*this, { kMinimumWindowWidth, bottom }, { kMinimumWindowWidth, bottom });
        }

        void MaintenanceOnMouseDown(WidgetIndex widgetIndex)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return;

            Widget* dropdownWidget = &widgets[widgetIndex];
            int32_t j, numItems;

            switch (widgetIndex)
            {
                case WIDX_INSPECTION_INTERVAL_DROPDOWN:
                    dropdownWidget--;
                    for (int32_t i = 0; i < 7; i++)
                    {
                        gDropdown.items[i] = Dropdown::MenuLabel(kRideInspectionIntervalNames[i]);
                    }
                    WindowDropdownShowTextCustomWidth(
                        { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(),
                        colours[1], 0, {}, 7, widgets[widgetIndex].right - dropdownWidget->left);

                    gDropdown.items[EnumValue(ride->inspectionInterval)].setChecked(true);
                    break;

                case WIDX_FORCE_BREAKDOWN:
                    numItems = 1;
                    for (j = 0; j < RCT2::ObjectLimits::kMaxRideTypesPerRideEntry; j++)
                    {
                        if (rideEntry->ride_type[j] != kRideTypeNull)
                            break;
                    }
                    gDropdown.items[0] = Dropdown::MenuLabel(STR_DEBUG_FIX_RIDE);
                    for (auto i : kAllBreakdownTypes)
                    {
                        assert(j < static_cast<int32_t>(std::size(rideEntry->ride_type)));
                        if (GetRideTypeDescriptor(rideEntry->ride_type[j]).availableBreakdowns.has(i))
                        {
                            if (i == Breakdown::brakesFailure && ride->isBlockSectioned())
                            {
                                if (ride->numTrains != 1)
                                    continue;
                            }
                            gDropdown.items[numItems] = Dropdown::MenuLabel(RideBreakdownReasonNames[EnumValue(i)]);
                            numItems++;
                        }
                    }
                    if (numItems == 1)
                    {
                        ContextShowError(STR_DEBUG_NO_BREAKDOWNS_AVAILABLE, kStringIdNone, {});
                    }
                    else
                    {
                        WindowDropdownShowText(
                            { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(),
                            colours[1], {}, numItems);

                        numItems = 1;
                        auto breakdownReason = ride->breakdownReasonPending;
                        if (breakdownReason != Breakdown::none && ride->flags.has(RideFlag::breakdownPending))
                        {
                            for (auto i : kAllBreakdownTypes)
                            {
                                if (GetRideTypeDescriptor(rideEntry->ride_type[j]).availableBreakdowns.has(i))
                                {
                                    if (i == Breakdown::brakesFailure && ride->isBlockSectioned())
                                    {
                                        if (ride->numTrains != 1)
                                            continue;
                                    }
                                    if (i == breakdownReason)
                                    {
                                        gDropdown.items[numItems].setChecked(true);
                                        break;
                                    }
                                    gDropdown.items[numItems] = Dropdown::MenuLabel(RideBreakdownReasonNames[EnumValue(i)]);
                                    numItems++;
                                }
                            }
                        }

                        if (!ride->flags.has(RideFlag::breakdownPending))
                        {
                            gDropdown.items[0].setDisabled(true);
                        }
                    }
                    break;
            }
        }

        void MaintenanceOnDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex)
        {
            if (dropdownIndex == -1)
                return;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return;

            switch (widgetIndex)
            {
                case WIDX_INSPECTION_INTERVAL_DROPDOWN:
                    SetOperatingSetting(rideId, GameActions::RideSetSetting::inspectionInterval, dropdownIndex);
                    break;

                case WIDX_FORCE_BREAKDOWN:
                    if (dropdownIndex == 0)
                    {
                        Vehicle* vehicle;
                        switch (ride->breakdownReasonPending)
                        {
                            case Breakdown::safetyCutOut:
                                if (!ride->flags.has(RideFlag::onTrack))
                                    break;
                                for (int32_t i = 0; i < ride->numTrains; ++i)
                                {
                                    for (vehicle = getGameState().entities.getEntity<Vehicle>(ride->vehicles[i]);
                                         vehicle != nullptr;
                                         vehicle = getGameState().entities.getEntity<Vehicle>(vehicle->next_vehicle_on_train))
                                    {
                                        vehicle->flags.unset(
                                            VehicleFlag::carIsBroken, VehicleFlag::stoppedBySafetyCutout,
                                            VehicleFlag::trainIsBroken);
                                    }
                                }
                                break;
                            case Breakdown::restraintsStuckClosed:
                            case Breakdown::restraintsStuckOpen:
                            case Breakdown::doorsStuckClosed:
                            case Breakdown::doorsStuckOpen:
                                vehicle = getGameState().entities.getEntity<Vehicle>(ride->vehicles[ride->brokenTrain]);
                                if (vehicle != nullptr)
                                {
                                    vehicle->flags.unset(VehicleFlag::carIsBroken);
                                }
                                break;
                            case Breakdown::vehicleMalfunction:
                                vehicle = getGameState().entities.getEntity<Vehicle>(ride->vehicles[ride->brokenTrain]);
                                if (vehicle != nullptr)
                                {
                                    vehicle->flags.unset(VehicleFlag::trainIsBroken);
                                }
                                break;
                            default:
                                break;
                        }
                        ride->flags.unset(RideFlag::breakdownPending, RideFlag::brokenDown);

                        auto* windowMgr = GetWindowManager();
                        windowMgr->InvalidateByNumber(WindowClass::ride, number);
                        break;
                    }
                    if (ride->flags.hasAny(RideFlag::breakdownPending, RideFlag::brokenDown, RideFlag::crashed))
                    {
                        ContextShowError(STR_DEBUG_CANT_FORCE_BREAKDOWN, STR_DEBUG_RIDE_ALREADY_BROKEN, {});
                    }
                    else if (ride->status == RideStatus::closed)
                    {
                        ContextShowError(STR_DEBUG_CANT_FORCE_BREAKDOWN, STR_DEBUG_RIDE_IS_CLOSED, {});
                    }
                    else
                    {
                        int32_t j;
                        for (j = 0; j < RCT2::ObjectLimits::kMaxRideTypesPerRideEntry; j++)
                        {
                            if (rideEntry->ride_type[j] != kRideTypeNull)
                                break;
                        }
                        auto breakdown = Breakdown::none;
                        int32_t numItems = 1;
                        for (auto i : kAllBreakdownTypes)
                        {
                            breakdown = i;
                            assert(j < static_cast<int32_t>(std::size(rideEntry->ride_type)));
                            if (GetRideTypeDescriptor(rideEntry->ride_type[j]).availableBreakdowns.has(i))
                            {
                                if (i == Breakdown::brakesFailure && ride->isBlockSectioned())
                                {
                                    if (ride->numTrains != 1)
                                        continue;
                                }
                                if (numItems == dropdownIndex)
                                    break;
                                numItems++;
                            }
                        }
                        RidePrepareBreakdown(*ride, breakdown);
                    }
                    break;
            }
        }

        void MaintenanceUpdate()
        {
            currentFrame++;
            onPrepareDraw();
            invalidateWidget(WIDX_TAB_4);

            auto ride = GetRide(rideId);
            if (ride != nullptr && ride->windowInvalidateFlags.has(RideInvalidateFlag::maintenance))
            {
                ride->windowInvalidateFlags.unset(RideInvalidateFlag::maintenance);
                invalidate();
            }
        }

        void MaintenanceOnPrepareDraw()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            widgets[WIDX_INSPECTION_INTERVAL].text = kRideInspectionIntervalNames[EnumValue(ride->inspectionInterval)];

            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);

            if (Config::Get().general.debuggingTools && Network::GetMode() == Network::Mode::none)
            {
                widgets[WIDX_FORCE_BREAKDOWN].setVisible();
            }
            else
            {
                widgets[WIDX_FORCE_BREAKDOWN].setHidden();
            }

            if (ride->getRideTypeDescriptor().availableBreakdowns.isEmpty() || !ride->flags.has(RideFlag::everBeenOpened))
            {
                setWidgetDisabled(WIDX_REFURBISH_RIDE, true);
                widgets[WIDX_REFURBISH_RIDE].tooltip = STR_CANT_REFURBISH_NOT_NEEDED;
            }
            else
            {
                setWidgetDisabled(WIDX_REFURBISH_RIDE, false);
                widgets[WIDX_REFURBISH_RIDE].tooltip = STR_REFURBISH_RIDE_TIP;
            }
        }

        void MaintenanceOnDraw(RenderTarget& rt)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            uint16_t reliability = ride->reliabilityPercentage;
            widgetProgressBarSetNewPercentage(widgets[WIDX_RELIABILITY_BAR], reliability);

            uint16_t downTime = ride->downtime;
            widgetProgressBarSetNewPercentage(widgets[WIDX_DOWN_TIME_BAR], downTime);

            drawWidgets(rt);
            drawTabImages(rt);

            // Locate mechanic button image
            Widget* widget = &widgets[WIDX_LOCATE_MECHANIC];
            auto screenCoords = windowPos + ScreenCoordsXY{ widget->left, widget->top };
            auto image = ImageId(SPR_MECHANIC, Drawing::Colour::black, getGameState().park.staffMechanicColour);
            GfxDrawSprite(rt, image, screenCoords);

            // Inspection label
            widget = &widgets[WIDX_INSPECTION_INTERVAL];
            screenCoords = windowPos + ScreenCoordsXY{ 4, widget->top + 1 };
            drawText(rt, screenCoords, STR_INSPECTION);

            // Reliability
            widget = &widgets[WIDX_RELIABILITY_BAR];
            screenCoords = windowPos + ScreenCoordsXY{ 4, widget->top + 1 };
            auto ft = Formatter();
            ft.Add<uint16_t>(reliability);
            drawText(rt, screenCoords, STR_RELIABILITY_LABEL_1757, ft);

            // Down time
            widget = &widgets[WIDX_DOWN_TIME_BAR];
            screenCoords = windowPos + ScreenCoordsXY{ 4, widget->top + 1 };
            ft = Formatter();
            ft.Add<uint16_t>(downTime);
            drawText(rt, screenCoords, STR_DOWN_TIME_LABEL_1889, ft);
            screenCoords.y += 30;

            // Last inspection
            StringId stringId;
            if (ride->lastInspection <= 1)
                stringId = STR_TIME_SINCE_LAST_INSPECTION_MINUTE;
            else if (ride->lastInspection <= 240)
                stringId = STR_TIME_SINCE_LAST_INSPECTION_MINUTES;
            else
                stringId = STR_TIME_SINCE_LAST_INSPECTION_MORE_THAN_4_HOURS;

            ft = Formatter();
            ft.Add<uint16_t>(ride->lastInspection);
            drawText(rt, screenCoords, stringId, ft);
            screenCoords.y += 15;

            // Last / current breakdown
            if (ride->breakdownReason == Breakdown::none)
                return;

            stringId = ride->flags.has(RideFlag::brokenDown) ? STR_CURRENT_BREAKDOWN : STR_LAST_BREAKDOWN;
            ft = Formatter();
            ft.Add<StringId>(RideBreakdownReasonNames[EnumValue(ride->breakdownReason)]);
            drawText(rt, screenCoords, stringId, ft);
            screenCoords.y += 15;

            // Mechanic status
            if (ride->flags.has(RideFlag::brokenDown))
            {
                switch (ride->mechanicStatus)
                {
                    case MechanicStatus::calling:
                    {
                        stringId = STR_NO_MECHANICS_ARE_HIRED_MESSAGE;

                        for (auto peep : EntityList<Staff>())
                        {
                            if (peep->isMechanic())
                            {
                                stringId = STR_CALLING_MECHANIC;
                                break;
                            }
                        }
                        break;
                    }
                    case MechanicStatus::heading:
                        stringId = STR_MECHANIC_IS_HEADING_FOR_THE_RIDE;
                        break;
                    case MechanicStatus::fixing:
                    case MechanicStatus::hasFixedStationBrakes:
                        stringId = STR_MECHANIC_IS_FIXING_THE_RIDE;
                        break;
                    default:
                        stringId = kStringIdEmpty;
                        break;
                }

                if (stringId != kStringIdEmpty)
                {
                    if (stringId == STR_CALLING_MECHANIC || stringId == STR_NO_MECHANICS_ARE_HIRED_MESSAGE)
                    {
                        drawTextWrapped(rt, screenCoords, 280, stringId, { TextAlignment::left });
                    }
                    else
                    {
                        auto staff = getGameState().entities.getEntity<Staff>(ride->mechanic);
                        if (staff != nullptr && staff->isMechanic())
                        {
                            ft = Formatter();
                            staff->formatNameTo(ft);
                            drawTextWrapped(rt, screenCoords, 280, stringId, ft, { TextAlignment::left });
                        }
                    }
                }
            }
        }

#pragma endregion

#pragma region Colour

        int32_t HasTrackColour(const Ride& ride, int32_t trackColour)
        {
            // Get station flags (shops don't have them)
            StationObjectFlags stationObjFlags{};
            if (!ride.getRideTypeDescriptor().flags.has(RtdFlag::isShopOrFacility))
            {
                auto stationObj = ride.getStationObject();
                if (stationObj != nullptr)
                {
                    stationObjFlags = stationObj->Flags;
                }
            }

            if (stationObjFlags.isEmpty() && ride.getRideEntry()->flags.has(RideEntryFlag::disableColourTab))
                return 0;

            switch (trackColour)
            {
                case 0:
                    return stationObjFlags.has(StationObjectFlag::hasPrimaryColour)
                        || ride.getRideTypeDescriptor().flags.has(RtdFlag::hasTrackColourMain);
                case 1:
                    return stationObjFlags.has(StationObjectFlag::hasSecondaryColour)
                        || ride.getRideTypeDescriptor().flags.has(RtdFlag::hasTrackColourAdditional);
                case 2:
                    return ride.getRideTypeDescriptor().flags.has(RtdFlag::hasTrackColourSupports);
                default:
                    return 0;
            }
        }

        void SetTrackColourScheme(const ScreenCoordsXY& screenPos)
        {
            auto newColourScheme = static_cast<uint8_t>(_rideColour);
            auto info = GetMapCoordinatesFromPos(screenPos, ViewportInteractionItem::ride);

            if (info.interactionType != ViewportInteractionItem::ride)
                return;
            if (info.Element->getType() != TileElementType::track)
                return;
            if (info.Element->asTrack()->getRideIndex() != rideId)
                return;
            if (info.Element->asTrack()->getColourScheme() == newColourScheme)
                return;

            auto z = info.Element->getBaseZ();
            auto direction = info.Element->getDirection();
            auto gameAction = GameActions::RideSetColourSchemeAction(
                CoordsXYZD{ info.Loc, z, direction }, info.Element->asTrack()->getTrackType(), newColourScheme);
            GameActions::Execute(&gameAction, getGameState());
        }

        void ColourClose()
        {
            if (isToolActive(classification, number))
                ToolCancel();
        }

        void ColourOnMouseUp(WidgetIndex widgetIndex)
        {
            auto& gameState = getGameState();
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
                case WIDX_PAINT_INDIVIDUAL_AREA:
                    ToolSet(*this, WIDX_PAINT_INDIVIDUAL_AREA, Tool::paintDown);
                    break;
                case WIDX_SELL_ITEM_RANDOM_COLOUR_CHECKBOX:
                {
                    auto ride = GetRide(rideId);
                    if (ride != nullptr)
                    {
                        const bool currentlyEnabled = ride->flags.has(RideFlag::randomShopColours);
                        auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                            rideId, GameActions::RideSetAppearanceType::sellingItemColourIsRandom, currentlyEnabled ? 0 : 1, 0);
                        GameActions::Execute(&rideSetAppearanceAction, gameState);
                    }
                    break;
                }
                case WIDX_RANDOMISE_VEHICLE_COLOURS:
                {
                    auto ride = GetRide(rideId);
                    if (ride == nullptr)
                        return;

                    auto rideEntry = ride->getRideEntry();
                    if (rideEntry == nullptr)
                        return;

                    bool allowChangingBodyColour = false;
                    bool allowChangingTrimColour = false;
                    bool allowChangingTertiaryColour = false;
                    for (int32_t i = 0; i < ride->numCarsPerTrain; i++)
                    {
                        uint8_t vehicleTypeIndex = RideEntryGetVehicleAtPosition(ride->subtype, ride->numCarsPerTrain, i);

                        if (rideEntry->Cars[vehicleTypeIndex].flags.has(CarEntryFlag::enableBodyColour))
                            allowChangingBodyColour = true;

                        if (rideEntry->Cars[vehicleTypeIndex].flags.has(CarEntryFlag::enableTrimColour))
                            allowChangingTrimColour = true;

                        if (rideEntry->Cars[vehicleTypeIndex].flags.has(CarEntryFlag::enableTertiaryColour))
                            allowChangingTertiaryColour = true;
                    }

                    int32_t numItems = ride->numTrains;
                    if (ride->vehicleColourSettings != VehicleColourSettings::perTrain)
                        numItems = ride->numCarsPerTrain;

                    for (auto i = 0; i < numItems; i++)
                    {
                        if (allowChangingBodyColour)
                        {
                            auto colour = getRandomColour();
                            auto vehicleSetBodyColourAction = GameActions::RideSetAppearanceAction(
                                rideId, GameActions::RideSetAppearanceType::vehicleColourBody, EnumValue(colour), i);
                            GameActions::Execute(&vehicleSetBodyColourAction, gameState);
                        }

                        if (allowChangingTrimColour)
                        {
                            auto colour = getRandomColour();
                            auto vehicleSetTrimColourAction = GameActions::RideSetAppearanceAction(
                                rideId, GameActions::RideSetAppearanceType::vehicleColourTrim, EnumValue(colour), i);
                            GameActions::Execute(&vehicleSetTrimColourAction, gameState);
                        }

                        if (allowChangingTertiaryColour)
                        {
                            auto colour = getRandomColour();
                            auto vehicleSetTertiaryColourAction = GameActions::RideSetAppearanceAction(
                                rideId, GameActions::RideSetAppearanceType::vehicleColourTertiary, EnumValue(colour), i);
                            GameActions::Execute(&vehicleSetTertiaryColourAction, gameState);
                        }
                    }
                    break;
                }
            }
        }

        void ColourResize()
        {
            auto bottom = _colourPanelHeight - getTitleBarDiffNormal();
            WindowSetResize(*this, { kMinimumWindowWidth, bottom }, { kMinimumWindowWidth, bottom });
        }

        void ShowVisibilityDropdown(const Widget& widget)
        {
            gDropdown.items[0] = Dropdown::PlainMenuLabel(STR_MAKE_INVISIBLE);
            gDropdown.items[1] = Dropdown::PlainMenuLabel(STR_MAKE_VISIBLE);

            WindowDropdownShowText({ windowPos.x + widget.left, windowPos.y + widget.top }, widget.height(), colours[1], {}, 2);
        }

        void ColourOnMouseDown(WidgetIndex widgetIndex)
        {
            VehicleColour vehicleColour;
            int32_t numItems;
            StringId stringId;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return;

            auto colourSchemeIndex = _rideColour;
            auto dropdownWidget = &widgets[widgetIndex] - 1;

            switch (widgetIndex)
            {
                case WIDX_TRACK_COLOUR_SCHEME_DROPDOWN:
                {
                    for (size_t i = 0; i < std::size(ColourSchemeNames); i++)
                    {
                        gDropdown.items[i] = Dropdown::MenuLabel(ColourSchemeNames[i]);
                    }

                    WindowDropdownShowTextCustomWidth(
                        { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(),
                        colours[1], 0, {}, 4, widgets[widgetIndex].right - dropdownWidget->left);

                    gDropdown.items[colourSchemeIndex].setChecked(true);
                    break;
                }
                case WIDX_TRACK_MAIN_COLOUR:
                    WindowDropdownShowColour(
                        this, &widgets[widgetIndex], colours[1], ride->trackColours[colourSchemeIndex].main);
                    break;
                case WIDX_TRACK_ADDITIONAL_COLOUR:
                    WindowDropdownShowColour(
                        this, &widgets[widgetIndex], colours[1], ride->trackColours[colourSchemeIndex].additional);
                    break;
                case WIDX_TRACK_SUPPORT_COLOUR:
                    WindowDropdownShowColour(
                        this, &widgets[widgetIndex], colours[1], ride->trackColours[colourSchemeIndex].supports);
                    break;
                case WIDX_MAZE_STYLE_DROPDOWN:
                {
                    for (auto i = 0; i < 4; i++)
                    {
                        gDropdown.items[i] = Dropdown::MenuLabel(MazeOptions[i].text);
                    }

                    WindowDropdownShowTextCustomWidth(
                        { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(),
                        colours[1], 0, {}, 4, widgets[widgetIndex].right - dropdownWidget->left);

                    gDropdown.items[EnumValue(ride->trackColours[colourSchemeIndex].supports)].setChecked(true);
                    break;
                }
                case WIDX_ENTRANCE_STYLE_DROPDOWN:
                    ShowEntranceStyleDropdown();
                    break;
                case WIDX_VEHICLE_COLOUR_SCHEME_DROPDOWN:
                {
                    // Train, boat, ...
                    auto vehicleTypeName = GetRideComponentName(ride->getRideTypeDescriptor().NameConvention.vehicle).singular;

                    auto numDropdownItems = 2;
                    gDropdown.items[0] = Dropdown::MenuLabel(STR_ALL_VEHICLES_IN_SAME_COLOURS);
                    Formatter ft;
                    ft.Add<StringId>(vehicleTypeName);
                    gDropdown.items[1] = Dropdown::MenuLabel(STR_DIFFERENT_COLOURS_PER, ft);

                    if (getNumVisibleCars() > 1)
                    {
                        numDropdownItems++;
                        gDropdown.items[2] = Dropdown::MenuLabel(STR_DIFFERENT_COLOURS_PER_VEHICLE);
                    }

                    WindowDropdownShowTextCustomWidth(
                        { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(),
                        colours[1], 0, {}, numDropdownItems, widgets[widgetIndex].right - dropdownWidget->left);

                    gDropdown.items[EnumValue(ride->vehicleColourSettings)].setChecked(true);
                    break;
                }
                case WIDX_VEHICLE_COLOUR_INDEX_DROPDOWN:
                {
                    numItems = ride->numTrains;
                    if (ride->vehicleColourSettings != VehicleColourSettings::perTrain)
                        numItems = ride->numCarsPerTrain;

                    auto listingTrains = ride->vehicleColourSettings == VehicleColourSettings::perTrain;
                    stringId = listingTrains ? STR_RIDE_COLOUR_TRAIN_OPTION : STR_RIDE_COLOUR_VEHICLE_OPTION;
                    auto dropdownIndex = 0;
                    for (auto i = 0; i < std::min(numItems, Dropdown::kItemsMaxSize); i++)
                    {
                        if (ride->vehicleColourSettings == VehicleColourSettings::perCar)
                        {
                            const auto& carEntry = rideEntry->Cars[RideEntryGetVehicleAtPosition(
                                ride->subtype, ride->numCarsPerTrain, i)];
                            if (!carEntry.isVisible())
                            {
                                continue;
                            }
                        }

                        uint16_t vehicleIndex = dropdownIndex + 1;
                        Formatter ft;
                        if (listingTrains)
                        {
                            ft.Add<StringId>(
                                GetRideComponentName(ride->getRideTypeDescriptor().NameConvention.vehicle).capitalised);
                        }
                        ft.Add<uint16_t>(vehicleIndex);

                        gDropdown.items[dropdownIndex] = Dropdown::MenuLabel(stringId, ft);
                        dropdownIndex++;
                    }

                    WindowDropdownShowTextCustomWidth(
                        { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(),
                        colours[1], 0, {}, dropdownIndex, widgets[widgetIndex].right - dropdownWidget->left);

                    gDropdown.items[carIndexToDropdownIndex(_vehicleIndex)].setChecked(true);
                    break;
                }
                case WIDX_VEHICLE_BODY_COLOUR:
                    vehicleColour = RideGetVehicleColour(*ride, _vehicleIndex);
                    WindowDropdownShowColour(this, &widgets[widgetIndex], colours[1], vehicleColour.Body);
                    break;
                case WIDX_VEHICLE_TRIM_COLOUR:
                    vehicleColour = RideGetVehicleColour(*ride, _vehicleIndex);
                    WindowDropdownShowColour(this, &widgets[widgetIndex], colours[1], vehicleColour.Trim);
                    break;
                case WIDX_VEHICLE_TERTIARY_COLOUR:
                    vehicleColour = RideGetVehicleColour(*ride, _vehicleIndex);
                    WindowDropdownShowColour(this, &widgets[widgetIndex], colours[1], vehicleColour.Tertiary);
                    break;
                case WIDX_VISIBILITY_DROPDOWN:
                    ShowVisibilityDropdown(widgets[widgetIndex]);
                    break;
            }
        }

        void ColourOnDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex)
        {
            if (dropdownIndex == -1)
                return;

            auto& gameState = getGameState();
            switch (widgetIndex)
            {
                case WIDX_TRACK_COLOUR_SCHEME_DROPDOWN:
                    _rideColour = static_cast<uint16_t>(dropdownIndex);
                    invalidate();
                    break;
                case WIDX_TRACK_MAIN_COLOUR:
                {
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::trackColourMain,
                        EnumValue(ColourDropDownIndexToColour(dropdownIndex)), _rideColour);
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                }
                break;
                case WIDX_TRACK_ADDITIONAL_COLOUR:
                {
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::trackColourAdditional,
                        EnumValue(ColourDropDownIndexToColour(dropdownIndex)), _rideColour);
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                }
                break;
                case WIDX_TRACK_SUPPORT_COLOUR:
                {
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::trackColourSupports,
                        EnumValue(ColourDropDownIndexToColour(dropdownIndex)), _rideColour);
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                }
                break;
                case WIDX_MAZE_STYLE_DROPDOWN:
                {
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::mazeStyle, dropdownIndex, _rideColour);
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                }
                break;
                case WIDX_ENTRANCE_STYLE_DROPDOWN:
                {
                    if (static_cast<size_t>(dropdownIndex) >= _entranceDropdownData.size())
                    {
                        break;
                    }
                    auto objIndex = _entranceDropdownData[dropdownIndex].EntranceTypeId;
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::entranceStyle, objIndex, 0);
                    rideSetAppearanceAction.SetCallback(
                        [objIndex](const GameActions::GameAction*, const GameActions::Result* res) {
                            if (res->error != GameActions::Status::ok)
                                return;
                            getGameState().lastEntranceStyle = objIndex;
                        });
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                    break;
                }
                case WIDX_VEHICLE_COLOUR_SCHEME_DROPDOWN:
                {
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::vehicleColourScheme, dropdownIndex, 0);
                    rideSetAppearanceAction.SetCallback(
                        [this](const GameActions::GameAction* ga, const GameActions::Result* result) {
                            if (result->error == GameActions::Status::ok)
                            {
                                resetVehicleIndex();
                            }
                        });
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                    break;
                }
                case WIDX_VEHICLE_COLOUR_INDEX_DROPDOWN:
                    _vehicleIndex = dropdownIndexToCarIndex(dropdownIndex);
                    invalidate();
                    break;
                case WIDX_VEHICLE_BODY_COLOUR:
                {
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::vehicleColourBody,
                        EnumValue(ColourDropDownIndexToColour(dropdownIndex)), _vehicleIndex);
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                }
                break;
                case WIDX_VEHICLE_TRIM_COLOUR:
                {
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::vehicleColourTrim,
                        EnumValue(ColourDropDownIndexToColour(dropdownIndex)), _vehicleIndex);
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                }
                break;
                case WIDX_VEHICLE_TERTIARY_COLOUR:
                {
                    auto rideSetAppearanceAction = GameActions::RideSetAppearanceAction(
                        rideId, GameActions::RideSetAppearanceType::vehicleColourTertiary,
                        EnumValue(ColourDropDownIndexToColour(dropdownIndex)), _vehicleIndex);
                    GameActions::Execute(&rideSetAppearanceAction, gameState);
                }
                break;
                case WIDX_VISIBILITY_DROPDOWN:
                {
                    if (dropdownIndex == -1)
                        break;

                    using GameActions::RideSetVisibilityType;
                    auto visibility = dropdownIndex == 0 ? RideSetVisibilityType::invisible : RideSetVisibilityType::visible;

                    auto gameAction = GameActions::RideSetVisibilityAction(rideId, visibility);
                    GameActions::Execute(&gameAction, getGameState());
                    break;
                }
            }
        }

        void ColourUpdate()
        {
            currentFrame++;
            invalidateWidget(WIDX_TAB_5);
            invalidateWidget(WIDX_VEHICLE_PREVIEW);
        }

        void ColourOnToolDown(WidgetIndex widgetIndex, const ScreenCoordsXY& screenCoords)
        {
            if (widgetIndex == WIDX_PAINT_INDIVIDUAL_AREA)
                SetTrackColourScheme(screenCoords);
        }

        void ColourOnToolDrag(WidgetIndex widgetIndex, const ScreenCoordsXY& screenCoords)
        {
            if (widgetIndex == WIDX_PAINT_INDIVIDUAL_AREA)
                SetTrackColourScheme(screenCoords);
        }

        void ColourOnPrepareDraw()
        {
            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return;

            auto startY = 49 + getTitleBarDiffNormal();
            startY = colourOnPrepareDrawTrack(startY, ride, rideEntry);
            startY = colourOnPrepareDrawEntrance(startY, ride);
            startY = colourOnPrepareDrawVehicles(startY, ride, rideEntry);

            _colourPanelHeight = startY;
            if (_colourPanelHeight != height)
                onResize();
        }

        int32_t colourOnPrepareDrawTrack(int32_t startY, const Ride* ride, const RideObjectEntry* rideEntry)
        {
            int32_t colourScheme = _rideColour;
            auto& trackColour = ride->trackColours[colourScheme];

            const auto& rtd = ride->getRideTypeDescriptor();
            const bool isMaze = rtd.specialType == RtdSpecialType::maze;
            const bool isShop = rtd.Category == RideCategory::shop;

            // Maze style
            widgets[WIDX_MAZE_STYLE].setVisible(isMaze);
            widgets[WIDX_MAZE_STYLE_DROPDOWN].setVisible(isMaze);
            if (isMaze)
            {
                widgets[WIDX_PRIMARY_PREVIEW_GROUP].text = STR_MAZE_STYLE_GROUP;
                widgets[WIDX_MAZE_STYLE].text = MazeOptions[EnumValue(trackColour.supports)].text;
            }
            else
            {
                widgets[WIDX_PRIMARY_PREVIEW_GROUP].text = isShop ? STR_SHOP_STYLE_GROUP : STR_TRACK_STYLE_GROUP;
            }

            // Track, multiple colour schemes
            const bool supportsMultipleColourSchemes = rtd.flags.has(RtdFlag::supportsMultipleColourSchemes);
            widgets[WIDX_PRIMARY_PREVIEW_GROUP].setVisible(supportsMultipleColourSchemes);
            widgets[WIDX_TRACK_COLOUR_SCHEME].setVisible(supportsMultipleColourSchemes);
            widgets[WIDX_TRACK_COLOUR_SCHEME_DROPDOWN].setVisible(supportsMultipleColourSchemes);
            widgets[WIDX_PAINT_INDIVIDUAL_AREA].setVisible(supportsMultipleColourSchemes);

            // Ride cheats on? Show visibility dropdown
            bool rideCheats = getGameState().cheats.allowArbitraryRideTypeChanges;
            widgets[WIDX_VISIBILITY_DROPDOWN].setVisible(rideCheats);

            // Set colour scheme caption
            _spinnerCaption0 = LanguageGetString(ColourSchemeNames[colourScheme]);
            widgets[WIDX_TRACK_COLOUR_SCHEME].setString(_spinnerCaption0.c_str());

            // Track main colour
            if (HasTrackColour(*ride, 0))
            {
                widgets[WIDX_TRACK_MAIN_COLOUR].setVisible();
                widgets[WIDX_TRACK_MAIN_COLOUR].image = getColourButtonImage(trackColour.main);
            }
            else
            {
                widgets[WIDX_TRACK_MAIN_COLOUR].setHidden();
            }

            // Track additional colour
            if (HasTrackColour(*ride, 1))
            {
                widgets[WIDX_TRACK_ADDITIONAL_COLOUR].setVisible();
                widgets[WIDX_TRACK_ADDITIONAL_COLOUR].image = getColourButtonImage(trackColour.additional);
            }
            else
            {
                widgets[WIDX_TRACK_ADDITIONAL_COLOUR].setHidden();
            }

            // Selling item random colour checkbox
            if (ride->hasRecolourableShopItems())
            {
                widgets[WIDX_PRIMARY_PREVIEW_GROUP].text = STR_SHOP_STYLE_GROUP;
                widgets[WIDX_SELL_ITEM_RANDOM_COLOUR_CHECKBOX].setVisible();
                setWidgetPressed(WIDX_SELL_ITEM_RANDOM_COLOUR_CHECKBOX, ride->flags.has(RideFlag::randomShopColours));
            }
            else
            {
                widgets[WIDX_SELL_ITEM_RANDOM_COLOUR_CHECKBOX].setHidden();
            }

            // Track supports colour
            if (HasTrackColour(*ride, 2) && rtd.specialType != RtdSpecialType::maze)
            {
                widgets[WIDX_TRACK_SUPPORT_COLOUR].setVisible();
                widgets[WIDX_TRACK_SUPPORT_COLOUR].image = getColourButtonImage(trackColour.supports);
            }
            else
            {
                widgets[WIDX_TRACK_SUPPORT_COLOUR].setHidden();
            }

            // Track preview
            if (!rtd.flags.hasAny(
                    RtdFlag::hasTrackColourMain, RtdFlag::hasTrackColourAdditional, RtdFlag::hasTrackColourSupports)
                && !(rideCheats && isShop))
            {
                widgets[WIDX_PRIMARY_PREVIEW].setHidden();
                return startY;
            }

            widgets[WIDX_PRIMARY_PREVIEW_GROUP].setVisible();
            widgets[WIDX_PRIMARY_PREVIEW].setVisible();

            // clang-format off
            widgets[WIDX_PRIMARY_PREVIEW_GROUP].moveTo           ({  3, startY + 0});
            widgets[WIDX_PRIMARY_PREVIEW].moveTo                 ({  8, startY + 14});
            widgets[WIDX_TRACK_COLOUR_SCHEME].moveTo             ({ 79, startY + 14});
            widgets[WIDX_TRACK_COLOUR_SCHEME_DROPDOWN].moveTo    ({296, startY + 15});
            widgets[WIDX_TRACK_MAIN_COLOUR].moveTo               ({ 84, startY + 39});
            widgets[WIDX_TRACK_ADDITIONAL_COLOUR].moveTo         ({104, startY + 39});
            widgets[WIDX_TRACK_SUPPORT_COLOUR].moveTo            ({124, startY + 39});
            widgets[WIDX_SELL_ITEM_RANDOM_COLOUR_CHECKBOX].moveTo({105, startY + 39});
            widgets[WIDX_MAZE_STYLE].moveTo                      ({ 79, startY + 14});
            widgets[WIDX_MAZE_STYLE_DROPDOWN].moveTo             ({296, startY + 15});
            widgets[WIDX_PAINT_INDIVIDUAL_AREA].moveTo           ({285, startY + 33});
            widgets[WIDX_VISIBILITY_DROPDOWN].moveTo             ({259, startY + 33});
            // clang-format on

            return startY + 71;
        }

        int32_t colourOnPrepareDrawEntrance(int32_t startY, const Ride* ride)
        {
            // Entrance style
            if (!ride->getRideTypeDescriptor().flags.has(RtdFlag::hasEntranceAndExit))
            {
                widgets[WIDX_SECONDARY_PREVIEW_GROUP].setHidden();
                widgets[WIDX_SECONDARY_PREVIEW].setHidden();
                widgets[WIDX_ENTRANCE_STYLE].setHidden();
                widgets[WIDX_ENTRANCE_STYLE_DROPDOWN].setHidden();

                return startY;
            }

            widgets[WIDX_SECONDARY_PREVIEW_GROUP].setVisible();
            widgets[WIDX_SECONDARY_PREVIEW].setVisible();
            widgets[WIDX_ENTRANCE_STYLE].setVisible();
            widgets[WIDX_ENTRANCE_STYLE_DROPDOWN].setVisible();

            // clang-format off
            widgets[WIDX_SECONDARY_PREVIEW_GROUP].moveTo({  3, startY + 0});
            widgets[WIDX_SECONDARY_PREVIEW].moveTo      ({240, startY + 14});
            widgets[WIDX_ENTRANCE_STYLE].moveTo         ({  8, startY + 14});
            widgets[WIDX_ENTRANCE_STYLE_DROPDOWN].moveTo({225, startY + 15});
            // clang-format on

            // If ride does not support track colour styles, reuse track colours for entrances
            if (!ride->getRideTypeDescriptor().flags.hasAny(
                    RtdFlag::hasTrackColourMain, RtdFlag::hasTrackColourAdditional, RtdFlag::hasTrackColourSupports))
            {
                int32_t colourScheme = _rideColour;
                auto& trackColour = ride->trackColours[colourScheme];

                // Main colour
                if (HasTrackColour(*ride, 0))
                {
                    widgets[WIDX_TRACK_MAIN_COLOUR].setVisible();
                    widgets[WIDX_TRACK_MAIN_COLOUR].image = getColourButtonImage(trackColour.main);
                    widgets[WIDX_TRACK_MAIN_COLOUR].moveTo({ 84, startY + 39 });
                }
                else
                {
                    widgets[WIDX_TRACK_MAIN_COLOUR].setHidden();
                }

                // Additional colour
                if (HasTrackColour(*ride, 1))
                {
                    widgets[WIDX_TRACK_ADDITIONAL_COLOUR].setVisible();
                    widgets[WIDX_TRACK_ADDITIONAL_COLOUR].image = getColourButtonImage(trackColour.additional);
                    widgets[WIDX_TRACK_ADDITIONAL_COLOUR].moveTo({ 104, startY + 39 });
                }
                else
                {
                    widgets[WIDX_TRACK_ADDITIONAL_COLOUR].setHidden();
                }

                // Move visiblity button as well, if ride type cheats are on
                bool rideCheats = getGameState().cheats.allowArbitraryRideTypeChanges;
                widgets[WIDX_VISIBILITY_DROPDOWN].setVisible(rideCheats);
                widgets[WIDX_VISIBILITY_DROPDOWN].moveTo(
                    { widgets[WIDX_SECONDARY_PREVIEW].left - 28, widgets[WIDX_SECONDARY_PREVIEW].bottom - 28 });
            }

            return startY + 74;
        }

        int32_t colourOnPrepareDrawVehicles(int32_t startY, const Ride* ride, const RideObjectEntry* rideEntry)
        {
            const auto& rtd = ride->getRideTypeDescriptor();

            auto disableVehicleRecolour = [this]() {
                widgets[WIDX_VEHICLE_PREVIEW_GROUP].setHidden();
                widgets[WIDX_VEHICLE_PREVIEW].setHidden();
                widgets[WIDX_VEHICLE_COLOUR_SCHEME].setHidden();
                widgets[WIDX_VEHICLE_COLOUR_SCHEME_DROPDOWN].setHidden();
                widgets[WIDX_VEHICLE_COLOUR_INDEX].setHidden();
                widgets[WIDX_VEHICLE_COLOUR_INDEX_DROPDOWN].setHidden();
                widgets[WIDX_VEHICLE_BODY_COLOUR].setHidden();
                widgets[WIDX_VEHICLE_TRIM_COLOUR].setHidden();
                widgets[WIDX_VEHICLE_TERTIARY_COLOUR].setHidden();
                widgets[WIDX_RANDOMISE_VEHICLE_COLOURS].setHidden();
            };

            if (rtd.flags.has(RtdFlag::noVehicles) || !rtd.flags.has(RtdFlag::hasVehicleColours))
            {
                disableVehicleRecolour();
                return startY;
            }

            if (ride->vehicleColourSettings == VehicleColourSettings::same)
            {
                _vehicleIndex = 0;
                widgets[WIDX_RANDOMISE_VEHICLE_COLOURS].setHidden();
            }
            else
            {
                widgets[WIDX_RANDOMISE_VEHICLE_COLOURS].setVisible();
            }

            VehicleColour vehicleColour = RideGetVehicleColour(*ride, _vehicleIndex);

            widgets[WIDX_VEHICLE_PREVIEW_GROUP].setVisible();
            widgets[WIDX_VEHICLE_PREVIEW].setVisible();
            widgets[WIDX_VEHICLE_BODY_COLOUR].setVisible();
            widgets[WIDX_VEHICLE_BODY_COLOUR].image = getColourButtonImage(vehicleColour.Body);

            bool allowChangingBodyColour = false;
            bool allowChangingTrimColour = false;
            bool allowChangingTertiaryColour = false;

            for (int32_t i = 0; i < ride->numCarsPerTrain; i++)
            {
                uint8_t vehicleTypeIndex = RideEntryGetVehicleAtPosition(ride->subtype, ride->numCarsPerTrain, i);

                if (rideEntry->Cars[vehicleTypeIndex].flags.has(CarEntryFlag::enableBodyColour))
                    allowChangingBodyColour = true;

                if (rideEntry->Cars[vehicleTypeIndex].flags.has(CarEntryFlag::enableTrimColour))
                    allowChangingTrimColour = true;

                if (rideEntry->Cars[vehicleTypeIndex].flags.has(CarEntryFlag::enableTertiaryColour))
                    allowChangingTertiaryColour = true;
            }

            if (!(allowChangingBodyColour || allowChangingTrimColour || allowChangingTertiaryColour))
            {
                disableVehicleRecolour();
                return startY;
            }

            widgets[WIDX_VEHICLE_BODY_COLOUR].setHidden();
            widgets[WIDX_VEHICLE_TRIM_COLOUR].setHidden();
            widgets[WIDX_VEHICLE_TERTIARY_COLOUR].setHidden();

            if (allowChangingBodyColour)
            {
                widgets[WIDX_VEHICLE_BODY_COLOUR].setVisible();
                widgets[WIDX_VEHICLE_BODY_COLOUR].image = getColourButtonImage(vehicleColour.Body);
            }
            if (allowChangingTrimColour)
            {
                widgets[WIDX_VEHICLE_TRIM_COLOUR].setVisible();
                widgets[WIDX_VEHICLE_TRIM_COLOUR].image = getColourButtonImage(vehicleColour.Trim);
            }
            if (allowChangingTertiaryColour)
            {
                widgets[WIDX_VEHICLE_TERTIARY_COLOUR].setVisible();
                widgets[WIDX_VEHICLE_TERTIARY_COLOUR].image = getColourButtonImage(vehicleColour.Tertiary);
            }

            // Vehicle colour scheme type
            if (!ride->getRideTypeDescriptor().flags.has(RtdFlag::vehicleIsIntegral)
                && (ride->numCarsPerTrain | ride->numTrains) > 1)
            {
                widgets[WIDX_VEHICLE_COLOUR_SCHEME].setVisible();
                widgets[WIDX_VEHICLE_COLOUR_SCHEME_DROPDOWN].setVisible();
            }
            else
            {
                widgets[WIDX_VEHICLE_COLOUR_SCHEME].setHidden();
                widgets[WIDX_VEHICLE_COLOUR_SCHEME_DROPDOWN].setHidden();
            }

            auto vehicleNameStandard = GetRideComponentName(ride->getRideTypeDescriptor().NameConvention.vehicle);
            _spinnerCaption1 = FormatStringID(
                VehicleColourSchemeNames[EnumValue(ride->vehicleColourSettings)], vehicleNameStandard.singular);
            widgets[WIDX_VEHICLE_COLOUR_SCHEME].setString(_spinnerCaption1.c_str());

            // Vehicle index
            if (ride->vehicleColourSettings != VehicleColourSettings::same)
            {
                widgets[WIDX_VEHICLE_COLOUR_INDEX].setVisible();
                widgets[WIDX_VEHICLE_COLOUR_INDEX_DROPDOWN].setVisible();

                uint16_t friendlyVehicleIndex = carIndexToDropdownIndex(_vehicleIndex) + 1;
                if (ride->vehicleColourSettings == VehicleColourSettings::perTrain)
                    _spinnerCaption2 = FormatStringID(
                        STR_RIDE_COLOUR_TRAIN_OPTION, vehicleNameStandard.capitalised, friendlyVehicleIndex);
                else
                    _spinnerCaption2 = FormatStringID(STR_RIDE_COLOUR_VEHICLE_OPTION, friendlyVehicleIndex);

                widgets[WIDX_VEHICLE_COLOUR_INDEX].setString(_spinnerCaption2.c_str());
            }
            else
            {
                widgets[WIDX_VEHICLE_COLOUR_INDEX].setHidden();
                widgets[WIDX_VEHICLE_COLOUR_INDEX_DROPDOWN].setHidden();
            }

            // clang-format off
            widgets[WIDX_VEHICLE_PREVIEW_GROUP].moveTo         ({  3, startY + 0});
            widgets[WIDX_VEHICLE_PREVIEW].moveTo               ({  8, startY + 15});
            widgets[WIDX_VEHICLE_COLOUR_SCHEME].moveTo         ({ 79, startY + 15});
            widgets[WIDX_VEHICLE_COLOUR_SCHEME_DROPDOWN].moveTo({296, startY + 16});
            widgets[WIDX_VEHICLE_COLOUR_INDEX].moveTo          ({ 79, startY + 31});
            widgets[WIDX_VEHICLE_COLOUR_INDEX_DROPDOWN].moveTo ({296, startY + 32});
            widgets[WIDX_VEHICLE_BODY_COLOUR].moveTo           ({ 84, startY + 48});
            widgets[WIDX_VEHICLE_TRIM_COLOUR].moveTo           ({104, startY + 48});
            widgets[WIDX_VEHICLE_TERTIARY_COLOUR].moveTo       ({124, startY + 48});
            widgets[WIDX_RANDOMISE_VEHICLE_COLOURS].moveTo     ({144, startY + 48});
            // clang-format on

            return startY + 73;
        }

        void ColourOnDraw(RenderTarget& rt)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            drawWidgets(rt);
            drawTabImages(rt);

            ColourOnDrawPrimaryPreview(rt, ride);
            ColourOnDrawSecondaryPreview(rt, ride);
        }

        void ColourOnDrawPrimaryPreview(RenderTarget& rt, const Ride* ride)
        {
            // Track / shop item preview
            const auto& widget = widgets[WIDX_PRIMARY_PREVIEW];
            if (widget.isHidden())
                return;

            const auto clipScreenPos = windowPos + ScreenCoordsXY{ widget.left + 1, widget.top + 1 };
            const auto clipWidth = widget.width() - 2;
            const auto clipHeight = widget.height() - 1;

            RenderTarget clippedRT;
            if (!ClipRenderTarget(clippedRT, rt, clipScreenPos, clipWidth, clipHeight))
                return;

            GfxClear(clippedRT, PaletteIndex::pi12);

            auto* rideEntry = ride->getRideEntry();
            auto& rtd = ride->getRideTypeDescriptor();
            if (rideEntry == nullptr || rtd.Category != RideCategory::shop)
            {
                ColourOnDrawTrackPreview(clippedRT, ride, widget);
            }
            else
            {
                ColourOnDrawShopPreview(clippedRT, ride, widget);
            }
        }

        void ColourOnDrawTrackPreview(RenderTarget& rt, const Ride* ride, const Widget& widget)
        {
            const auto screenCoords = ScreenCoordsXY{ 0, 0 };
            const auto trackColour = ride->trackColours[_rideColour];

            const auto& rtd = ride->getRideTypeDescriptor();
            if (rtd.specialType == RtdSpecialType::maze)
            {
                // Maze style
                GfxDrawSprite(rt, ImageId(MazeOptions[EnumValue(trackColour.supports)].sprite), screenCoords);
            }
            else
            {
                const auto& typeDescriptor = ride->getRideTypeDescriptor();

                // Track
                int32_t spriteIndex = typeDescriptor.ColourPreview.Track;
                if (spriteIndex != 0)
                {
                    GfxDrawSprite(rt, ImageId(spriteIndex, trackColour.main, trackColour.additional), screenCoords);
                }

                // Supports
                spriteIndex = typeDescriptor.ColourPreview.Supports;
                if (spriteIndex != 0)
                {
                    GfxDrawSprite(rt, ImageId(spriteIndex, trackColour.supports), screenCoords);
                }
            }
        }

        void ColourOnDrawShopPreview(RenderTarget& rt, const Ride* ride, const Widget& widget)
        {
            const auto rideEntry = ride->getRideEntry();
            ShopItem shopItemIndex = rideEntry->shop_item[1] == ShopItem::none ? rideEntry->shop_item[0]
                                                                               : rideEntry->shop_item[1];

            const auto shopItem = GetShopItemDescriptor(shopItemIndex);
            if (shopItem.IsRecolourable())
            {
                ColourOnDrawShopItemPreview(rt, ride, shopItem, widget);
            }
            else
            {
                if (ride->getRideTypeDescriptor().flags.has(RtdFlag::guestsShouldGoInsideFacility))
                    ColourOnDrawFacilityBuildingPreview(rt, *ride, widget);
                else
                    ColourOnDrawShopBuildingPreview(rt, *ride, widget);
            }
        }

        void ColourOnDrawShopItemPreview(
            RenderTarget& rt, const Ride* ride, const ShopItemDescriptor& shopItem, const Widget& widget)
        {
            Colour spriteColour = ride->trackColours[0].main;
            if (ride->flags.has(RideFlag::randomShopColours))
                spriteColour = getCycleColour(getGameState().currentTicks);

            auto* image = GfxGetG1Element(shopItem.Image);
            if (image == nullptr)
                return;

            const auto screenCoords = ScreenCoordsXY{ (widget.width() - image->width) / 2,
                                                      (widget.height() - image->height) / 2 };
            GfxDrawSprite(rt, ImageId(shopItem.Image, spriteColour), screenCoords);
        }

        void ColourOnDrawShopBuildingPreview(RenderTarget& rt, const Ride& ride, const Widget& widget)
        {
            const auto rideEntry = ride.getRideEntry();
            const ImageIndex previewImage = rideEntry->images_offset + 4;

            auto* image = GfxGetG1Element(previewImage);
            if (image == nullptr)
                return;

            const auto clipWidth = widget.width() - 2;
            const auto clipHeight = widget.height() - 1;

            auto imageLocationX = (clipWidth / 2) - (image->width / 2) - image->xOffset;
            auto imageLocationY = (clipHeight / 2) - (image->height / 2) - image->yOffset;

            GfxDrawSprite(rt, ImageId(previewImage, ride.trackColours[0].main), { imageLocationX, imageLocationY });
        }

        void ColourOnDrawFacilityBuildingPreview(RenderTarget& rt, const Ride& ride, const Widget& widget)
        {
            const auto rideEntry = ride.getRideEntry();
            ImageIndex previewImage = rideEntry->images_offset + 6;

            const auto* image = GfxGetG1Element(previewImage);
            if (image == nullptr)
                return;

            const auto clipWidth = widget.width() - 2;
            const auto clipHeight = widget.height() - 1;

            auto imageLocationX = (clipWidth / 2) - (image->width / 2) - image->xOffset + 20;
            auto imageLocationY = (clipHeight / 2) - (image->height / 2) - image->yOffset;

            const auto imageId = ImageId(previewImage, ride.trackColours[0].main);
            GfxDrawSprite(rt, imageId, { imageLocationX, imageLocationY });
            GfxDrawSprite(rt, imageId.WithIndexOffset(2), { imageLocationX, imageLocationY });
        }

        void ColourOnDrawSecondaryPreview(RenderTarget& rt, const Ride* ride)
        {
            const auto& widget = widgets[WIDX_SECONDARY_PREVIEW];
            if (widget.isHidden())
                return;

            const auto clipScreenPos = windowPos + ScreenCoordsXY{ widget.left + 1, widget.top + 1 };
            RenderTarget clippedRT;
            if (ClipRenderTarget(clippedRT, rt, clipScreenPos, widget.width() - 1, widget.height() - 1))
            {
                GfxClear(clippedRT, PaletteIndex::pi12);
                ColourOnDrawEntrancePreview(clippedRT, ride, widget);
            }

            colourOnDrawEntranceDropdownCaption(rt, ride);
        }

        void colourOnDrawEntranceDropdownCaption(RenderTarget& rt, const Ride* ride)
        {
            auto& widget = widgets[WIDX_ENTRANCE_STYLE];

            const auto clipScreenPos = windowPos + ScreenCoordsXY{ widget.left + 1, widget.top + 1 };
            RenderTarget clippedRT;
            if (!ClipRenderTarget(clippedRT, rt, clipScreenPos, widget.width() - 1, widget.height() - 2))
            {
                return;
            }

            // Draw icon, focused on bottom half
            drawEntranceStyleIcon(clippedRT, { 0, -4 }, ride->entranceStyle);

            // Draw entrance label
            auto* stationObj = ride->getStationObject();
            if (stationObj == nullptr)
                return;

            Formatter ft;
            ft.Add<StringId>(stationObj->NameStringId);
            drawTextEllipsised(clippedRT, { 19, 1 }, widget.width() - 12 - 19, STR_WINDOW_COLOUR_2_STRINGID, ft);
        }

        void ColourOnDrawEntrancePreview(RenderTarget& rt, const Ride* ride, const Widget& widget)
        {
            auto stationObj = ride->getStationObject();
            if (stationObj == nullptr || stationObj->entranceBackIndex == kImageIndexUndefined)
                return;

            auto trackColour = ride->trackColours[0];

            // Back
            auto backImageId = ImageId(stationObj->entranceBackIndex, trackColour.main, trackColour.additional);
            GfxDrawSprite(rt, backImageId, { 34, 20 });

            // Front
            auto frontImageId = ImageId(stationObj->entranceFrontIndex, trackColour.main, trackColour.additional);
            GfxDrawSprite(rt, frontImageId, { 34, 20 });

            // Glass
            if (stationObj->Flags.has(StationObjectFlag::isTransparent))
            {
                auto glassImageId = ImageId(stationObj->entranceFrontGlassIndex).WithTransparency(trackColour.main);
                GfxDrawSprite(rt, glassImageId, { 34, 20 });
            }
        }

        void ColourOnScrollDraw(RenderTarget& rt, int32_t scrollIndex) const
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return;

            auto vehiclePreviewWidget = &widgets[WIDX_VEHICLE_PREVIEW];
            auto vehicleColour = RideGetVehicleColour(*ride, _vehicleIndex);

            // Background colour
            Rectangle::fill(rt, { { rt.x, rt.y }, { rt.x + rt.width - 1, rt.y + rt.height - 1 } }, PaletteIndex::pi12);

            // ?
            auto screenCoords = ScreenCoordsXY{ vehiclePreviewWidget->width() / 2, vehiclePreviewWidget->height() - 16 };

            // ?
            auto trainCarIndex = ride->vehicleColourSettings == VehicleColourSettings::perCar ? _vehicleIndex
                                                                                              : rideEntry->TabCar;

            const auto& carEntry = rideEntry->Cars[RideEntryGetVehicleAtPosition(
                ride->subtype, ride->numCarsPerTrain, trainCarIndex)];

            screenCoords.y += carEntry.tabHeight;

            // Draw the coloured spinning vehicle
            // currentFrame represents a SpritePrecision of 64
            ImageIndex imageIndex = carEntry.spriteByYaw(currentFrame / 2, SpriteGroupType::slopeFlat);

            auto imageId = applyPreviewVehicleColour(imageIndex, carEntry, vehicleColour);
            GfxDrawSprite(rt, imageId, screenCoords);
        }

#pragma endregion

#pragma region Music
        std::vector<ObjectEntryIndex> window_ride_current_music_style_order;

        void ToggleMusic()
        {
            auto ride = GetRide(rideId);
            if (ride != nullptr)
            {
                int32_t activateMusic = ride->flags.has(RideFlag::music) ? 0 : 1;
                SetOperatingSetting(rideId, GameActions::RideSetSetting::music, activateMusic);
                ride->windowInvalidateFlags.set(RideInvalidateFlag::music);
            }
        }

        void MusicOnMouseUp(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
                case WIDX_PLAY_MUSIC:
                    ToggleMusic();
                    break;
            }
        }

        void MusicResize()
        {
            flags |= WindowFlag::resizable;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            // Expand the window when music is playing
            auto isMusicActivated = ride->flags.has(RideFlag::music);
            auto standardHeight = widgets[WIDX_MUSIC_DROPDOWN].bottom + 6;
            auto newMinHeight = isMusicActivated ? standardHeight + 133 : standardHeight;
            auto newMaxHeight = isMusicActivated ? standardHeight + 369 : standardHeight;
            WindowSetResize(*this, { kMinimumWindowWidth, newMinHeight }, { 500, newMaxHeight });
        }

        static std::string GetMusicString(ObjectEntryIndex musicObjectIndex)
        {
            auto& objManager = GetContext()->GetObjectManager();
            auto musicObj = objManager.GetLoadedObject<MusicObject>(musicObjectIndex);

            return LanguageGetString(musicObj->NameStringId);
        }

        /**
         *
         *  rct2: 0x006B1EFC
         */
        void MusicOnMouseDown(WidgetIndex widgetIndex)
        {
            if (widgetIndex != WIDX_MUSIC_DROPDOWN)
                return;

            auto dropdownWidget = &widgets[widgetIndex] - 1;
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const auto& rtd = ride->getRideTypeDescriptor();
            // Construct list of available music
            auto& musicOrder = window_ride_current_music_style_order;
            musicOrder.clear();
            auto& objManager = GetContext()->GetObjectManager();
            for (ObjectEntryIndex i = 0; i < kMaxMusicObjects; i++)
            {
                auto musicObj = objManager.GetLoadedObject<MusicObject>(i);
                if (musicObj != nullptr)
                {
                    // Hide custom music if the WAV file does not exist
                    auto originalStyleId = musicObj->GetOriginalStyleId();
                    if (originalStyleId.has_value()
                        && (originalStyleId == MUSIC_STYLE_CUSTOM_MUSIC_1 || originalStyleId == MUSIC_STYLE_CUSTOM_MUSIC_2))
                    {
                        auto numTracks = musicObj->GetTrackCount();
                        if (numTracks != 0)
                        {
                            auto track0 = musicObj->GetTrack(0);
                            if (!track0->Asset.IsAvailable())
                            {
                                continue;
                            }
                        }
                        else
                        {
                            continue;
                        }
                    }

                    if (getGameState().cheats.unlockOperatingLimits
                        || musicObj->SupportsRideType(ride->type, rtd.flags.has(RtdFlag::requireExplicitListingInMusicObjects)))
                    {
                        musicOrder.push_back(i);
                    }
                }
            }

            // Sort available music by the alphabetical order
            std::stable_sort(musicOrder.begin(), musicOrder.end(), [](const ObjectEntryIndex& a, const ObjectEntryIndex& b) {
                return String::compare(GetMusicString(b), GetMusicString(a), false) > 0;
            });

            // Setup dropdown list
            auto numItems = musicOrder.size();
            for (size_t i = 0; i < numItems; i++)
            {
                auto musicObj = objManager.GetLoadedObject<MusicObject>(musicOrder[i]);
                gDropdown.items[i] = Dropdown::MenuLabel(musicObj->NameStringId);
            }

            WindowDropdownShowTextCustomWidth(
                { windowPos.x + dropdownWidget->left, windowPos.y + dropdownWidget->top }, dropdownWidget->height(), colours[1],
                0, {}, numItems, widgets[widgetIndex].right - dropdownWidget->left);

            // Set currently checked item
            for (size_t i = 0; i < numItems; i++)
            {
                if (musicOrder[i] == ride->music)
                {
                    gDropdown.items[static_cast<int32_t>(i)].setChecked(true);
                }
            }
        }

        void MusicOnDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex)
        {
            if (widgetIndex == WIDX_MUSIC_DROPDOWN && dropdownIndex >= 0
                && static_cast<size_t>(dropdownIndex) < window_ride_current_music_style_order.size())
            {
                auto musicStyle = window_ride_current_music_style_order[dropdownIndex];
                SetOperatingSetting(rideId, GameActions::RideSetSetting::musicType, musicStyle);
            }
        }

        void MusicUpdate()
        {
            currentFrame++;
            invalidateWidget(WIDX_TAB_6);
        }

        ScreenSize MusicScrollGetSize(int32_t scrollIndex)
        {
            // Hack: can be removed when widgets are no longer shared globally
            onPrepareDraw();

            // Figure out minimum size
            ScreenSize size{};
            size.height = widgets[WIDX_MUSIC_DATA].height() - 3;
            size.width = widgets[WIDX_MUSIC_DATA].width() - 3;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return size;

            auto musicObj = ride->getMusicObject();
            if (musicObj == nullptr)
                return size;

            // Compute scroll width based on track name and composer
            int32_t newWidth = 0;
            for (size_t i = 0; i < musicObj->GetTrackCount(); i++)
            {
                const auto* track = musicObj->GetTrack(i);
                if (track->Name.empty())
                    continue;

                auto nameWidth = getStringWidth(track->Name.c_str(), FontStyle::small);
                auto composerWidth = getStringWidth(track->Composer.c_str(), FontStyle::small);
                newWidth = std::max(newWidth, nameWidth + composerWidth + 24);
            }

            // Compute scroll height based on number of tracks
            const int32_t newHeight = static_cast<int32_t>(musicObj->GetTrackCount()) * kScrollableRowHeight;

            // Return the computed size
            return { newWidth, newHeight };
        }

        void MusicOnPrepareDraw()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            if (ride->windowInvalidateFlags.has(RideInvalidateFlag::music))
            {
                ride->windowInvalidateFlags.unset(RideInvalidateFlag::music);
                invalidate();
                onResize();
                invalidate();
            }

            // Align music dropdown
            widgets[WIDX_MUSIC].right = width - 8;
            widgets[WIDX_MUSIC_DROPDOWN].right = width - 9;
            widgets[WIDX_MUSIC_DROPDOWN].left = width - 19;

            // Set selected music
            StringId musicName = kStringIdNone;
            auto musicObj = ride->getMusicObject();
            if (musicObj != nullptr)
            {
                musicName = musicObj->NameStringId;
            }
            widgets[WIDX_MUSIC].text = musicName;

            auto isMusicActivated = ride->flags.has(RideFlag::music);
            bool hasPreviewImage = musicObj != nullptr && musicObj->HasPreview();

            widgets[WIDX_MUSIC_DATA].setVisible(isMusicActivated);
            widgets[WIDX_MUSIC_IMAGE].setVisible(isMusicActivated && hasPreviewImage);

            if (isMusicActivated)
            {
                widgets[WIDX_MUSIC_DATA].bottom = height - 11;

                if (hasPreviewImage)
                {
                    widgets[WIDX_MUSIC_DATA].right = width - 129;
                    widgets[WIDX_MUSIC_IMAGE].left = width - 121;
                    widgets[WIDX_MUSIC_IMAGE].right = width - 8;
                }
                else
                {
                    widgets[WIDX_MUSIC_DATA].right = width - 8;
                }

                setWidgetPressed(WIDX_PLAY_MUSIC, true);
                setWidgetPressed(WIDX_MUSIC_IMAGE, true);
                setWidgetDisabled(WIDX_MUSIC, false);
                setWidgetDisabled(WIDX_MUSIC_DROPDOWN, false);
                setWidgetDisabled(WIDX_MUSIC_DATA, false);
            }
            else
            {
                setWidgetPressed(WIDX_PLAY_MUSIC, false);
                setWidgetPressed(WIDX_MUSIC_IMAGE, true);
                setWidgetDisabled(WIDX_MUSIC, true);
                setWidgetDisabled(WIDX_MUSIC_DROPDOWN, true);
                setWidgetDisabled(WIDX_MUSIC_DATA, true);
            }

            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);
        }

        void MusicOnDraw(RenderTarget& rt)
        {
            drawWidgets(rt);
            drawTabImages(rt);
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            // Draw music data only when music is activated
            auto isMusicActivated = ride->flags.has(RideFlag::music);
            if (!isMusicActivated)
                return;

            // 'Tracks' caption
            auto trackLabelPos = windowPos + ScreenCoordsXY{ widgets[WIDX_MUSIC_DATA].left, widgets[WIDX_MUSIC_DATA].top - 13 };
            drawTextWrapped(rt, trackLabelPos, width, STR_MUSIC_OBJECT_TRACK_HEADER, { TextAlignment::left });

            // Do we have a preview image to draw?
            auto musicObj = ride->getMusicObject();
            bool hasPreview = musicObj != nullptr && musicObj->HasPreview();
            if (!hasPreview)
                return;

            // Figure out where the image should go
            const auto& previewWidget = widgets[WIDX_MUSIC_IMAGE];
            int32_t clipWidth = previewWidget.width() - 2;
            int32_t clipHeight = previewWidget.height() - 2;

            // Draw the preview image
            RenderTarget clipRT;
            auto screenPos = windowPos + ScreenCoordsXY{ previewWidget.left + 1, previewWidget.top + 1 };
            if (ClipRenderTarget(clipRT, rt, screenPos, clipWidth, clipHeight))
            {
                musicObj->DrawPreview(clipRT, clipWidth, clipHeight);
            }
        }

        void MusicOnScrollDraw(RenderTarget& rt, int32_t scrollIndex)
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            // only draw track listing when music is activated
            auto isMusicActivated = ride->flags.has(RideFlag::music);
            if (!isMusicActivated)
                return;

            auto paletteIndex = getColourMap(colours[1].colour).midLight;
            GfxClear(rt, paletteIndex);

            auto* musicObj = ride->getMusicObject();
            if (musicObj == nullptr)
                return;

            auto y = 0;

            for (size_t i = 0; i < musicObj->GetTrackCount(); i++)
            {
                // Skip invisible items
                if (y + kScrollableRowHeight < rt.y || y > rt.y + rt.height)
                {
                    y += kScrollableRowHeight;
                    continue;
                }

                // Skip empty items
                const auto* track = musicObj->GetTrack(i);
                if (track->Name.empty())
                    continue;

                // Prepare items for display
                auto ft = Formatter();
                ft.Add<const char*>(track->Name.c_str());
                ft.Add<const char*>(track->Composer.c_str());

                // Do we have composer info to show?
                auto stringId = track->Composer.empty() ? STR_MUSIC_OBJECT_TRACK_LIST_ITEM
                                                        : STR_MUSIC_OBJECT_TRACK_LIST_ITEM_WITH_COMPOSER;

                // Draw the track
                drawText(rt, { 0, y }, stringId, ft, { FontStyle::small });
                y += kScrollableRowHeight;
            }
        }

#pragma endregion

#pragma region Measurements

        static constexpr StringId GetRatingName(RideRating_t rating)
        {
            int32_t index = std::clamp<int32_t>(rating >> 8, 0, static_cast<int32_t>(std::size(RatingNames)) - 1);
            return RatingNames[index];
        }

        void SetupScenerySelection()
        {
            if (gTrackDesignSaveMode)
            {
                CancelScenerySelection();
            }

            while (ToolSet(*this, WIDX_BACKGROUND, Tool::crosshair))
                ;

            gTrackDesignSaveRideIndex = rideId;

            TrackDesignSaveInit();
            gGamePaused |= GAME_PAUSED_SAVING_TRACK;
            gTrackDesignSaveMode = true;

            Audio::StopAll();

            WindowBase* w_main = WindowGetMain();
            if (w_main != nullptr)
            {
                w_main->viewport->flags.set(ViewportFlag::hideVertical, ViewportFlag::hideBase);
            }

            GfxInvalidateScreen();
        }

        void MeasurementsDesignReset()
        {
            TrackDesignSaveResetScenery();
        }

        void MeasurementsDesignSelectNearbyScenery()
        {
            TrackDesignSaveSelectNearbyScenery(gTrackDesignSaveRideIndex);
        }

        void MeasurementsDesignCancel()
        {
            if (gTrackDesignSaveMode)
            {
                CancelScenerySelection();
            }
        }

        static void TrackDesignCallback(ModalResult result, [[maybe_unused]] const utf8* path)
        {
            if (result == ModalResult::ok)
            {
                TrackRepositoryScan();
            }
            GfxInvalidateScreen();
        };

        void MeasurementsDesignSave()
        {
            TrackDesignState tds{};

            Ride* ride = GetRide(rideId);
            _trackDesign = ride->saveToTrackDesign(tds);
            if (!_trackDesign)
            {
                return;
            }

            if (gTrackDesignSaveMode)
            {
                auto errMessage = _trackDesign->CreateTrackDesignScenery(tds);
                if (!errMessage.Successful)
                {
                    ContextShowError(STR_CANT_SAVE_TRACK_DESIGN, errMessage.Message, {});
                    return;
                }
                if (errMessage.HasMessage())
                {
                    ContextShowError(errMessage.Message, kStringIdEmpty, {});
                }
            }

            auto trackName = ride->getName();
            auto intent = Intent(WindowClass::loadsave);
            intent.PutEnumExtra<LoadSaveAction>(INTENT_EXTRA_LOADSAVE_ACTION, LoadSaveAction::save);
            intent.PutEnumExtra<LoadSaveType>(INTENT_EXTRA_LOADSAVE_TYPE, LoadSaveType::track);
            intent.PutExtra(INTENT_EXTRA_TRACK_DESIGN, _trackDesign.get());
            intent.PutExtra(INTENT_EXTRA_PATH, trackName);
            intent.PutExtra(INTENT_EXTRA_CALLBACK, reinterpret_cast<CloseCallback>(&TrackDesignCallback));

            ContextOpenIntent(&intent);
        }

        void MeasurementsClose()
        {
            MeasurementsDesignCancel();
        }

        void MeasurementsOnMouseUp(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
                case WIDX_SELECT_NEARBY_SCENERY:
                    MeasurementsDesignSelectNearbyScenery();
                    break;
                case WIDX_RESET_SELECTION:
                    MeasurementsDesignReset();
                    break;
                case WIDX_SAVE_DESIGN:
                    MeasurementsDesignSave();
                    break;
                case WIDX_CANCEL_DESIGN:
                    MeasurementsDesignCancel();
                    break;
            }
        }

        void MeasurementsResize()
        {
            WindowSetResize(*this, { kMinimumWindowWidth, 234 }, { kMinimumWindowWidth, 234 });
        }

        void MeasurementsOnMouseDown(WidgetIndex widgetIndex)
        {
            if (widgetIndex != WIDX_SAVE_TRACK_DESIGN)
                return;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            gDropdown.items[0] = Dropdown::PlainMenuLabel(STR_SAVE_TRACK_DESIGN_ITEM);
            gDropdown.items[1] = Dropdown::PlainMenuLabel(STR_SAVE_TRACK_DESIGN_WITH_SCENERY_ITEM);

            WindowDropdownShowText(
                { windowPos.x + widgets[widgetIndex].left, windowPos.y + widgets[widgetIndex].top },
                widgets[widgetIndex].height(), colours[1], {}, 2);
            gDropdown.defaultIndex = 0;
            if (!ride->getRideTypeDescriptor().flags.has(RtdFlag::hasTrack))
            {
                // Disable saving without scenery if we're a flat ride
                gDropdown.items[0].setDisabled(true);
                gDropdown.defaultIndex = 1;
            }
        }

        void MeasurementsOnDropdown(WidgetIndex widgetIndex, int32_t dropdownIndex)
        {
            if (widgetIndex != WIDX_SAVE_TRACK_DESIGN)
                return;

            if (dropdownIndex == -1)
                dropdownIndex = gDropdown.highlightedIndex;

            if (dropdownIndex == 0)
            {
                MeasurementsDesignSave();
            }
            else
                SetupScenerySelection();
        }

        void MeasurementsUpdate()
        {
            currentFrame++;
            onPrepareDraw();
            invalidateWidget(WIDX_TAB_7);

            Ride* const ride = GetRide(rideId);
            if (ride && ride->windowInvalidateFlags.has(RideInvalidateFlag::ratings))
            {
                invalidate();
                ride->windowInvalidateFlags.unset(RideInvalidateFlag::ratings);
            }
        }

        void MeasurementsOnToolDown(WidgetIndex widgetIndex, const ScreenCoordsXY& screenCoords)
        {
            _lastSceneryX = screenCoords.x;
            _lastSceneryY = screenCoords.y;
            _collectTrackDesignScenery = true; // Default to true in case user does not select anything valid

            constexpr ViewportInteractionItems kInteractionFlags = { ViewportInteractionItem::scenery,
                                                                     ViewportInteractionItem::footpath,
                                                                     ViewportInteractionItem::wall,
                                                                     ViewportInteractionItem::largeScenery };
            auto info = GetMapCoordinatesFromPos(screenCoords, kInteractionFlags);
            switch (info.interactionType)
            {
                case ViewportInteractionItem::scenery:
                case ViewportInteractionItem::largeScenery:
                case ViewportInteractionItem::wall:
                case ViewportInteractionItem::footpath:
                    _collectTrackDesignScenery = !TrackDesignSaveContainsTileElement(info.Element);
                    TrackDesignSaveSelectTileElement(info.interactionType, info.Loc, info.Element, _collectTrackDesignScenery);
                    break;
                default:
                    break;
            }
        }

        void MeasurementsOnToolDrag(WidgetIndex widgetIndex, const ScreenCoordsXY& screenCoords)
        {
            if (screenCoords.x == _lastSceneryX && screenCoords.y == _lastSceneryY)
                return;
            _lastSceneryX = screenCoords.x;
            _lastSceneryY = screenCoords.y;

            constexpr ViewportInteractionItems kInteractionFlags = { ViewportInteractionItem::scenery,
                                                                     ViewportInteractionItem::footpath,
                                                                     ViewportInteractionItem::wall,
                                                                     ViewportInteractionItem::largeScenery };
            auto info = GetMapCoordinatesFromPos(screenCoords, kInteractionFlags);
            switch (info.interactionType)
            {
                case ViewportInteractionItem::scenery:
                case ViewportInteractionItem::largeScenery:
                case ViewportInteractionItem::wall:
                case ViewportInteractionItem::footpath:
                    TrackDesignSaveSelectTileElement(info.interactionType, info.Loc, info.Element, _collectTrackDesignScenery);
                    break;
                default:
                    break;
            }
        }

        void MeasurementsOnToolAbort(WidgetIndex widgetIndex)
        {
            MeasurementsDesignCancel();
        }

        void MeasurementsOnPrepareDraw()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            const bool inSaveMode = gTrackDesignSaveMode && gTrackDesignSaveRideIndex == rideId;
            widgets[WIDX_SELECT_NEARBY_SCENERY].setVisible(inSaveMode);
            widgets[WIDX_RESET_SELECTION].setVisible(inSaveMode);
            widgets[WIDX_SAVE_DESIGN].setVisible(inSaveMode);
            widgets[WIDX_CANCEL_DESIGN].setVisible(inSaveMode);
            widgets[WIDX_SAVE_TRACK_DESIGN].setHidden(inSaveMode);

            if (!inSaveMode)
            {
                const bool canSaveTrackDesign = ride->flags.has(RideFlag::tested) && !ride->ratings.isNull();
                setWidgetDisabled(WIDX_SAVE_TRACK_DESIGN, !canSaveTrackDesign);
                if (canSaveTrackDesign)
                    widgets[WIDX_SAVE_TRACK_DESIGN].tooltip = STR_SAVE_TRACK_DESIGN;
                else
                    widgets[WIDX_SAVE_TRACK_DESIGN].tooltip = STR_SAVE_TRACK_DESIGN_NOT_POSSIBLE;
            }

            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);
        }

        void MeasurementsOnDraw(RenderTarget& rt)
        {
            drawWidgets(rt);
            drawTabImages(rt);

            if (widgets[WIDX_SAVE_DESIGN].isVisible())
            {
                Widget* widget = &widgets[WIDX_PAGE_BACKGROUND];

                ScreenCoordsXY widgetCoords(windowPos.x + widget->midX(), windowPos.y + widget->top + 40);
                drawTextWrapped(rt, widgetCoords, width - 8, STR_CLICK_ITEMS_OF_SCENERY_TO_SELECT, { TextAlignment::centre });

                widgetCoords.x = windowPos.x + 4;
                widgetCoords.y = windowPos.y + widgets[WIDX_SELECT_NEARBY_SCENERY].bottom + 17;
                Rectangle::fillInset(
                    rt, { widgetCoords, { windowPos.x + 312, widgetCoords.y + 1 } }, colours[1], Rectangle::BorderStyle::inset);
            }
            else
            {
                auto ride = GetRide(rideId);
                if (ride == nullptr)
                    return;

                auto screenCoords = windowPos
                    + ScreenCoordsXY{ widgets[WIDX_PAGE_BACKGROUND].left + 4, widgets[WIDX_PAGE_BACKGROUND].top + 4 };

                if (ride->flags.has(RideFlag::tested))
                {
                    // Excitement
                    StringId ratingName = GetRatingName(ride->ratings.excitement);
                    auto ft = Formatter();
                    ft.Add<uint32_t>(ride->ratings.excitement);
                    ft.Add<StringId>(ratingName);
                    StringId stringId = !RideHasRatings(*ride) ? STR_EXCITEMENT_RATING_NOT_YET_AVAILABLE
                                                               : STR_EXCITEMENT_RATING;
                    drawText(rt, screenCoords, stringId, ft);
                    screenCoords.y += kListRowHeight;

                    // Intensity
                    ratingName = GetRatingName(ride->ratings.intensity);
                    ft = Formatter();
                    ft.Add<uint32_t>(ride->ratings.intensity);
                    ft.Add<StringId>(ratingName);

                    stringId = STR_INTENSITY_RATING;
                    if (!RideHasRatings(*ride))
                        stringId = STR_INTENSITY_RATING_NOT_YET_AVAILABLE;
                    else if (ride->ratings.intensity >= RideRating::make(10, 00))
                        stringId = STR_INTENSITY_RATING_RED;

                    drawText(rt, screenCoords, stringId, ft);
                    screenCoords.y += kListRowHeight;

                    // Nausea
                    ratingName = GetRatingName(ride->ratings.nausea);
                    ft = Formatter();
                    ft.Add<uint32_t>(ride->ratings.nausea);
                    ft.Add<StringId>(ratingName);
                    stringId = !RideHasRatings(*ride) ? STR_NAUSEA_RATING_NOT_YET_AVAILABLE : STR_NAUSEA_RATING;
                    drawText(rt, screenCoords, stringId, ft);
                    screenCoords.y += 2 * kListRowHeight;

                    // Horizontal rule
                    Rectangle::fillInset(
                        rt, { screenCoords - ScreenCoordsXY{ 0, 6 }, screenCoords + ScreenCoordsXY{ 303, -5 } }, colours[1],
                        Rectangle::BorderStyle::inset);

                    if (!ride->flags.has(RideFlag::noRawStats))
                    {
                        if (ride->getRideTypeDescriptor().specialType == RtdSpecialType::miniGolf)
                        {
                            // Holes
                            ft = Formatter();
                            ft.Add<uint16_t>(ride->numHoles);
                            drawText(rt, screenCoords, STR_HOLES, ft);
                            screenCoords.y += kListRowHeight;
                        }
                        else
                        {
                            // Max speed
                            ft = Formatter();
                            ft.Add<int32_t>(ToHumanReadableSpeed(ride->maxSpeed));
                            drawText(rt, screenCoords, STR_MAX_SPEED, ft);
                            screenCoords.y += kListRowHeight;

                            // Average speed
                            ft = Formatter();
                            ft.Add<int32_t>(ToHumanReadableSpeed(ride->averageSpeed));
                            drawText(rt, screenCoords, STR_AVERAGE_SPEED, ft);
                            screenCoords.y += kListRowHeight;

                            // Ride time
                            ft = Formatter();
                            int32_t numTimes = 0;
                            // TODO: STR_RIDE_TIME only takes up to 4 stations modify to take more
                            // also if modified may need to be split into multiple format strings
                            // as formatter cannot take more than 256 bytes
                            for (int32_t i = 0; i < std::min<int32_t>(ride->numStations, 4); i++)
                            {
                                StationIndex stationIndex = StationIndex::FromUnderlying(numTimes);
                                auto time = ride->getStation(stationIndex).segmentTime;
                                if (time != 0)
                                {
                                    ft.Add<uint16_t>(STR_RIDE_TIME_ENTRY_WITH_SEPARATOR);
                                    ft.Add<uint16_t>(time);
                                    numTimes++;
                                }
                            }
                            if (numTimes == 0)
                            {
                                ft.Add<uint16_t>(STR_RIDE_TIME_ENTRY);
                                ft.Add<uint16_t>(0);
                                numTimes++;
                            }
                            else
                            {
                                // sadly, STR_RIDE_TIME_ENTRY_WITH_SEPARATOR are defined with the separator AFTER an entry
                                // therefore we set the last entry to use the no-separator format now, post-format
                                ft.Rewind();
                                ft.Increment((numTimes - 1) * 4);
                                ft.Add<uint16_t>(STR_RIDE_TIME_ENTRY);
                            }
                            ft.Rewind();
                            ft.Increment(numTimes * 4);
                            ft.Add<uint16_t>(0);
                            ft.Add<uint16_t>(0);
                            ft.Add<uint16_t>(0);
                            ft.Add<uint16_t>(0);
                            drawTextEllipsised(rt, screenCoords, 308, STR_RIDE_TIME, ft);
                            screenCoords.y += kListRowHeight;
                        }

                        // Ride length
                        ft = Formatter();
                        int32_t numLengths = 0;
                        // TODO: see above STR_RIDE_LENGTH is also only able to display max 4
                        for (int32_t i = 0; i < std::min<int32_t>(ride->numStations, 4); i++)
                        {
                            StationIndex stationIndex = StationIndex::FromUnderlying(i);
                            auto length = ride->getStation(stationIndex).segmentLength;
                            if (length != 0)
                            {
                                length >>= 16;
                                ft.Add<StringId>(STR_RIDE_LENGTH_ENTRY_WITH_SEPARATOR);
                                ft.Add<uint16_t>(length & 0xFFFF);
                                numLengths++;
                            }
                        }
                        if (numLengths == 0)
                        {
                            ft.Add<StringId>(STR_RIDE_LENGTH_ENTRY);
                            ft.Add<uint16_t>(0);
                            numLengths++;
                        }
                        else
                        {
                            // sadly, STR_RIDE_LENGTH_ENTRY_WITH_SEPARATOR are defined with the separator AFTER an entry
                            // therefore we set the last entry to use the no-separator format now, post-format
                            ft.Rewind();
                            ft.Increment((numLengths - 1) * 4);
                            ft.Add<StringId>(STR_RIDE_LENGTH_ENTRY);
                        }
                        ft.Rewind();
                        ft.Increment(numLengths * 4);
                        ft.Add<uint16_t>(0);
                        ft.Add<uint16_t>(0);
                        ft.Add<uint16_t>(0);
                        ft.Add<uint16_t>(0);
                        drawTextEllipsised(rt, screenCoords, 308, STR_RIDE_LENGTH, ft);

                        screenCoords.y += kListRowHeight;

                        if (ride->getRideTypeDescriptor().flags.has(RtdFlag::hasGForces))
                        {
                            // Max. positive vertical G's
                            stringId = STR_MAX_POSITIVE_VERTICAL_G;
                            ft = Formatter();
                            ft.Add<fixed16_2dp>(ride->maxPositiveVerticalG);
                            drawText(rt, screenCoords, stringId, ft);
                            screenCoords.y += kListRowHeight;

                            // Max. negative vertical G's
                            stringId = STR_MAX_NEGATIVE_VERTICAL_G;
                            ft = Formatter();
                            ft.Add<int32_t>(ride->maxNegativeVerticalG);
                            drawText(rt, screenCoords, stringId, ft);
                            screenCoords.y += kListRowHeight;

                            // Max lateral G's
                            stringId = ride->maxLateralG > kRideGForcesRedLateral ? STR_MAX_LATERAL_G_RED : STR_MAX_LATERAL_G;
                            ft = Formatter();
                            ft.Add<fixed16_2dp>(ride->maxLateralG);
                            drawText(rt, screenCoords, stringId, ft);
                            screenCoords.y += kListRowHeight;

                            // Total 'air' time
                            ft = Formatter();
                            ft.Add<fixed32_2dp>(ToHumanReadableAirTime(ride->totalAirTime));
                            drawText(rt, screenCoords, STR_TOTAL_AIR_TIME, ft);
                            screenCoords.y += kListRowHeight;
                        }

                        if (ride->getRideTypeDescriptor().flags.has(RtdFlag::hasDrops))
                        {
                            ft = Formatter();
                            ft.Add<uint16_t>(ride->numDrops);
                            drawText(rt, screenCoords, STR_DROPS, ft);
                            screenCoords.y += kListRowHeight;

                            // Highest drop height
                            auto highestDropHeight = (ride->highestDropHeight * 3) / 4;
                            ft = Formatter();
                            ft.Add<int32_t>(highestDropHeight);
                            drawText(rt, screenCoords, STR_HIGHEST_DROP_HEIGHT, ft);
                            screenCoords.y += kListRowHeight;
                        }

                        if (ride->getRideTypeDescriptor().specialType != RtdSpecialType::miniGolf)
                        {
                            // Inversions
                            if (ride->numInversions != 0)
                            {
                                ft = Formatter();
                                ft.Add<uint16_t>(ride->numInversions);
                                drawText(rt, screenCoords, STR_INVERSIONS, ft);
                                screenCoords.y += kListRowHeight;
                            }
                        }
                    }
                }
                else
                {
                    drawText(rt, screenCoords, STR_NO_TEST_RESULTS_YET);
                }
            }
        }

#pragma endregion

#pragma region Graphs

        enum
        {
            GRAPH_VELOCITY,
            GRAPH_ALTITUDE,
            GRAPH_VERTICAL,
            GRAPH_LATERAL
        };

        void SetGraph(int32_t type)
        {
            if (listInformationType == type)
            {
                _autoScrollGraph = !_autoScrollGraph;
            }
            else
            {
                listInformationType = type;
            }
            invalidate();
        }

        void GraphsOnMouseUp(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
            }
        }

        void GraphsResize()
        {
            WindowSetResize(*this, { kMinimumWindowWidth, 182 }, { kMaxWindowSize.width, 450 });
        }

        void GraphsOnMouseDown(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_GRAPH_VELOCITY:
                    SetGraph(GRAPH_VELOCITY);
                    break;
                case WIDX_GRAPH_ALTITUDE:
                    SetGraph(GRAPH_ALTITUDE);
                    break;
                case WIDX_GRAPH_VERTICAL:
                    SetGraph(GRAPH_VERTICAL);
                    break;
                case WIDX_GRAPH_LATERAL:
                    SetGraph(GRAPH_LATERAL);
                    break;
            }
        }

        void GraphsUpdate()
        {
            Widget* widget;
            int32_t x;

            currentFrame++;
            onPrepareDraw();
            invalidateWidget(WIDX_TAB_8);
            onPrepareDraw();
            invalidateWidget(WIDX_GRAPH);

            widget = &widgets[WIDX_GRAPH];
            x = scrolls[0].contentOffsetX;
            if (_autoScrollGraph)
            {
                auto ride = GetRide(rideId);
                if (ride != nullptr)
                {
                    RideMeasurement* measurement{};
                    std::tie(measurement, std::ignore) = ride->getMeasurement();
                    x = measurement == nullptr ? 0 : measurement->current_item - (((widget->width() - 1) / 4) * 3);
                }
            }

            scrolls[0].contentOffsetX = std::clamp(x, 0, scrolls[0].contentWidth - (widget->width() - 3));
            widgetScrollUpdateThumbs(*this, WIDX_GRAPH);
        }

        ScreenSize GraphsScrollGetSize(int32_t scrollIndex)
        {
            onPrepareDraw();

            ScreenSize size{};
            // Set minimum size
            size.width = widgets[WIDX_GRAPH].width() - 3;

            // Get measurement size
            auto ride = GetRide(rideId);
            if (ride != nullptr)
            {
                RideMeasurement* measurement{};
                std::tie(measurement, std::ignore) = ride->getMeasurement();
                if (measurement != nullptr)
                {
                    size.width = std::max<int32_t>(size.width, measurement->num_items);
                }
            }
            return size;
        }

        void GraphsOnScrollSelect(int32_t scrollIndex, int32_t scrollAreaType)
        {
            _autoScrollGraph = false;
        }

        StringWithArgs GraphsTooltip(const WidgetIndex widgetIndex, const StringId fallback)
        {
            if (widgetIndex == WIDX_GRAPH)
            {
                auto ride = GetRide(rideId);
                if (ride != nullptr)
                {
                    auto [measurement, message] = ride->getMeasurement();
                    if (measurement != nullptr && measurement->flags.has(RideMeasurementFlag::running))
                    {
                        auto ft = Formatter();
                        ft.Increment(2);
                        ft.Add<StringId>(GetRideComponentName(ride->getRideTypeDescriptor().NameConvention.vehicle).number);
                        ft.Add<uint16_t>(measurement->vehicle_index + 1);
                        return { fallback, ft };
                    }

                    return message;
                }
            }
            else
            {
                return { kStringIdNone, {} };
            }
            return { fallback, {} };
        }

        void GraphsOnPrepareDraw()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            // Set pressed graph button type
            widgetSetPressedExclusive(
                *this, { WIDX_GRAPH_VELOCITY, WIDX_GRAPH_ALTITUDE, WIDX_GRAPH_VERTICAL, WIDX_GRAPH_LATERAL },
                WIDX_GRAPH_VELOCITY + listInformationType);

            // Hide graph buttons that are not applicable
            const bool hasGForces = ride->getRideTypeDescriptor().flags.has(RtdFlag::hasGForces);
            widgets[WIDX_GRAPH_VERTICAL].setVisible(hasGForces);
            widgets[WIDX_GRAPH_LATERAL].setVisible(hasGForces);

            // Anchor graph widget
            auto x = width - 4;
            auto y = height - kButtonFaceHeight - 8;

            widgets[WIDX_GRAPH].right = x;
            widgets[WIDX_GRAPH].bottom = y;
            y += 3;
            widgets[WIDX_GRAPH_VELOCITY].top = y;
            widgets[WIDX_GRAPH_ALTITUDE].top = y;
            widgets[WIDX_GRAPH_VERTICAL].top = y;
            widgets[WIDX_GRAPH_LATERAL].top = y;
            y += kButtonFaceHeight + 1;
            widgets[WIDX_GRAPH_VELOCITY].bottom = y;
            widgets[WIDX_GRAPH_ALTITUDE].bottom = y;
            widgets[WIDX_GRAPH_VERTICAL].bottom = y;
            widgets[WIDX_GRAPH_LATERAL].bottom = y;

            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);
        }

        void GraphsOnDraw(RenderTarget& rt)
        {
            drawWidgets(rt);
            drawTabImages(rt);
        }

        void GraphsOnScrollDraw(RenderTarget& rt, int32_t scrollIndex)
        {
            GfxClear(rt, getColourMap(Drawing::Colour::saturatedGreen).darker);

            auto widget = &widgets[WIDX_GRAPH];
            auto ride = GetRide(rideId);
            if (ride == nullptr)
            {
                return;
            }

            auto [measurement, message] = ride->getMeasurement();

            if (measurement == nullptr)
            {
                // No measurement message
                ScreenCoordsXY stringCoords(widget->width() / 2, widget->height() / 2 - 5);
                int32_t txtWidth = widget->width() - 3;
                drawTextWrapped(rt, stringCoords, txtWidth, message.str, message.args, { TextAlignment::centre });
                return;
            }

            // Vertical grid lines
            const auto lightColour = getColourMap(Drawing::Colour::saturatedGreen).midLight;
            const auto darkColour = getColourMap(Drawing::Colour::saturatedGreen).midDark;

            int32_t time = 0;
            for (int32_t x = 0; x < rt.x + rt.width; x += 80)
            {
                if (x + 80 >= rt.x)
                {
                    auto coord1 = ScreenCoordsXY{ x, rt.y };
                    auto coord2 = ScreenCoordsXY{ x, rt.y + rt.height - 1 };
                    Rectangle::fill(rt, { coord1, coord2 }, lightColour);
                    Rectangle::fill(rt, { coord1 + ScreenCoordsXY{ 16, 0 }, coord2 + ScreenCoordsXY{ 16, 0 } }, darkColour);
                    Rectangle::fill(rt, { coord1 + ScreenCoordsXY{ 32, 0 }, coord2 + ScreenCoordsXY{ 32, 0 } }, darkColour);
                    Rectangle::fill(rt, { coord1 + ScreenCoordsXY{ 48, 0 }, coord2 + ScreenCoordsXY{ 48, 0 } }, darkColour);
                    Rectangle::fill(rt, { coord1 + ScreenCoordsXY{ 64, 0 }, coord2 + ScreenCoordsXY{ 64, 0 } }, darkColour);
                }
                time += 5;
            }

            // Horizontal grid lines
            int32_t listType = listInformationType;
            int16_t yUnit = GraphsYAxisDetails[listType].unit;
            StringId stringID = GraphsYAxisDetails[listType].label;
            int16_t yUnitInterval = GraphsYAxisDetails[listType].unit_interval;
            int16_t yInterval = GraphsYAxisDetails[listType].interval;

            // Scale modifier
            if (listType == GRAPH_ALTITUDE)
            {
                yUnit -= kMapBaseZ * 3;
            }

            for (int32_t y = widget->height() - 14; y >= 8; y -= yInterval, yUnit += yUnitInterval)
            {
                // Minor / major line
                auto colour = yUnit == 0 ? lightColour : darkColour;
                Rectangle::fill(rt, { { rt.x, y }, { rt.x + rt.width - 1, y } }, colour);

                int16_t scaled_yUnit = yUnit;
                // Scale modifier
                if (listType == GRAPH_ALTITUDE)
                    scaled_yUnit /= 2;

                auto ft = Formatter();
                ft.Add<int16_t>(scaled_yUnit);

                drawText(rt, { scrolls[0].contentOffsetX + 1, y - 4 }, stringID, ft, { FontStyle::small });
            }

            // Time marks
            time = 0;
            for (int32_t x = 0; x < rt.x + rt.width; x += 80)
            {
                auto ft = Formatter();
                ft.Add<int32_t>(time);
                if (x + 80 >= rt.x)
                    drawText(rt, { x + 2, 1 }, STR_RIDE_STATS_TIME, ft, { FontStyle::small });
                time += 5;
            }

            // Plot
            int32_t x = rt.x;
            int32_t firstPoint, secondPoint;
            // Uses the force limits (used to draw extreme G's in red on measurement tab) to determine if line should be drawn
            // red.
            int32_t intensityThresholdPositive = 0;
            int32_t intensityThresholdNegative = 0;
            for (int32_t graphWidth = 0; graphWidth < rt.width; graphWidth++, x++)
            {
                if (x < 0 || x >= measurement->num_items - 1)
                    continue;

                constexpr int32_t VerticalGraphHeightOffset = 39;
                constexpr int32_t LateralGraphHeightOffset = 52;

                switch (listType)
                {
                    case GRAPH_VELOCITY:
                        firstPoint = measurement->velocity[x] / 2;
                        secondPoint = measurement->velocity[x + 1] / 2;
                        break;
                    case GRAPH_ALTITUDE:
                        firstPoint = measurement->altitude[x];
                        secondPoint = measurement->altitude[x + 1];
                        break;
                    case GRAPH_VERTICAL:
                        firstPoint = measurement->vertical[x] + VerticalGraphHeightOffset;
                        secondPoint = measurement->vertical[x + 1] + VerticalGraphHeightOffset;
                        break;
                    case GRAPH_LATERAL:
                        firstPoint = measurement->lateral[x] + LateralGraphHeightOffset;
                        secondPoint = measurement->lateral[x + 1] + LateralGraphHeightOffset;
                        intensityThresholdPositive = (kRideGForcesRedLateral / 8) + LateralGraphHeightOffset;
                        intensityThresholdNegative = -(kRideGForcesRedLateral / 8) + LateralGraphHeightOffset;
                        break;
                    default:
                        LOG_ERROR("Wrong graph type %d", listType);
                        firstPoint = secondPoint = 0;
                        break;
                }

                // Adjust line to match graph widget position.
                firstPoint = widget->height() - firstPoint - 14;
                secondPoint = widget->height() - secondPoint - 14;
                if (firstPoint > secondPoint)
                {
                    std::swap(firstPoint, secondPoint);
                }

                // Adjust threshold line position as well
                if (listType == GRAPH_VERTICAL || listType == GRAPH_LATERAL)
                {
                    intensityThresholdPositive = widget->height() - intensityThresholdPositive - 14;
                    intensityThresholdNegative = widget->height() - intensityThresholdNegative - 14;
                }

                const bool previousMeasurement = x > measurement->current_item;

                // Draw the current line in grey.
                Rectangle::fill(
                    rt, { { x, firstPoint }, { x, secondPoint } },
                    previousMeasurement ? PaletteIndex::pi17 : PaletteIndex::pi21);

                // Draw red over extreme values (if supported by graph type).
                if (listType == GRAPH_LATERAL)
                {
                    const auto redLineColour = previousMeasurement ? PaletteIndex::pi171 : PaletteIndex::pi173;

                    // Line exceeds negative threshold (at bottom of graph).
                    if (secondPoint >= intensityThresholdNegative)
                    {
                        const auto redLineTop = ScreenCoordsXY{ x, std::max(firstPoint, intensityThresholdNegative) };
                        const auto redLineBottom = ScreenCoordsXY{ x, std::max(secondPoint, intensityThresholdNegative) };
                        Rectangle::fill(rt, { redLineTop, redLineBottom }, redLineColour);
                    }

                    // Line exceeds positive threshold (at top of graph).
                    if (listType == GRAPH_LATERAL && firstPoint < intensityThresholdPositive)
                    {
                        const auto redLineTop = ScreenCoordsXY{ x, std::min(firstPoint, intensityThresholdPositive) };
                        const auto redLineBottom = ScreenCoordsXY{ x, std::min(secondPoint, intensityThresholdPositive) };
                        Rectangle::fill(rt, { redLineTop, redLineBottom }, redLineColour);
                    }
                }
            }
        }

#pragma endregion

#pragma region Income

        static void UpdateSamePriceThroughoutFlags(ShopItem shop_item)
        {
            const auto& gameState = getGameState();
            const auto existingFlags = ShopItems(gameState.park.samePriceThroughoutPark);

            auto newFlags = existingFlags;
            if (GetShopItemDescriptor(shop_item).IsPhoto())
            {
                if (existingFlags.has(shop_item))
                    newFlags.unset(ShopItem::photo, ShopItem::photo2, ShopItem::photo3, ShopItem::photo4);
                else
                    newFlags.set(ShopItem::photo, ShopItem::photo2, ShopItem::photo3, ShopItem::photo4);
            }
            else
            {
                newFlags.flip(shop_item);
            }

            auto parkSetParameter = GameActions::ParkSetParameterAction(
                GameActions::ParkParameter::samePriceInPark, newFlags.holder);
            GameActions::Execute(&parkSetParameter, getGameState());
        }

        void IncomeTogglePrimaryPrice()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            ShopItem shopItem;
            const auto& rtd = ride->getRideTypeDescriptor();
            if (rtd.specialType == RtdSpecialType::toilet)
            {
                shopItem = ShopItem::admission;
            }
            else
            {
                auto rideEntry = GetRideEntryByIndex(ride->subtype);
                if (rideEntry != nullptr)
                {
                    shopItem = rideEntry->shop_item[0];
                    if (shopItem == ShopItem::none)
                        return;
                }
                else
                {
                    return;
                }
            }

            UpdateSamePriceThroughoutFlags(shopItem);

            auto rideSetPriceAction = GameActions::RideSetPriceAction(rideId, ride->price[0], true);
            GameActions::Execute(&rideSetPriceAction, getGameState());
        }

        void IncomeToggleSecondaryPrice()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = GetRideEntryByIndex(ride->subtype);
            if (rideEntry == nullptr)
                return;

            auto shop_item = rideEntry->shop_item[1];
            if (shop_item == ShopItem::none)
                shop_item = ride->getRideTypeDescriptor().PhotoItem;

            UpdateSamePriceThroughoutFlags(shop_item);

            auto rideSetPriceAction = GameActions::RideSetPriceAction(rideId, ride->price[1], false);
            GameActions::Execute(&rideSetPriceAction, getGameState());
        }

        void IncomeSetPrimaryPrice(money64 price)
        {
            auto rideSetPriceAction = GameActions::RideSetPriceAction(rideId, price, true);
            GameActions::Execute(&rideSetPriceAction, getGameState());
        }

        void IncomeIncreasePrimaryPrice()
        {
            if (!IncomeCanModifyPrimaryPrice())
                return;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto price = ride->price[0];
            if (price < kRideMaxPrice)
                price++;

            IncomeSetPrimaryPrice(price);
        }

        void IncomeDecreasePrimaryPrice()
        {
            if (!IncomeCanModifyPrimaryPrice())
                return;

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto price = ride->price[0];
            if (price > kRideMinPrice)
                price--;

            IncomeSetPrimaryPrice(price);
        }

        money64 IncomeGetSecondaryPrice()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return 0;

            return ride->price[1];
        }

        void IncomeSetSecondaryPrice(money64 price)
        {
            auto rideSetPriceAction = GameActions::RideSetPriceAction(rideId, price, false);
            GameActions::Execute(&rideSetPriceAction, getGameState());
        }

        bool IncomeCanModifyPrimaryPrice()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return false;

            auto rideEntry = ride->getRideEntry();
            const auto& rtd = ride->getRideTypeDescriptor();

            auto& park = getGameState().park;

            return Park::RidePricesUnlocked(park) || rtd.specialType == RtdSpecialType::toilet
                || (rideEntry != nullptr && rideEntry->shop_item[0] != ShopItem::none);
        }

        void IncomeIncreaseSecondaryPrice()
        {
            auto price = IncomeGetSecondaryPrice();

            if (price < kRideMaxPrice)
                price++;

            IncomeSetSecondaryPrice(price);
        }

        void IncomeDecreaseSecondaryPrice()
        {
            auto price = IncomeGetSecondaryPrice();

            if (price > 0.00_GBP)
                price--;

            IncomeSetSecondaryPrice(price);
        }

        void IncomeOnMouseUp(WidgetIndex widgetIndex)
        {
            utf8 _moneyInputText[kMoneyStringMaxlength] = {};

            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
                case WIDX_PRIMARY_PRICE:
                {
                    if (!IncomeCanModifyPrimaryPrice())
                        return;

                    auto ride = GetRide(rideId);
                    if (ride != nullptr)
                    {
                        MoneyToString(ride->price[0], _moneyInputText, kMoneyStringMaxlength, true);
                        WindowTextInputRawOpen(
                            this, WIDX_PRIMARY_PRICE, STR_ENTER_NEW_VALUE, STR_ENTER_NEW_VALUE, {}, _moneyInputText,
                            kMoneyStringMaxlength);
                    }
                    break;
                }
                case WIDX_PRIMARY_PRICE_SAME_THROUGHOUT_PARK:
                    IncomeTogglePrimaryPrice();
                    break;
                case WIDX_SECONDARY_PRICE:
                {
                    auto price64 = IncomeGetSecondaryPrice();

                    MoneyToString(price64, _moneyInputText, kMoneyStringMaxlength, true);
                    WindowTextInputRawOpen(
                        this, WIDX_SECONDARY_PRICE, STR_ENTER_NEW_VALUE, STR_ENTER_NEW_VALUE, {}, _moneyInputText,
                        kMoneyStringMaxlength);
                }
                break;
                case WIDX_SECONDARY_PRICE_SAME_THROUGHOUT_PARK:
                    IncomeToggleSecondaryPrice();
                    break;
            }
        }

        void IncomeResize()
        {
            auto newHeight = 194;
            WindowSetResize(*this, { kMinimumWindowWidth, newHeight }, { kMinimumWindowWidth, newHeight });
        }

        void IncomeOnMouseDown(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_PRIMARY_PRICE_INCREASE:
                    IncomeIncreasePrimaryPrice();
                    break;
                case WIDX_PRIMARY_PRICE_DECREASE:
                    IncomeDecreasePrimaryPrice();
                    break;
                case WIDX_SECONDARY_PRICE_INCREASE:
                    IncomeIncreaseSecondaryPrice();
                    break;
                case WIDX_SECONDARY_PRICE_DECREASE:
                    IncomeDecreaseSecondaryPrice();
                    break;
            }
        }

        void IncomeUpdate()
        {
            currentFrame++;
            onPrepareDraw();
            invalidateWidget(WIDX_TAB_9);

            auto ride = GetRide(rideId);
            if (ride != nullptr && ride->windowInvalidateFlags.has(RideInvalidateFlag::income))
            {
                ride->windowInvalidateFlags.unset(RideInvalidateFlag::income);
                invalidate();
            }
        }

        void IncomeOnTextInput(WidgetIndex widgetIndex, std::string_view text)
        {
            if ((widgetIndex != WIDX_PRIMARY_PRICE && widgetIndex != WIDX_SECONDARY_PRICE) || text.empty())
                return;

            std::string strText{ text };
            money64 price = StringToMoney(strText.c_str());
            if (price == kMoney64Undefined)
            {
                return;
            }

            price = std::clamp(price, kRideMinPrice, kRideMaxPrice);

            if (widgetIndex == WIDX_PRIMARY_PRICE)
            {
                IncomeSetPrimaryPrice(price);
            }
            else
            {
                IncomeSetSecondaryPrice(price);
            }
        }

        void IncomeOnPrepareDraw()
        {
            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return;

            // Primary item
            setWidgetPressed(WIDX_PRIMARY_PRICE_SAME_THROUGHOUT_PARK, false);

            widgets[WIDX_PRIMARY_PRICE_LABEL].tooltip = kStringIdNone;
            widgets[WIDX_PRIMARY_PRICE].tooltip = kStringIdNone;

            auto& park = getGameState().park;

            // If ride prices are locked, do not allow setting the price, unless we're dealing with a shop or toilet.
            const auto& rtd = ride->getRideTypeDescriptor();
            const bool primaryPriceLocked = !Park::RidePricesUnlocked(park) && rideEntry->shop_item[0] == ShopItem::none
                && rtd.specialType != RtdSpecialType::toilet;
            setWidgetDisabled(WIDX_PRIMARY_PRICE, primaryPriceLocked);
            if (primaryPriceLocked)
            {
                widgets[WIDX_PRIMARY_PRICE_LABEL].tooltip = STR_RIDE_INCOME_ADMISSION_PAY_FOR_ENTRY_TIP;
                widgets[WIDX_PRIMARY_PRICE].tooltip = STR_RIDE_INCOME_ADMISSION_PAY_FOR_ENTRY_TIP;
            }

            widgets[WIDX_PRIMARY_PRICE_LABEL].text = STR_RIDE_INCOME_ADMISSION_PRICE;
            widgets[WIDX_SECONDARY_PRICE_LABEL].text = STR_SHOP_ITEM_PRICE_LABEL_ON_RIDE_PHOTO;
            widgets[WIDX_PRIMARY_PRICE_SAME_THROUGHOUT_PARK].setHidden();

            auto ridePrimaryPrice = RideGetPrice(*ride);
            if (ridePrimaryPrice == 0)
            {
                widgets[WIDX_PRIMARY_PRICE].setString(STR_FREE);
            }
            else
            {
                _spinnerCaption0 = FormatStringID(STR_CURRENCY2DP, ridePrimaryPrice);
                widgets[WIDX_PRIMARY_PRICE].setString(_spinnerCaption0.c_str());
            }

            ShopItem primaryItem = ShopItem::admission;
            if (rtd.specialType == RtdSpecialType::toilet || ((primaryItem = rideEntry->shop_item[0]) != ShopItem::none))
            {
                widgets[WIDX_PRIMARY_PRICE_SAME_THROUGHOUT_PARK].setVisible();

                if (ShopItemHasCommonPrice(primaryItem))
                    setWidgetPressed(WIDX_PRIMARY_PRICE_SAME_THROUGHOUT_PARK, true);

                widgets[WIDX_PRIMARY_PRICE_LABEL].text = GetShopItemDescriptor(primaryItem).Naming.PriceLabel;
            }

            // Get secondary item
            auto secondaryItem = ride->getRideTypeDescriptor().PhotoItem;
            if (!ride->flags.has(RideFlag::onRidePhoto))
            {
                if ((secondaryItem = rideEntry->shop_item[1]) != ShopItem::none)
                {
                    widgets[WIDX_SECONDARY_PRICE_LABEL].text = GetShopItemDescriptor(secondaryItem).Naming.PriceLabel;
                }
            }

            const bool hasSecondaryItem = secondaryItem != ShopItem::none;
            widgets[WIDX_SECONDARY_PRICE_LABEL].setVisible(hasSecondaryItem);
            widgets[WIDX_SECONDARY_PRICE].setVisible(hasSecondaryItem);
            widgets[WIDX_SECONDARY_PRICE_INCREASE].setVisible(hasSecondaryItem);
            widgets[WIDX_SECONDARY_PRICE_DECREASE].setVisible(hasSecondaryItem);
            widgets[WIDX_SECONDARY_PRICE_SAME_THROUGHOUT_PARK].setVisible(hasSecondaryItem);

            if (hasSecondaryItem)
            {
                // Set same price throughout park checkbox
                setWidgetPressed(WIDX_SECONDARY_PRICE_SAME_THROUGHOUT_PARK, ShopItemHasCommonPrice(secondaryItem));

                // Set secondary item price
                if (ride->price[1] == 0)
                {
                    widgets[WIDX_SECONDARY_PRICE].setString(STR_FREE);
                }
                else
                {
                    _spinnerCaption1 = FormatStringID(STR_CURRENCY2DP, ride->price[1]);
                    widgets[WIDX_SECONDARY_PRICE].setString(_spinnerCaption1.c_str());
                }
            }

            WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);
        }

        void IncomeOnDraw(RenderTarget& rt)
        {
            StringId stringId;
            money64 profit;
            ShopItem primaryItem, secondaryItem;

            drawWidgets(rt);
            drawTabImages(rt);

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto rideEntry = ride->getRideEntry();
            if (rideEntry == nullptr)
                return;

            auto screenCoords = windowPos
                + ScreenCoordsXY{ widgets[WIDX_PAGE_BACKGROUND].left + 4, widgets[WIDX_PAGE_BACKGROUND].top + 33 };

            // Primary item profit / loss per item sold
            primaryItem = rideEntry->shop_item[0];
            if (primaryItem != ShopItem::none)
            {
                profit = ride->price[0];

                stringId = STR_PROFIT_PER_ITEM_SOLD;
                profit -= GetShopItemDescriptor(primaryItem).Cost;
                if (profit < 0)
                {
                    profit *= -1;
                    stringId = STR_LOSS_PER_ITEM_SOLD;
                }

                auto ft = Formatter();
                ft.Add<money64>(profit);

                drawText(rt, screenCoords, stringId, ft);
            }
            screenCoords.y += 44;

            // Secondary item profit / loss per item sold
            secondaryItem = ride->getRideTypeDescriptor().PhotoItem;
            if (!ride->flags.has(RideFlag::onRidePhoto))
                secondaryItem = rideEntry->shop_item[1];

            if (secondaryItem != ShopItem::none)
            {
                profit = ride->price[1];

                stringId = STR_PROFIT_PER_ITEM_SOLD;
                profit -= GetShopItemDescriptor(secondaryItem).Cost;
                if (profit < 0)
                {
                    profit *= -1;
                    stringId = STR_LOSS_PER_ITEM_SOLD;
                }

                auto ft = Formatter();
                ft.Add<money64>(profit);

                drawText(rt, screenCoords, stringId, ft);
            }
            screenCoords.y += 18;

            // Income per hour
            if (ride->incomePerHour != kMoney64Undefined)
            {
                auto ft = Formatter();
                ft.Add<money64>(ride->incomePerHour);

                drawText(rt, screenCoords, STR_INCOME_PER_HOUR, ft);
                screenCoords.y += kListRowHeight;
            }

            // Running cost per hour
            money64 costPerHour = ride->upkeepCost * 16;
            stringId = ride->upkeepCost == kMoney64Undefined ? STR_RUNNING_COST_UNKNOWN : STR_RUNNING_COST_PER_HOUR;
            auto ft = Formatter();
            ft.Add<money64>(costPerHour);
            drawText(rt, screenCoords, stringId, ft);
            screenCoords.y += kListRowHeight;

            // Profit per hour
            if (ride->profit != kMoney64Undefined)
            {
                ft = Formatter();
                ft.Add<money64>(ride->profit);
                drawText(rt, screenCoords, STR_PROFIT_PER_HOUR, ft);
                screenCoords.y += kListRowHeight;
            }
            screenCoords.y += 5;

            // Total profit
            ft = Formatter();
            ft.Add<money64>(ride->totalProfit);
            drawText(rt, screenCoords, STR_TOTAL_PROFIT, ft);
        }

#pragma endregion

#pragma region Customer

        void CustomerOnMouseUp(WidgetIndex widgetIndex)
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    return;
                case WIDX_TAB_1:
                case WIDX_TAB_2:
                case WIDX_TAB_3:
                case WIDX_TAB_4:
                case WIDX_TAB_5:
                case WIDX_TAB_6:
                case WIDX_TAB_7:
                case WIDX_TAB_8:
                case WIDX_TAB_9:
                case WIDX_TAB_10:
                    setPage(widgetIndex - WIDX_TAB_1);
                    break;
                case WIDX_SHOW_GUESTS_THOUGHTS:
                {
                    auto intent = Intent(WindowClass::guestList);
                    intent.PutExtra(
                        INTENT_EXTRA_GUEST_LIST_FILTER, static_cast<int32_t>(GuestListFilterType::guestsThinkingAboutRide));
                    intent.PutExtra(INTENT_EXTRA_RIDE_ID, number);
                    ContextOpenIntent(&intent);
                    break;
                }
                case WIDX_SHOW_GUESTS_ON_RIDE:
                {
                    auto intent = Intent(WindowClass::guestList);
                    intent.PutExtra(INTENT_EXTRA_GUEST_LIST_FILTER, static_cast<int32_t>(GuestListFilterType::guestsOnRide));
                    intent.PutExtra(INTENT_EXTRA_RIDE_ID, number);
                    ContextOpenIntent(&intent);
                    break;
                }
                case WIDX_SHOW_GUESTS_QUEUING:
                {
                    auto intent = Intent(WindowClass::guestList);
                    intent.PutExtra(INTENT_EXTRA_GUEST_LIST_FILTER, static_cast<int32_t>(GuestListFilterType::guestsInQueue));
                    intent.PutExtra(INTENT_EXTRA_RIDE_ID, number);
                    ContextOpenIntent(&intent);
                    break;
                }
            }
        }

        void CustomerResize()
        {
            flags |= WindowFlag::resizable;
            WindowSetResize(*this, { kMinimumWindowWidth, 163 }, { kMinimumWindowWidth, 163 });
        }

        void CustomerUpdate()
        {
            pickedPeepFrame++;
            if (pickedPeepFrame >= 24)
                pickedPeepFrame = 0;

            onPrepareDraw();
            invalidateWidget(WIDX_TAB_10);

            auto ride = GetRide(rideId);
            if (ride != nullptr && ride->windowInvalidateFlags.has(RideInvalidateFlag::customers))
            {
                ride->windowInvalidateFlags.unset(RideInvalidateFlag::customers);
                invalidate();
            }
        }

        void CustomerOnPrepareDraw()
        {
            auto ride = GetRide(rideId);
            if (ride != nullptr)
            {
                widgets[WIDX_SHOW_GUESTS_THOUGHTS].setVisible();

                const bool isShopOrFacility = ride->getRideTypeDescriptor().flags.has(RtdFlag::isShopOrFacility);
                widgets[WIDX_SHOW_GUESTS_ON_RIDE].setHidden(isShopOrFacility);
                widgets[WIDX_SHOW_GUESTS_QUEUING].setHidden(isShopOrFacility);

                WindowAlignTabs(this, WIDX_TAB_1, WIDX_TAB_10);
            }
        }

        void CustomerOnDraw(RenderTarget& rt)
        {
            ShopItem shopItem;
            int16_t popularity, satisfaction, queueTime;
            StringId stringId;

            drawWidgets(rt);
            drawTabImages(rt);

            auto ride = GetRide(rideId);
            if (ride == nullptr)
                return;

            auto screenCoords = windowPos
                + ScreenCoordsXY{ widgets[WIDX_PAGE_BACKGROUND].left + 4, widgets[WIDX_PAGE_BACKGROUND].top + 4 };

            // Customers currently on ride
            if (ride->isRide())
            {
                auto ft = Formatter();
                ft.Add<int16_t>(ride->numRiders);
                drawText(rt, screenCoords, STR_CUSTOMERS_ON_RIDE, ft);
                screenCoords.y += kListRowHeight;
            }

            // Customers per hour
            auto ft = Formatter();
            ft.Add<int32_t>(RideCustomersPerHour(*ride));
            drawText(rt, screenCoords, STR_CUSTOMERS_PER_HOUR, ft);
            screenCoords.y += kListRowHeight;

            // Popularity
            popularity = ride->popularity;
            if (popularity == 255)
            {
                stringId = STR_POPULARITY_UNKNOWN;
            }
            else
            {
                stringId = STR_POPULARITY_PERCENT;
                popularity *= 4;
            }
            ft = Formatter();
            ft.Add<int16_t>(popularity);
            drawText(rt, screenCoords, stringId, ft);
            screenCoords.y += kListRowHeight;

            // Satisfaction
            satisfaction = ride->satisfaction;
            if (satisfaction == 255)
            {
                stringId = STR_SATISFACTION_UNKNOWN;
            }
            else
            {
                stringId = STR_SATISFACTION_PERCENT;
                satisfaction *= 5;
            }
            ft = Formatter();
            ft.Add<int16_t>(satisfaction);
            drawText(rt, screenCoords, stringId, ft);
            screenCoords.y += kListRowHeight;

            // Queue time
            if (ride->isRide())
            {
                queueTime = ride->getMaxQueueTime();
                stringId = queueTime == 1 ? STR_QUEUE_TIME_MINUTE : STR_QUEUE_TIME_MINUTES;
                ft = Formatter();
                ft.Add<int32_t>(queueTime);
                screenCoords.y += drawTextWrapped(rt, screenCoords, 308, stringId, ft, { TextAlignment::left });
                screenCoords.y += 5;
            }

            // Primary shop items sold
            shopItem = ride->getRideEntry()->shop_item[0];
            if (shopItem != ShopItem::none)
            {
                ft = Formatter();
                ft.Add<StringId>(GetShopItemDescriptor(shopItem).Naming.Plural);
                ft.Add<uint32_t>(ride->numPrimaryItemsSold);
                drawText(rt, screenCoords, STR_ITEMS_SOLD, ft);
                screenCoords.y += kListRowHeight;
            }

            // Secondary shop items sold / on-ride photos sold
            shopItem = ride->flags.has(RideFlag::onRidePhoto) ? ride->getRideTypeDescriptor().PhotoItem
                                                              : ride->getRideEntry()->shop_item[1];
            if (shopItem != ShopItem::none)
            {
                ft = Formatter();
                ft.Add<StringId>(GetShopItemDescriptor(shopItem).Naming.Plural);
                ft.Add<uint32_t>(ride->numSecondaryItemsSold);
                drawText(rt, screenCoords, STR_ITEMS_SOLD, ft);
                screenCoords.y += kListRowHeight;
            }

            // Total customers
            ft = Formatter();
            ft.Add<uint32_t>(ride->totalCustomers);
            drawText(rt, screenCoords, STR_TOTAL_CUSTOMERS, ft);
            screenCoords.y += kListRowHeight;

            // Guests favourite
            if (ride->isRide())
            {
                ft = Formatter();
                ft.Add<uint32_t>(ride->guestsFavourite);
                stringId = ride->guestsFavourite == 1 ? STR_FAVOURITE_RIDE_OF_GUEST : STR_FAVOURITE_RIDE_OF_GUESTS;
                drawText(rt, screenCoords, stringId, ft);
                screenCoords.y += kListRowHeight;
            }
            screenCoords.y += 2;

            // Age
            // If the ride has a build date that is in the future, show it as built this year.
            int16_t age = std::max(DateGetYear(ride->getAge()), 0);
            stringId = age == 0 ? STR_BUILT_THIS_YEAR : age == 1 ? STR_BUILT_LAST_YEAR : STR_BUILT_YEARS_AGO;
            ft = Formatter();
            ft.Add<int16_t>(age);
            drawText(rt, screenCoords, stringId, ft);
        }

#pragma endregion
    };

    /**
     *
     *  rct2: 0x006AEAB4
     */
    static RideWindow* WindowRideOpen(const Ride& ride)
    {
        auto* windowMgr = GetWindowManager();
        return windowMgr->Create<RideWindow>(
            WindowClass::ride, kWindowSize, { WindowFlag::higherContrastOnPress, WindowFlag::resizable }, ride);
    }

    /**
     *
     *  rct2: 0x006ACC28
     */
    WindowBase* RideMainOpen(const Ride& ride)
    {
        if (ride.type >= RIDE_TYPE_COUNT)
        {
            return nullptr;
        }

        auto* windowMgr = GetWindowManager();
        RideWindow* w = static_cast<RideWindow*>(windowMgr->BringToFrontByNumber(WindowClass::ride, ride.id.ToUnderlying()));
        if (w == nullptr)
        {
            w = WindowRideOpen(ride);
            w->setViewIndex(0);
        }
        else if (w->getViewIndex() >= (1 + ride.numTrains + ride.numStations))
        {
            w->setViewIndex(0);
        }

        if (isToolActive(w->classification, w->number))
        {
            ToolCancel();
        }

        if (w->page != WINDOW_RIDE_PAGE_MAIN)
        {
            w->setPage(WINDOW_RIDE_PAGE_MAIN);
        }

        w->onViewportRotate();
        return w;
    }

    /**
     *
     *  rct2: 0x006ACCCE
     */
    static WindowBase* WindowRideOpenStation(const Ride& ride, StationIndex stationIndex)
    {
        if (ride.type >= RIDE_TYPE_COUNT)
            return nullptr;

        if (ride.getRideTypeDescriptor().flags.has(RtdFlag::noVehicles))
            return RideMainOpen(ride);

        auto* windowMgr = GetWindowManager();
        auto* w = static_cast<RideWindow*>(windowMgr->BringToFrontByNumber(WindowClass::ride, ride.id.ToUnderlying()));
        if (w == nullptr)
        {
            w = WindowRideOpen(ride);
        }

        if (isToolActive(w->classification, w->number))
        {
            ToolCancel();
        }

        // View
        for (int32_t i = stationIndex.ToUnderlying(); i >= 0; i--)
        {
            if (ride.getStations()[i].start.isNull())
            {
                stationIndex = StationIndex::FromUnderlying(stationIndex.ToUnderlying() - 1);
            }
        }

        w->setViewIndex(1 + ride.numTrains + stationIndex.ToUnderlying());

        return w;
    }

    WindowBase* RideOpenTrack(TileElement* tileElement)
    {
        assert(tileElement != nullptr);
        auto rideIndex = tileElement->getRideIndex();
        if (!rideIndex.IsNull())
        {
            auto ride = GetRide(rideIndex);
            if (ride != nullptr)
            {
                const auto type = tileElement->getType();
                if (type == TileElementType::entrance)
                {
                    // Open ride window in station view
                    auto entranceElement = tileElement->asEntrance();
                    auto stationIndex = entranceElement->getStationIndex();
                    return WindowRideOpenStation(*ride, stationIndex);
                }
                else if (type == TileElementType::track)
                {
                    // Open ride window in station view
                    auto trackElement = tileElement->asTrack();
                    auto trackType = trackElement->getTrackType();
                    const auto& ted = GetTrackElementDescriptor(trackType);
                    if (ted.sequenceData.sequences[0].flags.has(SequenceFlag::trackOrigin))
                    {
                        auto stationIndex = trackElement->getStationIndex();
                        return WindowRideOpenStation(*ride, stationIndex);
                    }
                }

                // Open ride window in overview mode
                return RideMainOpen(*ride);
            }
        }
        return nullptr;
    }

    /**
     *
     *  rct2: 0x006ACAC2
     */
    WindowBase* RideOpenVehicle(Vehicle* vehicle)
    {
        if (vehicle == nullptr)
            return nullptr;

        Vehicle* headVehicle = vehicle->TrainHead();
        if (headVehicle == nullptr)
            return nullptr;

        EntityId headVehicleSpriteIndex = headVehicle->id;
        auto ride = headVehicle->GetRide();
        if (ride == nullptr)
            return nullptr;

        // Get view index
        int16_t view = 1;
        for (int32_t i = 0; i <= Limits::kMaxTrainsPerRide; i++)
        {
            if (ride->vehicles[i] == headVehicleSpriteIndex)
                break;

            view++;
        }

        auto* windowMgr = GetWindowManager();
        auto* w = static_cast<RideWindow*>(windowMgr->FindByNumber(WindowClass::ride, ride->id.ToUnderlying()));
        if (w != nullptr)
        {
            w->invalidate();

            if (isToolActive(w->classification, w->number))
            {
                ToolCancel();
            }

            int32_t openedPeepWindow = 0;
            if (w->getViewIndex() == view)
            {
                int32_t numPeepsLeft = vehicle->num_peeps;
                for (int32_t i = 0; i < 32 && numPeepsLeft > 0; i++)
                {
                    Peep* peep = getGameState().entities.getEntity<Guest>(vehicle->peep[i]);
                    if (peep == nullptr)
                        continue;

                    numPeepsLeft--;

                    WindowBase* w2 = windowMgr->FindByNumber(WindowClass::peep, vehicle->peep[i]);
                    if (w2 == nullptr)
                    {
                        auto intent = Intent(WindowClass::peep);
                        intent.PutExtra(INTENT_EXTRA_PEEP, peep);
                        ContextOpenIntent(&intent);
                        openedPeepWindow = 1;

                        break;
                    }
                }
            }

            w = static_cast<RideWindow*>(
                openedPeepWindow ? windowMgr->FindByNumber(WindowClass::ride, ride->id.ToUnderlying())
                                 : windowMgr->BringToFrontByNumber(WindowClass::ride, ride->id.ToUnderlying()));
        }

        if (w == nullptr)
        {
            w = WindowRideOpen(*ride);
        }

        w->setViewIndex(view);
        w->invalidate();

        return w;
    }

    void WindowRideInvalidateVehicle(const Vehicle& vehicle)
    {
        auto* windowMgr = GetWindowManager();
        auto* w = static_cast<RideWindow*>(windowMgr->FindByNumber(WindowClass::ride, vehicle.ride.ToUnderlying()));
        if (w == nullptr)
            return;

        auto ride = vehicle.GetRide();
        auto viewVehicleIndex = w->getViewIndex() - 1;
        if (ride == nullptr || viewVehicleIndex < 0 || viewVehicleIndex >= ride->numTrains)
            return;

        if (vehicle.id != ride->vehicles[viewVehicleIndex])
            return;

        w->invalidate();
    }

    void WindowRidePaintResetVehicle(RideId rideIndex)
    {
        auto* windowMgr = GetWindowManager();
        auto w = static_cast<RideWindow*>(windowMgr->FindByNumber(WindowClass::ride, rideIndex.ToUnderlying()));
        if (w != nullptr)
        {
            if (w->page == 4) // WINDOW_RIDE_PAGE_COLOUR
            {
                w->resetVehicleIndex();
            }
            w->invalidate();
        }
    }

    static void CancelScenerySelection()
    {
        gGamePaused &= ~GAME_PAUSED_SAVING_TRACK;
        gTrackDesignSaveMode = false;
        Audio::Resume();

        WindowBase* main_w = WindowGetMain();
        if (main_w != nullptr)
        {
            main_w->viewport->flags.unset(ViewportFlag::hideVertical, ViewportFlag::hideBase);
        }

        GfxInvalidateScreen();
        ToolCancel();
    }

    void WindowRideMeasurementsDesignCancel()
    {
        if (gTrackDesignSaveMode)
        {
            CancelScenerySelection();
        }
    }
} // namespace OpenRCT2::Ui::Windows

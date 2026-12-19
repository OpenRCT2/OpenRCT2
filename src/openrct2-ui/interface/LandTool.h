/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "Widget.h"

#include <openrct2/SpriteIds.h>
#include <openrct2/interface/ScreenCoords.hpp>
#include <openrct2/object/ObjectTypes.h>

constexpr uint16_t kLandToolMinimumSize = 1;
constexpr uint16_t kLandToolMaximumSize = 64;
// The highest tool size to have a sprite. Bigger tool sizes simply display a number.
constexpr uint16_t kLandToolMaximumSizeWithSprite = 7;

extern uint16_t gLandToolSize;
extern OpenRCT2::ObjectEntryIndex gLandToolTerrainSurface;
extern OpenRCT2::ObjectEntryIndex gLandToolTerrainEdge;

namespace OpenRCT2
{
    struct WindowBase;
    struct Widget;

    namespace Drawing
    {
        enum class Colour : uint8_t;
    }
} // namespace OpenRCT2

namespace OpenRCT2::LandTool
{
    constexpr ScreenSize kPreviewSize = { 44, 32 };
    constexpr ScreenSize kTriangleButtonSize = { 16, 16 };

    uint32_t SizeToSpriteIndex(uint16_t size);
    void ShowSurfaceStyleDropdown(WindowBase* w, Widget* widget, ObjectEntryIndex currentSurfaceType);
    ObjectEntryIndex GetSurfaceStyleFromDropdownIndex(size_t index);
    void ShowEdgeStyleDropdown(WindowBase* w, Widget* widget, ObjectEntryIndex currentEdgeType);
    ObjectEntryIndex GetEdgeStyleFromDropdownIndex(size_t index);
    void resetSurfaceColourSelection(ObjectEntryIndex selectedSurfaceIndex, Drawing::Colour& surfaceColour1, bool& hasColour);
    void resetEdgeColourSelection(ObjectEntryIndex selectedEdgeIndex, Drawing::Colour& edgeColour1, bool& hasColour);

    constexpr std::array<Widget, 3> makeToolSizeWidgets(
        const ScreenCoordsXY& origin, WindowColour colour, StringId decreaseTooltip = STR_ADJUST_SMALLER_LAND_TIP,
        StringId increaseTooltip = STR_ADJUST_LARGER_LAND_TIP)
    {
        return Ui::makeWidgets(
            Ui::makeWidget(
                origin, kPreviewSize, WidgetType::imgBtn, colour, ImageId(SPR_LAND_TOOL_SIZE_0),
                kStringIdNone), // preview box
            Ui::makeRemapWidget(
                origin + ScreenCoordsXY{ 1, 1 }, kTriangleButtonSize, WidgetType::trnBtn, colour, SPR_LAND_TOOL_DECREASE,
                decreaseTooltip), // decrement size
            Ui::makeRemapWidget(
                origin + ScreenCoordsXY(27, 15), kTriangleButtonSize, WidgetType::trnBtn, colour, SPR_LAND_TOOL_INCREASE,
                increaseTooltip) // increment size
        );
    }
} // namespace OpenRCT2::LandTool

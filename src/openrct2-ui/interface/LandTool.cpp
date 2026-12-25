/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include <openrct2-ui/interface/Dropdown.h>
#include <openrct2-ui/interface/LandTool.h>
#include <openrct2/Context.h>
#include <openrct2/SpriteIds.h>
#include <openrct2/interface/WindowBase.h>
#include <openrct2/object/ObjectLimits.h>
#include <openrct2/object/ObjectManager.h>
#include <openrct2/object/TerrainEdgeObject.h>
#include <openrct2/object/TerrainSurfaceObject.h>

using namespace OpenRCT2;
using namespace OpenRCT2::Ui::Windows;

// clang-format off
static uint16_t toolSizeSpriteIndices[] =
{
    SPR_LAND_TOOL_SIZE_0,
    SPR_LAND_TOOL_SIZE_1,
    SPR_LAND_TOOL_SIZE_2,
    SPR_LAND_TOOL_SIZE_3,
    SPR_LAND_TOOL_SIZE_4,
    SPR_LAND_TOOL_SIZE_5,
    SPR_G2_LAND_TOOL_SIZE_6,
    SPR_LAND_TOOL_SIZE_7,
};
// clang-format on

uint16_t gLandToolSize;
ObjectEntryIndex gLandToolTerrainSurface;
ObjectEntryIndex gLandToolTerrainEdge;

namespace OpenRCT2::Ui::LandTool
{
    uint32_t SizeToSpriteIndex(uint16_t size)
    {
        if (size <= kLandToolMaximumSizeWithSprite)
        {
            return toolSizeSpriteIndices[size];
        }

        return 0xFFFFFFFF;
    }

    void ShowSurfaceStyleDropdown(WindowBase* w, Widget* widget, ObjectEntryIndex currentSurfaceType)
    {
        auto& objManager = GetContext()->GetObjectManager();

        auto defaultIndex = 0;
        auto itemIndex = 0;
        for (size_t i = 0; i < kMaxTerrainSurfaceObjects; i++)
        {
            const auto surfaceObj = objManager.GetLoadedObject<TerrainSurfaceObject>(i);
            // If fallback images are loaded, the RCT1 styles will just look like copies of already existing styles, so hide
            // them.
            if (surfaceObj != nullptr && !surfaceObj->UsesFallbackImages())
            {
                auto imageId = ImageId(surfaceObj->IconImageId, surfaceObj->getPreviewColour());
                gDropdown.items[itemIndex] = Dropdown::ImageItem(imageId, surfaceObj->NameStringId);
                if (i == currentSurfaceType)
                {
                    defaultIndex = itemIndex;
                }
                itemIndex++;
            }
        }
        uint32_t surfaceCount = itemIndex;

        WindowDropdownShowImage(
            w->windowPos + ScreenCoordsXY{ widget->left, widget->top }, widget->height() - 1, w->colours[2],
            { Dropdown::Flag::autoClose }, surfaceCount, 47, 36, DropdownGetAppropriateImageDropdownItemsPerRow(surfaceCount));

        gDropdown.hasTooltips = true;
        gDropdown.defaultIndex = defaultIndex;
    }

    ObjectEntryIndex GetSurfaceStyleFromDropdownIndex(size_t index)
    {
        auto& objManager = GetContext()->GetObjectManager();
        auto itemIndex = 0u;
        for (size_t i = 0; i < kMaxTerrainSurfaceObjects; i++)
        {
            const auto surfaceObj = objManager.GetLoadedObject<TerrainSurfaceObject>(i);
            // If fallback images are loaded, the RCT1 styles will just look like copies of already existing styles, so hide
            // them.
            if (surfaceObj != nullptr && !surfaceObj->UsesFallbackImages())
            {
                if (itemIndex == index)
                {
                    return static_cast<ObjectEntryIndex>(i);
                }
                itemIndex++;
            }
        }
        return kObjectEntryIndexNull;
    }

    void ShowEdgeStyleDropdown(WindowBase* w, Widget* widget, ObjectEntryIndex currentEdgeType)
    {
        auto& objManager = GetContext()->GetObjectManager();

        auto defaultIndex = 0;
        auto itemIndex = 0;
        for (size_t i = 0; i < kMaxTerrainEdgeObjects; i++)
        {
            const auto edgeObj = objManager.GetLoadedObject<TerrainEdgeObject>(i);
            // If fallback images are loaded, the RCT1 styles will just look like copies of already existing styles, so hide
            // them.
            if (edgeObj != nullptr && !edgeObj->UsesFallbackImages())
            {
                gDropdown.items[itemIndex] = Dropdown::ImageItem(
                    ImageId(edgeObj->IconImageId, edgeObj->getPreviewColour()), edgeObj->NameStringId);
                if (i == currentEdgeType)
                {
                    defaultIndex = itemIndex;
                }
                itemIndex++;
            }
        }
        uint32_t edgeCount = itemIndex;
        auto itemsPerRow = DropdownGetAppropriateImageDropdownItemsPerRow(edgeCount);

        WindowDropdownShowImage(
            w->windowPos + ScreenCoordsXY{ widget->left, widget->top }, widget->height() - 1, w->colours[2],
            { Dropdown::Flag::autoClose }, edgeCount, 47, 36, itemsPerRow);

        gDropdown.hasTooltips = true;
        gDropdown.defaultIndex = defaultIndex;
    }

    ObjectEntryIndex GetEdgeStyleFromDropdownIndex(size_t index)
    {
        auto& objManager = GetContext()->GetObjectManager();
        auto itemIndex = 0u;
        for (size_t i = 0; i < kMaxTerrainEdgeObjects; i++)
        {
            const auto edgeObj = objManager.GetLoadedObject<TerrainEdgeObject>(i);
            // If fallback images are loaded, the RCT1 styles will just look like copies of already existing styles, so hide
            // them.
            if (edgeObj != nullptr && !edgeObj->UsesFallbackImages())
            {
                if (itemIndex == index)
                {
                    return static_cast<ObjectEntryIndex>(i);
                }
                itemIndex++;
            }
        }
        return kObjectEntryIndexNull;
    }

    void resetSurfaceColourSelection(ObjectEntryIndex selectedSurfaceIndex, Drawing::Colour& surfaceColour1, bool& hasColour)
    {
        surfaceColour1 = Drawing::Colour::black;
        hasColour = false;

        auto& objManager = GetContext()->GetObjectManager();

        const auto* surfaceObject = objManager.GetLoadedObject<TerrainSurfaceObject>(selectedSurfaceIndex);
        if (surfaceObject != nullptr && surfaceObject->Flags.has(TerrainSurfaceFlag::hasPrimaryColour))
        {
            surfaceColour1 = surfaceObject->Colour;
            hasColour = true;
        }
    }

    void resetEdgeColourSelection(ObjectEntryIndex selectedEdgeIndex, Drawing::Colour& edgeColour1, bool& hasColour)
    {
        edgeColour1 = Drawing::Colour::black;
        hasColour = false;

        auto& objManager = GetContext()->GetObjectManager();

        const auto* edgeObject = objManager.GetLoadedObject<TerrainEdgeObject>(selectedEdgeIndex);
        if (edgeObject != nullptr && edgeObject->flags.has(TerrainEdgeFlag::hasPrimaryColour))
        {
            edgeColour1 = edgeObject->colour;
            hasColour = true;
        }
    }
} // namespace OpenRCT2::Ui::LandTool

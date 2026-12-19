/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "MapSelection.h"

#include "../core/BitSet.hpp"
#include "Map.h"
#include "MapLimits.h"

#include <vector>

MapSelectFlags gMapSelectFlags;
MapSelectType gMapSelectType;
CoordsXY gMapSelectPositionA;
CoordsXY gMapSelectPositionB;
CoordsXYZ gMapSelectArrowPosition;
uint8_t gMapSelectArrowDirection;

static constexpr int32_t kBitsetStride = kMaximumMapSizeTechnical;
static constexpr size_t kBitsetSize = static_cast<size_t>(kBitsetStride) * kBitsetStride;

static bool tryTileBitIndex(const CoordsXY& coords, size_t& index)
{
    const int32_t tx = coords.x >> 5; // kCoordsXYStep
    const int32_t ty = coords.y >> 5;
    if (tx < 0 || ty < 0 || tx >= kBitsetStride || ty >= kBitsetStride)
    {
        return false;
    }
    index = static_cast<size_t>(ty) * kBitsetStride + static_cast<uint32_t>(tx);
    return true;
}

static std::vector<CoordsXY> _mapSelectionTiles;
static OpenRCT2::BitSet<kBitsetSize> _selectedTileBits;
static bool _mapSelectionTilesInvalidate = false;
static MapSelectFlags _previousMapSelectFlags;
static MapSelectType _previousMapSelectType;
static CoordsXY _previousMapSelectPositionA;
static CoordsXY _previousMapSelectPositionB;
static CoordsXYZ _previousMapSelectArrowPosition;
static uint8_t _previousMapSelectArrowDirection;

MapRange getMapSelectRange()
{
    return MapRange(gMapSelectPositionA, gMapSelectPositionB);
}

void setMapSelectRange(const MapRange& range)
{
    const auto normalised = range.normalise();
    gMapSelectPositionA = normalised.point1;
    gMapSelectPositionB = normalised.point2;
}

void setMapSelectRange(const CoordsXY coords)
{
    setMapSelectRange({ coords, coords });
}

namespace OpenRCT2::MapSelection
{
    void clearSelectedTiles()
    {
        for (const CoordsXY& coords : _mapSelectionTiles)
        {
            MapInvalidateTileFull(coords);
            size_t index;
            if (tryTileBitIndex(coords, index))
            {
                _selectedTileBits.set(index, false);
            }
        }
        _mapSelectionTiles.clear();
        _mapSelectionTilesInvalidate = false;
    }

    void addSelectedTile(const CoordsXY& coords)
    {
        _mapSelectionTiles.push_back(coords);
        size_t index;
        if (tryTileBitIndex(coords, index))
        {
            _selectedTileBits.set(index, true);
        }
        _mapSelectionTilesInvalidate = true;
    }

    const std::vector<CoordsXY>& getSelectedTiles()
    {
        return _mapSelectionTiles;
    }

    bool isTileSelected(const CoordsXY& coords)
    {
        size_t index;
        if (!tryTileBitIndex(coords, index))
        {
            return false;
        }
        return _selectedTileBits.get(index);
    }

    void setSelectedTiles(std::vector<CoordsXY>&& tiles)
    {
        OpenRCT2::BitSet<kBitsetSize> newBits;
        for (const CoordsXY& coords : tiles)
        {
            size_t index;
            if (tryTileBitIndex(coords, index))
            {
                newBits.set(index, true);
            }
        }

        if (_mapSelectionTilesInvalidate)
        {
            for (const CoordsXY& coords : _mapSelectionTiles)
            {
                MapInvalidateTileFull(coords);
            }
            for (const CoordsXY& coords : tiles)
            {
                MapInvalidateTileFull(coords);
            }
            _mapSelectionTiles = std::move(tiles);
            _selectedTileBits = std::move(newBits);
            _mapSelectionTilesInvalidate = false;
            return;
        }

        // Tiles leaving the selection: in the old vector, not in the new bitset.
        for (const CoordsXY& coords : _mapSelectionTiles)
        {
            size_t index;
            if (!tryTileBitIndex(coords, index) || !newBits.get(index))
            {
                MapInvalidateTileFull(coords);
            }
        }

        for (const CoordsXY& coords : tiles)
        {
            size_t index;
            if (!tryTileBitIndex(coords, index) || !_selectedTileBits.get(index))
            {
                MapInvalidateTileFull(coords);
            }
        }

        _mapSelectionTiles = std::move(tiles);
        _selectedTileBits = std::move(newBits);
        _mapSelectionTilesInvalidate = false;
    }

    void invalidate()
    {
        if (!_previousMapSelectFlags.has(MapSelectFlag::enable) && gMapSelectFlags.has(MapSelectFlag::enable))
        {
            MapInvalidateRegion(gMapSelectPositionA, gMapSelectPositionB);
        }
        else if (_previousMapSelectFlags.has(MapSelectFlag::enable) && !gMapSelectFlags.has(MapSelectFlag::enable))
        {
            MapInvalidateRegion(_previousMapSelectPositionA, _previousMapSelectPositionB);
        }
        else if (
            gMapSelectFlags.has(MapSelectFlag::enable)
            && (_previousMapSelectPositionA != gMapSelectPositionA || _previousMapSelectPositionB != gMapSelectPositionB))
        {
            MapInvalidateRegion(_previousMapSelectPositionA, _previousMapSelectPositionB);
            MapInvalidateRegion(gMapSelectPositionA, gMapSelectPositionB);
        }
        else if (_previousMapSelectType != gMapSelectType)
        {
            MapInvalidateRegion(gMapSelectPositionA, gMapSelectPositionB);
        }

        if (!_previousMapSelectFlags.has(MapSelectFlag::enableArrow) && gMapSelectFlags.has(MapSelectFlag::enableArrow))
        {
            MapInvalidateTile({ gMapSelectArrowPosition, gMapSelectArrowPosition.z });
        }
        else if (_previousMapSelectFlags.has(MapSelectFlag::enableArrow) && !gMapSelectFlags.has(MapSelectFlag::enableArrow))
        {
            MapInvalidateTile({ _previousMapSelectArrowPosition, _previousMapSelectArrowPosition.z });
        }
        else if (gMapSelectFlags.has(MapSelectFlag::enableArrow) && _previousMapSelectArrowPosition != gMapSelectArrowPosition)
        {
            MapInvalidateTile({ _previousMapSelectArrowPosition, _previousMapSelectArrowPosition.z });
            MapInvalidateTile({ gMapSelectArrowPosition, gMapSelectArrowPosition.z });
        }
        else if (_previousMapSelectArrowDirection != gMapSelectArrowDirection)
        {
            MapInvalidateTile({ gMapSelectArrowPosition, gMapSelectArrowPosition.z });
        }

        if (_previousMapSelectFlags.has(MapSelectFlag::enableConstruct) != gMapSelectFlags.has(MapSelectFlag::enableConstruct)
            || _mapSelectionTilesInvalidate)
        {
            for (const CoordsXY& coords : _mapSelectionTiles)
            {
                MapInvalidateTileFull(coords);
            }
            _mapSelectionTilesInvalidate = false;
        }

        _previousMapSelectFlags = gMapSelectFlags;
        _previousMapSelectType = gMapSelectType;
        _previousMapSelectPositionA = gMapSelectPositionA;
        _previousMapSelectPositionB = gMapSelectPositionB;
        _previousMapSelectArrowPosition = gMapSelectArrowPosition;
        _previousMapSelectArrowDirection = gMapSelectArrowDirection;
    }
} // namespace OpenRCT2::MapSelection

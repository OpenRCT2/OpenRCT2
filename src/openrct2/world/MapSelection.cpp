/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "MapSelection.h"

#include "Map.h"

#include <unordered_set>

MapSelectFlags gMapSelectFlags;
MapSelectType gMapSelectType;
CoordsXY gMapSelectPositionA;
CoordsXY gMapSelectPositionB;
CoordsXYZ gMapSelectArrowPosition;
uint8_t gMapSelectArrowDirection;

static std::vector<CoordsXY> _mapSelectionTiles;
static std::unordered_set<uint64_t> _mapSelectionTileSet;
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

namespace
{
    // Collision-free key for a map coordinate
    uint64_t encodeTile(const CoordsXY& c)
    {
        return (static_cast<uint64_t>(static_cast<uint32_t>(c.x)) << 32) | static_cast<uint32_t>(c.y);
    }
} // namespace

namespace OpenRCT2::MapSelection
{
    void clearSelectedTiles()
    {
        for (const CoordsXY& coords : _mapSelectionTiles)
        {
            MapInvalidateTileFull(coords);
        }
        _mapSelectionTiles.clear();
        _mapSelectionTileSet.clear();
        _mapSelectionTilesInvalidate = false;
    }

    void addSelectedTile(const CoordsXY& coords)
    {
        _mapSelectionTiles.push_back(coords);
        _mapSelectionTileSet.insert(encodeTile(coords));
        _mapSelectionTilesInvalidate = true;
    }

    const std::vector<CoordsXY>& getSelectedTiles()
    {
        return _mapSelectionTiles;
    }

    bool isTileSelected(const CoordsXY& coords)
    {
        return _mapSelectionTileSet.find(encodeTile(coords)) != _mapSelectionTileSet.end();
    }

    void setSelectedTiles(std::vector<CoordsXY>&& tiles)
    {
        std::unordered_set<uint64_t> newSet;
        // This creates 2x _buckets_ in an unordered_set, each of which can hold multiple entries before rehashing occurs.
        newSet.reserve(tiles.size() * 2);
        for (const CoordsXY& coords : tiles)
        {
            newSet.insert(encodeTile(coords));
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
            _mapSelectionTileSet = std::move(newSet);
            _mapSelectionTilesInvalidate = false;
            return;
        }

        for (const CoordsXY& coords : _mapSelectionTiles)
        {
            if (newSet.find(encodeTile(coords)) == newSet.end())
            {
                MapInvalidateTileFull(coords);
            }
        }

        for (const CoordsXY& coords : tiles)
        {
            if (_mapSelectionTileSet.find(encodeTile(coords)) == _mapSelectionTileSet.end())
            {
                MapInvalidateTileFull(coords);
            }
        }

        _mapSelectionTiles = std::move(tiles);
        _mapSelectionTileSet = std::move(newSet);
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

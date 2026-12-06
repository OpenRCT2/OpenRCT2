/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "Location.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

template<typename T>
class TilePointerIndex
{
    std::vector<T*> _tilePointers;
    uint16_t _mapSize{};

public:
    TilePointerIndex() = default;

    explicit TilePointerIndex(const uint16_t mapSize, T* tileElements, size_t count)
    {
        _mapSize = mapSize;
        _tilePointers.reserve(_mapSize * _mapSize);

        size_t index = 0;
        for (size_t y = 0; y < _mapSize; y++)
        {
            for (size_t x = 0; x < _mapSize; x++)
            {
                assert(index < count);
                _tilePointers.emplace_back(&tileElements[index]);
                do
                {
                    index++;
                } while (!tileElements[index - 1].isLastForTile());
            }
        }
    }

    T* GetFirstElementAt(TileCoordsXY coords)
    {
        return _tilePointers[coords.x + (coords.y * _mapSize)];
    }

    void SetTile(TileCoordsXY coords, T* tileElement)
    {
        _tilePointers[coords.x + (coords.y * _mapSize)] = tileElement;
    }
};

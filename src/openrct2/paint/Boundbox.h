/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../world/Location.hpp"

#include <array>
#include <cstdint>

struct BoundBoxXY
{
    CoordsXY offset{};
    CoordsXY length{};

    constexpr BoundBoxXY() = default;
    constexpr BoundBoxXY(CoordsXY _offset, CoordsXY _length)
        : offset(_offset)
        , length(_length)
    {
    }
};

struct BoundBoxXYZ
{
    CoordsXYZ offset{};
    CoordsXYZ length{};

    constexpr BoundBoxXYZ() = default;
    constexpr BoundBoxXYZ(CoordsXYZ _offset, CoordsXYZ _length)
        : offset(_offset)
        , length(_length)
    {
    }
};

constexpr BoundBoxXYZ kBoundingBoxUnimplemented{};

template<const size_t sequenceCount, const size_t spriteCount>
using TrackBoundingBoxes = std::array<
    std::array<std::array<BoundBoxXYZ, spriteCount>, sequenceCount>, kNumOrthogonalDirections>;

template<const size_t sequenceCount, const size_t spriteCount, const std::array<uint8_t, kNumOrthogonalDirections> directionMap>
constexpr TrackBoundingBoxes<sequenceCount, spriteCount> flipTrackSequenceBoundBoxes(
    const TrackBoundingBoxes<sequenceCount, spriteCount>& boundBoxes)
{
    auto flippedBoundBoxes = boundBoxes;
    for (const Direction direction : kAllDirections)
    {
        flippedBoundBoxes[direction] = boundBoxes[directionMap[direction]];
    }
    for (auto& view : flippedBoundBoxes)
    {
        for (auto& trackSequence : view)
        {
            for (auto& boundBox : trackSequence)
            {
                std::swap(boundBox.offset.x, boundBox.offset.y);
                std::swap(boundBox.length.x, boundBox.length.y);
            }
        }
    }
    return flippedBoundBoxes;
}

static constexpr std ::array<uint8_t, kNumOrthogonalDirections> kDirectionMapFlipX = { 3, 2, 1, 0 };
static constexpr std ::array<uint8_t, kNumOrthogonalDirections> kDirectionMapFlipDiagonal = { 2, 1, 0, 3 };

template<const size_t sequenceCount, const size_t spriteCount>
constexpr TrackBoundingBoxes<sequenceCount, spriteCount> flipTrackSequenceBoundBoxesXAxis(
    const TrackBoundingBoxes<sequenceCount, spriteCount>& boundBoxes)
{
    return flipTrackSequenceBoundBoxes<sequenceCount, spriteCount, kDirectionMapFlipX>(boundBoxes);
}

template<const size_t sequenceCount, const size_t spriteCount>
constexpr TrackBoundingBoxes<sequenceCount, spriteCount> flipTrackSequenceBoundBoxesDiagonal(
    const TrackBoundingBoxes<sequenceCount, spriteCount>& boundBoxes)
{
    return flipTrackSequenceBoundBoxes<sequenceCount, spriteCount, kDirectionMapFlipDiagonal>(boundBoxes);
}

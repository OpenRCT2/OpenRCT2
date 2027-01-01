/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../Identifiers.h"
#include "../ride/ted/TrackElemType.h"
#include "../world/Location.hpp"

#include <cstdint>
#include <optional>

struct PaintSession;

/**
 * Shows a train of a ride standing still on its track. It only exists on the screen: it is not an entity, is not saved, and
 * does not affect the ride.
 */
namespace OpenRCT2::BoundBoxTrain
{
    struct Position
    {
        RideId ride = RideId::GetNull();
        // The origin of the track piece, as returned by GetTrackSegmentOrigin.
        CoordsXYZD origin{};
        TrackElemType type{};
        // Distance along the piece.
        int32_t step{};

        bool isOnSamePiece(const Position& rhs) const;
    };

    int32_t getNumSteps(const Position& position);

    /** Puts the front car at a position. Returns false if the ride has no train that can be shown there. */
    bool show(const Position& position);
    void hide();

    /** Moves the train along the track. Stops where the track ends. */
    void move(int32_t steps);

    /** The position of the front car, if there is a train. */
    std::optional<Position> getPosition();

    void paint(PaintSession& session, const CoordsXY& tilePos);
} // namespace OpenRCT2::BoundBoxTrain

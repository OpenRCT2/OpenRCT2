/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../core/Imaging.h"
#include "../interface/ScreenCoords.hpp"
#include "../ride/RideTypes.h"
#include "../ride/ted/TrackElemType.h"
#include "BoundBoxDebug.h"
#include "BoundBoxTrain.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace OpenRCT2
{
    struct Viewport;
}

/**
 * Finds bounding boxes that make a train draw on the wrong side of the track.
 *
 * A piece is painted together with a stand-in car at every position along it, using the regular paint and sorting code. The
 * order that comes out is compared with the order that follows from the location and orientation of the car.
 */
namespace OpenRCT2::BoundBoxScan
{
    enum class Order : uint8_t
    {
        unknown,
        trainInFront,
        trainBehind,
    };

    struct Piece
    {
        ride_type_t rideType{};
        TrackElemType type{};
        bool inverted{};
        // The direction of the piece as seen on screen, which is what the paint functions receive.
        uint8_t direction{};
        // The viewport rotation. The game sorts slightly differently in each.
        uint8_t rotation{};
        // Decides which set of vehicle boxes to use.
        uint8_t drawOrder{};
    };

    /** The author's say on a sprite, which takes precedence over the calculated order. */
    struct Rule
    {
        BoundBoxDebug::Key key{};
        Order order{};
    };

    struct SpriteResult
    {
        BoundBoxDebug::Record record{};
        uint8_t sequence{};
        // Which sprite this is within its sequence.
        uint8_t index{};
        // Number of car positions at which the car overlaps the sprite, and at which the right order is known.
        int32_t numOverlaps{};
        int32_t numKnown{};
        int32_t numWrong{};
        // How often the order changes more than the expected order does while the car passes by.
        int32_t numFlickers{};
        // Whether the car was wrongly drawn in front, or wrongly behind.
        int32_t numWronglyInFront{};
        int32_t numWronglyBehind{};
        int32_t firstWrongStep = -1;
        int32_t lastWrongStep = -1;
        std::vector<int32_t> wrongSteps;

        /**
         * Many pieces, including the original ones, have the train on the wrong side for an instant where two tiles meet. That
         * is hardly noticeable, as opposed to being wrong for a large part of the time.
         */
        bool isBrief() const
        {
            return numWrong < 8 || numWrong * 4 < numKnown;
        }
    };

    struct Suggestion
    {
        BoundBoxXYZ box{};
        int32_t numWrongBefore{};
        int32_t numWrongAfter{};
    };

    bool canScan(const Piece& piece);

    /** Lists the sprites of a piece without checking them. */
    std::vector<SpriteResult> getSprites(const Piece& piece);

    std::vector<SpriteResult> scan(const Piece& piece, const std::vector<Rule>& rules = {});

    /**
     * Looks for the box that puts the train on the right side in the most positions, in every view and every piece that uses
     * the sprite. The result does not depend on changes that were already made to the box. Returns nothing if no box makes a
     * real difference, or if the best one is already in use.
     */
    std::optional<Suggestion> suggest(const Piece& piece, const BoundBoxDebug::Key& key, const std::vector<Rule>& rules = {});

    /**
     * Draws the piece with a car at the given position. The car is a plain ellipse, and the given sprite is drawn in a bright
     * colour. With the order that is right on the left, and the one that the game uses on the right.
     */
    Image render(const Piece& piece, const BoundBoxDebug::Key& key, int32_t step);

    struct PickedSprite
    {
        BoundBoxDebug::Record record{};
        // Only available for sprites of track that can be scanned.
        std::optional<Piece> piece;
        uint8_t sequence{};
        BoundBoxTrain::Position trainPosition{};
        CoordsXY tile{};
    };

    struct Problem
    {
        PickedSprite sprite{};
        int32_t numWrong{};
        int32_t numKnown{};
    };

    /**
     * Checks all track in the park, and returns the sprites that have the train on the wrong side, starting with the worst.
     * Track from the original game comes last. A sprite that is used in several places is only listed once.
     */
    std::vector<Problem> findProblems(uint8_t rotation, const std::vector<Rule>& rules = {});

    /** The tile of a part of the piece that the train is on. */
    CoordsXY getTile(const BoundBoxTrain::Position& position, uint8_t sequence);

    /** Returns the sprites at a position on the screen that have a pixel there, starting with the one in front. */
    std::vector<PickedSprite> pick(const Viewport& viewport, const ScreenCoordsXY& screenCoords);

    /** The set of vehicle boxes used by most of the official vehicles for a ride type. */
    uint8_t getDefaultDrawOrder(ride_type_t rideType, bool inverted);
} // namespace OpenRCT2::BoundBoxScan

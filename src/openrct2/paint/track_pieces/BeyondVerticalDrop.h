/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../../paint/Paint.h"
#include "../../paint/support/MetalSupports.h"
#include "../../ride/TrackPaint.h"

namespace OpenRCT2
{
    /**
     * Paints a drop that tilts past vertical and returns to vertical one tile further back.
     * The images are ordered as if the track goes up, like the other vertical pieces: for every direction, first the lower half
     * and then the upper half.
     * @param imageId First image, including its colours.
     * @param imageHeight Height offset of the images, which has to be the same as for the vertical piece of the same track.
     * @param isInverted Whether the train hangs below the track, which puts it at the other side of the train.
     */
    inline void trackPaintBeyondVerticalDrop(
        PaintSession& session, uint8_t trackSequence, uint8_t direction, int32_t height, ImageId imageId, int32_t imageHeight,
        bool isInverted, PaintSegments blockedSegments)
    {
        if (trackSequence > 1)
            return;

        const bool isUpperHalf = trackSequence == 0;
        const uint8_t upDirection = (direction + 2) & 3;
        const auto image = imageId.WithIndexOffset(upDirection * 2 + (isUpperHalf ? 1 : 0));

        // The track is either completely behind or completely in front of the train, so it is represented by a thin box that is
        // out of the way of the space swept by the train, which spans half a tile.
        const bool isFacingAway = upDirection == 0 || upDirection == 3;
        const bool isBehindTrain = isFacingAway != isInverted;
        const bool isInNearHalf = isFacingAway != isUpperHalf;
        const int32_t boxOffset = (isBehindTrain ? -12 : 24) + (isInNearHalf ? 16 : 0);

        BoundBoxXYZ boundBox = { { boxOffset, 6, height + (isInverted ? imageHeight : 0) + 8 }, { 2, 20, 79 } };
        if (isInverted && isBehindTrain)
        {
            // Same box as the other inverted vertical pieces, so that they are sorted properly where they meet.
            boundBox = { { 0, 4, height + 11 }, { 32, 2, 79 } };
        }
        PaintAddImageAsParentRotated(session, direction, image, { 0, 0, height + imageHeight }, boundBox);

        if (isUpperHalf)
            PaintUtilSetVerticalTunnel(session, height + 96);
        // The lower half is below the track that leads to the drop, whose supports would otherwise be moved aside and end up
        // running along this track.
        PaintUtilSetSegmentSupportHeight(session, isUpperHalf ? blockedSegments : kSegmentsAll, 0xFFFF, 0);
        PaintUtilSetGeneralSupportHeight(session, height + 96);
    }
} // namespace OpenRCT2

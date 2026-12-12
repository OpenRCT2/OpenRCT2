/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <memory>
#include <vector>

class JobPool;

namespace OpenRCT2
{
    struct Viewport;
}

// The main view's scene (SpatialScene.h) as a depth per pixel, seen from the game's own camera: each pixel takes the
// depth of the last opaque card the game drew there, so it is the depth of exactly what the frame shows. Blended cards
// (glass, water, ghosts) show what is behind them, so they leave its depth. A card is one plane, so the depths of the
// cards of one surface (the pieces of a track) step where they meet; small steps are smoothed away, so a light does not
// cut at a joint, and big ones (a track over the ground below it) are kept.
namespace OpenRCT2::Ui::Spatial
{
    struct Scene;

    class DepthBuffer
    {
    public:
        DepthBuffer();
        ~DepthBuffer();

        // Fills the buffer for the viewport's pixels, row by row. A pixel no card covers is infinitely far.
        void Draw(const Scene& scene, const Viewport& viewport);

        // How far each pixel's surface is towards the game's camera (SpatialScene.h), in game units across
        const float* Data() const
        {
            return _depth.data();
        }
        int32_t Width() const
        {
            return _width;
        }
        int32_t Height() const
        {
            return _height;
        }

    private:
        std::vector<float> _depth;
        int32_t _width = 0, _height = 0;
        // Per pixel column and row: the view position it samples, from the viewport's view position
        std::vector<int32_t> _viewX, _viewY;
        // Per card: the first and past the last pixel column and row whose view position it covers
        struct Span
        {
            int32_t left, top, right, bottom;
        };
        std::vector<Span> _spans;
        std::unique_ptr<JobPool> _jobs;
        std::vector<float> _scratch;

        // level: the viewport's zoom level
        void DrawRows(const Scene& scene, int32_t level, int32_t top, int32_t bottom);
        // Smooths the depth of the output's rows [top, bottom) along rows (_depth into _scratch) or columns (back)
        void Smooth(bool vertical, int32_t top, int32_t bottom);
    };
} // namespace OpenRCT2::Ui::Spatial

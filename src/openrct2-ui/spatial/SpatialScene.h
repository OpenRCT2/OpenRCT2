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
#include <openrct2/drawing/ImageIndexType.h>
#include <vector>

struct PaintRecordedColumn;

namespace OpenRCT2
{
    struct Viewport;
}

// The main view as the game painted it: every image its paint drew, as a card of a cached sprite, in the order it
// was drawn, with how far that sprite is from the game's camera. Recorded from the frame's own paint
// (IViewportPaintRecorder), so it matches the frame: its zoom, its culling, its ghosts.
//
// The game paints in narrow columns that each sort on their own, so an image is a card in every column that drew
// it, cropped to that column, in that column's order. The renderer keeps that order within a column, so what covers
// what is exactly as in 2D; depth gives parallax, and decides between columns, which only overlap off-axis.
//
// Blended images (glass, water, see-through things, ghosts) remap the palette index behind them through one of the
// game's palette maps, exactly as the frame does (Scene::remaps).
//
// Depth: the game's view is an orthographic camera 30° above the ground, so a sprite can lie on any plane along its
// pixels' view rays and still look the same from there. Each card takes the plane that suits it: the ground lies on
// its tile's slope, flat things lie flat, walls stand along their side and everything else faces the game's camera
// through the middle of its bounding box. Planes nearly edge-on to the camera are not used, as their depth across
// a sprite has no bound. A point's depth is how far it is towards the camera, in game units across.
namespace OpenRCT2::Ui::Spatial
{
    struct SceneCard
    {
        float view[2];         // the sprite's top-left, in view units from the viewport's view position
        float depth;           // its plane's depth at the view position, from the screen's surface (Scene::depthOrigin)
        float depthStep[2];    // how much nearer one view unit to the right and one down
        const uint8_t* pixels; // the sprite's palette indices from the card's top-left, 0 transparent
        uint16_t pitch;        // the sprite's width
        uint16_t size[2];      // the card's width and height
        uint32_t flags;
        // Blended cards: where the sprite covers, the index behind becomes remaps[remap + index], or with
        // kCardBlendSource remaps[remap + (source - 1) * 256 + index] for the sprite's own index (source); a remap
        // to 0 leaves it
        uint32_t remap;
        uint32_t remapSize; // in bytes
    };

    // Glass, water and see-through things remap what is behind them rather than covering it (PaletteMap)
    constexpr uint32_t kCardBlended = 1;
    // A blended card's own index picks its map (PaletteMap::Blend)
    constexpr uint32_t kCardBlendSource = 2;
    // The paint column a card was drawn in, in a card's flags from this bit up. The cards are in column order.
    constexpr uint32_t kCardColumnShift = 8;

    struct Scene
    {
        std::vector<SceneCard> cards; // in the order the game drew them
        // The screen's surface: the depth the cards' depths are from
        double depthOrigin = 0;
        // The blended cards' palette maps, of 256 indices each
        const std::vector<uint8_t>* remaps = nullptr;
    };

    class SceneRecorder final
    {
    public:
        SceneRecorder();
        ~SceneRecorder();

        // The main view's paint as cards. The scene lasts until the next recording.
        void Record(const Viewport& viewport, const PaintRecordedColumn* columns, size_t columnCount, Scene& scene);

        // An image changed (IViewportPaintRecorder::InvalidateImage): its sprites are drawn anew at the next recording
        void InvalidateImage(ImageIndex image);

    private:
        struct Impl;
        std::unique_ptr<Impl> _impl;
    };
} // namespace OpenRCT2::Ui::Spatial

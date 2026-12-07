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
#include <openrct2/drawing/PaletteType.h>

namespace OpenRCT2::Drawing
{
    enum class PaletteIndex : uint8_t;
}

// Shows the game on an Apple Vision Pro through a RemoteImmersiveSpace drawn by this Mac (macOS 26+).
// Window › Show on Apple Vision Pro opens and closes it; the Mac's window keeps showing the game.
namespace OpenRCT2::Ui::VisionPro
{
#ifdef ENABLE_VISIONPRO
    // Adds the menu item. Call once the SDL window (and with it the app's menus) exists.
    void Install();

    // Lets SwiftUI update the headset's scene. SDL only polls the main run loop, which never reaches the
    // before-waiting point where SwiftUI updates its scenes; this waits on it briefly, once the scene exists.
    // Call once a frame on the main thread.
    void RunScene();

    // True while a headset is connected and wants frames: the drawing engines skip SubmitFrame otherwise.
    bool IsDrawing();

    // Closes the headset's space and waits, briefly, until it has closed: the headset only gives the Mac's display
    // back when the space closes, not when the app quits under it. Call before the app quits (main thread).
    void Shutdown();

    // Hands the finished frame (palette indices, stride in pixels) to the headset. Copies; returns at once.
    // lights: the frame's LightFX intensities (width * height), when the frame was lit.
    void SubmitFrame(
        const Drawing::PaletteIndex* bits, uint32_t width, uint32_t height, uint32_t stride,
        const Drawing::GamePalette& palette, const uint8_t* lights = nullptr);
#else
    inline void Install()
    {
    }
    inline void RunScene()
    {
    }
    inline bool IsDrawing()
    {
        return false;
    }
    inline void Shutdown()
    {
    }
    inline void SubmitFrame(
        const Drawing::PaletteIndex*, uint32_t, uint32_t, uint32_t, const Drawing::GamePalette&, const uint8_t* = nullptr)
    {
    }
#endif
} // namespace OpenRCT2::Ui::VisionPro

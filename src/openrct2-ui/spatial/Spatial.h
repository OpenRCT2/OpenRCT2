/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

// The park in 3D, from the main view's own paint (SpatialScene.h). While lighting effects are on,
// each frame's main view is recorded as a scene and its depth per
// pixel (DepthBuffer.h) handed to LightFX, so lights fall off with distance in 3D. The view itself is drawn as usual.
namespace OpenRCT2::Ui::Spatial
{
    // Records the main view while something needs it in 3D. Call once.
    void Install();
} // namespace OpenRCT2::Ui::Spatial

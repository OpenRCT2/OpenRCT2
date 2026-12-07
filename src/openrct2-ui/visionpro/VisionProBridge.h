/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

// The C boundary between VisionPro.swift (the scene and its menu item) and VisionPro.macOS.mm (the renderer).
// Swift imports it with -import-objc-header.
#pragma once

#ifdef __OBJC__
    #import <ARKit/ARKit.h>
    #import <CompositorServices/CompositorServices.h>

    #ifdef __cplusplus
extern "C" {
    #endif

// Swift → renderer: draws for the headset on a thread of its own until the layer is invalidated.
void openrct2_visionpro_render(cp_layer_renderer_t layer, ar_device_t device) API_AVAILABLE(macos(26.0));
// A headset is being drawn for (the menu item's checkmark).
bool openrct2_visionpro_is_drawing(void);
void openrct2_visionpro_log(bool error, const char* message);
// The scene was added to the app: from now on the game loop lets SwiftUI update it (main thread).
void openrct2_visionpro_scene_added(void);
// The space has closed, as openrct2_visionpro_close_space (Swift) asked (main thread).
void openrct2_visionpro_space_closed(void);

    #ifdef __cplusplus
}
    #endif
#endif

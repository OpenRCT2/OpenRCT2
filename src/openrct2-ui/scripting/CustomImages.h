/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#ifdef ENABLE_SCRIPTING

    #include <memory>
    #include <openrct2/drawing/Image.h>
    #include <openrct2/scripting/Plugin.h>

namespace OpenRCT2::Scripting
{
    class ScriptEngine;

    void InitialiseCustomImages(ScriptEngine& scriptEngine);
    std::optional<ImageList> AllocateCustomImages(const std::shared_ptr<Plugin>& plugin, uint32_t count);
    bool FreeCustomImages(const std::shared_ptr<Plugin>& plugin, ImageList range);
    bool DoesPluginOwnImage(const std::shared_ptr<Plugin>& plugin, ImageIndex index);
    JS::ScopedValue JSGetImageInfo(JSContext* ctx, ImageIndex id);
    JS::ScopedValue JSGetImagePixelData(JSContext* ctx, ImageIndex id);
    void JSSetPixelData(JSContext* ctx, ImageIndex id, JSValueConst jsPixelData);
    void JSDrawCustomImage(
        JSContext* ctx, ScriptEngine& scriptEngine, ImageIndex id, ScreenSize size, const JS::Callback& callback);

} // namespace OpenRCT2::Scripting

#endif

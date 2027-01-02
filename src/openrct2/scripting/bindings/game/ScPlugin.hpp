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

    #include "../../ScriptEngine.h"
    #include "../game/ScContext.hpp"

namespace OpenRCT2::Scripting
{
    class ScPlugin;
    extern ScPlugin gScPlugin;
    class ScPlugin final : public ScBase
    {
    private:
        static const std::vector<std::shared_ptr<Plugin>> getallPlugins()
        {
            // Get all of the plugins from the script engine
            ScriptEngine& scriptEngine = GetContext()->GetScriptEngine();
            return scriptEngine.GetPlugins();
        }

        static JSValue plugins_get(JSContext* ctx, JSValue)
        {
            auto& allPlugins = getallPlugins();
            return formatMetadata(ctx, allPlugins).release();
        }

        static JS::ScopedValue formatMetadata(
            JSContext* ctx, const std::vector<std::shared_ptr<OpenRCT2::Scripting::Plugin>>& allPlugins)
        {
            using namespace JS;
            ScopedValue formattedMetadata = NewArray(ctx);
            // Iterate through all plugins and and cast their data to JSValue objects
            int64_t index = 0;
            for (const auto& pluginPtr : allPlugins)
            {
                // Pull out metadata
                Plugin& plugin = *pluginPtr;
                PluginMetadata metadata = plugin.GetMetadata();
                // Create object using context
                ScopedValue val = NewObject(ctx);
                // Name and Version
                SetPropertyStr(ctx, val.get(), "name", NewString(ctx, metadata.Name));
                SetPropertyStr(ctx, val.get(), "version", NewString(ctx, metadata.Version));
                // Authors
                ScopedValue authorsArray = NewArray(ctx);

                int64_t idx = 0;
                for (auto& str : metadata.Authors)
                {
                    SetPropertyInt64(ctx, authorsArray.get(), idx++, NewString(ctx, str));
                }
                SetPropertyStr(ctx, val.get(), "authors", std::move(authorsArray));
                SetPropertyInt64(ctx, formattedMetadata.get(), index++, std::move(val));
            }
            return formattedMetadata;
        }

    public:
        JSValue New(JSContext* ctx)
        {
            return MakeWithOpaque(ctx, nullptr);
        }

        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry funcs[] = {
                JS_CGETSET_DEF("plugins", ScPlugin::plugins_get, nullptr),
            };
            RegisterBase(ctx, "PluginManager", nullptr, funcs);
        }
    };
} // namespace OpenRCT2::Scripting

#endif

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

    #include "../../../Context.h"
    #include "../../../config/Config.h"
    #include "../../../localisation/LocalisationService.h"
    #include "../../ScriptEngine.h"

namespace OpenRCT2::Scripting
{
    class ScConfiguration;
    extern ScConfiguration gScConfiguration;

    enum class ScConfigurationKind
    {
        user,
        shared,
        park
    };

    class ScConfiguration final : public ScBase
    {
    private:
        struct ConfigurationData
        {
            ScConfigurationKind _kind;
            std::string _pluginName;
        };

        static JS::ScopedValue GetParkStorageForPlugin(JSContext* ctx, const std::string& pluginName)
        {
            auto& scriptEngine = GetContext()->GetScriptEngine();
            JSValueConst parkStore = scriptEngine.GetParkStorage();
            JS::ScopedValue pluginStore = JS::GetPropertyStr(ctx, parkStore, pluginName);

            // Create if it doesn't exist
            if (!JS_IsObject(pluginStore.get()))
            {
                pluginStore = JS::NewObject(ctx);
                JS::SetPropertyStr(ctx, parkStore, pluginName, pluginStore.duplicate());
            }

            return pluginStore;
        }

        static JS::ScopedValue GetStoreForConfigType(JSContext* ctx, const ConfigurationData* data)
        {
            using namespace JS;
            switch (data->_kind)
            {
                case ScConfigurationKind::park:
                {
                    return GetParkStorageForPlugin(ctx, data->_pluginName);
                }
                case ScConfigurationKind::shared:
                {
                    auto& scriptEngine = GetContext()->GetScriptEngine();
                    return ScopedValue(ctx, JS_DupValue(ctx, scriptEngine.GetSharedStorage()));
                }
                case ScConfigurationKind::user:
                default:
                    Guard::Fail("Invalid ScConfigurationKind");
                    return ScopedValue(ctx);
            }
        }

        static std::pair<std::string_view, std::string_view> GetNextNamespace(std::string_view input)
        {
            auto pos = input.find('.');
            if (pos == std::string_view::npos)
            {
                return std::make_pair(input, std::string_view());
            }

            return std::make_pair(input.substr(0, pos), input.substr(pos + 1));
        }

        static std::pair<std::string_view, std::string_view> GetNamespaceAndKey(std::string_view input)
        {
            auto pos = input.find_last_of('.');
            return pos == std::string_view::npos ? std::make_pair(std::string_view(), input)
                                                 : std::make_pair(input.substr(0, pos), input.substr(pos + 1));
        }

        static JS::ScopedValue GetNamespaceObject(JSContext* ctx, const ConfigurationData* data, std::string_view ns)
        {
            using namespace JS;
            auto store = GetStoreForConfigType(ctx, data);
            if (!ns.empty())
            {
                auto k = ns;
                bool end;
                do
                {
                    auto [next, remainder] = GetNextNamespace(k);
                    auto oldStore = std::exchange(store, GetPropertyStr(ctx, store.get(), next));
                    k = remainder;
                    end = !JS_IsObject(store.get()) || remainder.empty();
                } while (!end);
            }
            return store;
        }

        static JS::ScopedValue GetOrCreateNamespaceObject(JSContext* ctx, const ConfigurationData* data, std::string_view ns)
        {
            using namespace JS;
            auto store = GetStoreForConfigType(ctx, data);
            if (!ns.empty())
            {
                std::string_view k = ns;
                bool end;
                do
                {
                    auto [next, remainder] = GetNextNamespace(k);
                    k = remainder;

                    auto subStore = GetPropertyStr(ctx, store.get(), next);
                    auto oldStore = std::move(store);
                    if (JS_IsUndefined(subStore.get()))
                    {
                        store = NewObject(ctx);
                        SetPropertyStr(ctx, oldStore.get(), next, store.duplicate());
                    }
                    else
                    {
                        store = std::move(subStore);
                    }
                    end = remainder.empty();
                } while (!end);
            }
            return store;
        }

        static bool IsValidNamespace(std::string_view ns, ScConfigurationKind kind)
        {
            if (!ns.empty() && (ns[0] == '.' || ns[ns.size() - 1] == '.'))
            {
                return false;
            }

            if (kind != ScConfigurationKind::park)
            {
                if (ns.empty())
                {
                    return false;
                }
                for (size_t i = 1; i < ns.size() - 1; i++)
                {
                    if (ns[i - 1] == '.' && ns[i] == '.')
                    {
                        return false;
                    }
                }
            }

            return true;
        }

        static bool IsValidKey(std::string_view key)
        {
            return !key.empty() && key.find('.') == std::string_view::npos;
        }

        static JSValue getAll(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JSValue jsNamespace = argv[0];
            ConfigurationData* data = gScConfiguration.GetOpaque<ConfigurationData*>(thisVal);

            using namespace JS;

            std::string ns;
            if (JS_IsString(jsNamespace))
            {
                ns = JS::ToStdString(ctx, jsNamespace);
            }
            else if (!JS_IsUndefined(jsNamespace))
            {
                return JS_ThrowPlainError(ctx, "Namespace was invalid.");
            }

            if (IsValidNamespace(ns, data->_kind))
            {
                if (data->_kind == ScConfigurationKind::user)
                {
                    ScopedValue obj = NewObject(ctx);
                    if (ns == "general")
                    {
                        auto& localisationService = GetContext()->GetLocalisationService();
                        auto locale = localisationService.GetCurrentLanguageLocale();
                        SetPropertyStr(ctx, obj.get(), "general.language", NewString(ctx, locale));
                        SetPropertyStr(ctx, obj.get(), "general.showFps", NewBool(ctx, Config::Get().general.showFPS));
                    }
                    return obj.release();
                }
                else
                {
                    auto obj = GetNamespaceObject(ctx, data, ns);
                    if (!JS_IsObject(obj.get()))
                    {
                        return JS_NewObject(ctx);
                    }
                    return obj.release();
                }
            }
            else
            {
                return JS_ThrowPlainError(ctx, "Namespace was invalid.");
            }
        }

        static JSValue get(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_STR(key, ctx, argv[0]);
            JSValueConst defaultValue = argv[1];
            ConfigurationData* data = gScConfiguration.GetOpaque<ConfigurationData*>(thisVal);

            if (data->_kind == ScConfigurationKind::user)
            {
                if (key == "general.language")
                {
                    auto& localisationService = GetContext()->GetLocalisationService();
                    auto locale = localisationService.GetCurrentLanguageLocale();
                    return JS::NewString(ctx, locale).release();
                }
                if (key == "general.showFps")
                {
                    return JS_NewBool(ctx, Config::Get().general.showFPS);
                }
            }
            else
            {
                auto [ns, n] = GetNamespaceAndKey(key);
                if (!IsValidNamespace(ns, data->_kind))
                {
                    return JS_ThrowPlainError(ctx, "Namespace was invalid.");
                }
                else if (!IsValidKey(n))
                {
                    return JS_ThrowPlainError(ctx, "Key was invalid.");
                }
                else
                {
                    auto obj = GetNamespaceObject(ctx, data, ns);
                    if (JS_IsObject(obj.get()))
                    {
                        auto val = JS::GetPropertyStr(ctx, obj.get(), n);
                        if (!JS_IsUndefined(val.get()))
                        {
                            return val.release();
                        }
                    }
                }
            }
            return JS_DupValue(ctx, defaultValue);
        }

        static JSValue set(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_STR(key, ctx, argv[0]);
            JSValueConst value = argv[1];
            ConfigurationData* data = gScConfiguration.GetOpaque<ConfigurationData*>(thisVal);

            if (data->_kind == ScConfigurationKind::user)
            {
                if (key == "general.showFps")
                {
                    if (JS_IsBool(value))
                    {
                        Config::Get().general.showFPS = JS_ToBool(ctx, value) > 0;
                        return JS_UNDEFINED;
                    }
                    else
                    {
                        return JS_ThrowPlainError(ctx, "Invalid value for this property.");
                    }
                }
                else
                {
                    return JS_ThrowPlainError(ctx, "Property does not exist.");
                }
            }
            else
            {
                auto [ns, n] = GetNamespaceAndKey(key);
                if (!IsValidNamespace(ns, data->_kind))
                {
                    return JS_ThrowPlainError(ctx, "Namespace was invalid.");
                }
                else if (!IsValidKey(n))
                {
                    return JS_ThrowPlainError(ctx, "Key was invalid.");
                }
                else
                {
                    // We try to stringify the object first, so we can reject malformed entries before they break the entire
                    // storage.
                    JS::ScopedValue json(ctx, JS_JSONStringify(ctx, value, JS_UNDEFINED, JS_UNDEFINED));

                    auto obj = GetOrCreateNamespaceObject(ctx, data, ns);
                    JS::SetPropertyStr(ctx, obj.get(), n, JS::ScopedValue(ctx, JS_DupValue(ctx, value)));

                    auto& scriptEngine = GetContext()->GetScriptEngine();
                    scriptEngine.SaveSharedStorage(ctx);
                    return JS_UNDEFINED;
                }
            }
        }

        static JSValue has(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            std::array newArgs = { argv[0], JS_UNDEFINED };
            auto val = get(ctx, thisVal, 2, newArgs.data());
            if (JS_IsException(val))
            {
                return val;
            }
            bool retval = !JS_IsUndefined(val);
            JS_FreeValue(ctx, val);
            return JS_NewBool(ctx, retval);
        }

    public:
        // context.configuration
        JSValue New(JSContext* ctx)
        {
            return MakeWithOpaque(ctx, new ConfigurationData{ ScConfigurationKind::user, {} });
        }

        // context.sharedStorage / context.getParkStorage
        JSValue New(JSContext* ctx, ScConfigurationKind kind, std::string_view pluginName = {})
        {
            return MakeWithOpaque(ctx, new ConfigurationData{ kind, std::string(pluginName) });
        }

        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry funcs[] = {
                JS_CFUNC_DEF("getAll", 1, ScConfiguration::getAll),
                JS_CFUNC_DEF("get", 2, ScConfiguration::get),
                JS_CFUNC_DEF("set", 2, ScConfiguration::set),
                JS_CFUNC_DEF("has", 1, ScConfiguration::has),
            };
            RegisterBase(ctx, "Configuration", Finalize, funcs);
        }

        static void Finalize(JSRuntime* rt, JSValue thisVal)
        {
            ConfigurationData* data = gScConfiguration.GetOpaque<ConfigurationData*>(thisVal);
            if (data)
                delete data;
        }

    private:
    };
} // namespace OpenRCT2::Scripting

#endif

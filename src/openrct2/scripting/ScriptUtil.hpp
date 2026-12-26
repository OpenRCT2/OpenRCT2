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

    #include "../interface/ScreenCoords.hpp"
    #include "../world/Location.hpp"
    #include "QuickJS.hpp"

    #include <optional>
    #include <string>
    #include <string_view>
    #include <utility>

namespace OpenRCT2::Scripting
{
    struct JSCallback
    {
        JSContext* context = nullptr;
        JSValue callback = JS_UNDEFINED;

        JSCallback() = default;

        JSCallback(JSContext* ctx, JSValue func)
            : context(ctx)
            , callback(ctx && JS_IsFunction(ctx, func) ? JS_DupValue(ctx, func) : JS_UNDEFINED)
        {
        }

        JSCallback(const JSCallback& other)
            : context(other.context)
            , callback(
                  other.context && JS_IsFunction(other.context, other.callback) ? JS_DupValue(other.context, other.callback)
                                                                                : JS_UNDEFINED)
        {
        }

        JSCallback(JSCallback&& other) noexcept
            : context(other.context)
            , callback(other.callback)
        {
            other.context = nullptr;
            other.callback = JS_UNDEFINED;
        }

        JSCallback& operator=(const JSCallback& other)
        {
            if (this != &other)
            {
                if (context)
                {
                    JS_FreeValue(context, callback);
                }
                context = other.context;
                callback = JS_DupValue(other.context, other.callback);
            }
            return *this;
        }

        JSCallback& operator=(JSCallback&& other) noexcept
        {
            if (this != &other)
            {
                if (context)
                {
                    JS_FreeValue(context, callback);
                }
                context = other.context;
                callback = other.callback;
                other.context = nullptr;
                other.callback = JS_UNDEFINED;
            }
            return *this;
        }

        bool IsValid() const
        {
            return context && JS_IsFunction(context, callback);
        }

        ~JSCallback() noexcept
        {
            if (context)
            {
                JS_FreeValue(context, callback);
            }
        }
    };

    // RAII wrapper around JSValue, working like std::unique_ptr. Adopts ownership of the variable, unless released.
    class JSScopedValue
    {
    public:
        JSScopedValue() = default;

        explicit JSScopedValue(JSRuntime* runtime, JSValue value = JS_UNDEFINED)
            : _runtime(runtime)
            , _value(value)
        {
        }

        explicit JSScopedValue(JSContext* context, JSValue value = JS_UNDEFINED)
            : JSScopedValue(JS_GetRuntime(context), value)
        {
        }

        ~JSScopedValue()
        {
            if (_runtime)
            {
                JS_FreeValueRT(_runtime, _value);
            }
        }

        JSScopedValue(const JSScopedValue&) = delete;
        JSScopedValue& operator=(const JSScopedValue&) = delete;

        JSScopedValue(JSScopedValue&& other) noexcept
            : _runtime(other._runtime)
            , _value(std::exchange(other._value, JS_UNDEFINED))
        {
        }

        JSScopedValue& operator=(JSScopedValue&& other) noexcept
        {
            if (this != &other)
            {
                reset();
                _runtime = other._runtime;
                _value = std::exchange(other._value, JS_UNDEFINED);
            }
            return *this;
        }

        JSValueConst get() const
        {
            return _value;
        }

        JSValue release()
        {
            return std::exchange(_value, JS_UNDEFINED);
        }

        void reset(JSValue value = JS_UNDEFINED)
        {
            if (_runtime)
            {
                JS_FreeValueRT(_runtime, _value);
            }
            _value = value;
        }

        void reset(JSRuntime* runtime, JSValue value = JS_UNDEFINED)
        {
            if (_runtime)
            {
                JS_FreeValueRT(_runtime, _value);
            }
            _runtime = runtime;
            _value = value;
        }

    private:
        JSRuntime* _runtime = nullptr;
        JSValue _value = JS_UNDEFINED;
    };

    // Like JS_GetPropertyStr, but accepts a string view
    inline JSValue JSGetPropertyStrView(JSContext* ctx, JSValueConst this_obj, std::string_view prop) noexcept
    {
        JSAtom atom = JS_NewAtomLen(ctx, prop.data(), prop.length());
        if (atom == JS_ATOM_NULL)
            return JS_EXCEPTION;
        JSValue ret = JS_GetProperty(ctx, this_obj, atom);
        JS_FreeAtom(ctx, atom);
        return ret;
    }

    inline JSCallback JSToCallback(JSContext* ctx, JSValue obj, std::string_view name)
    {
        JSValue property = JSGetPropertyStrView(ctx, obj, name);
        JSCallback out(ctx, property);
        JS_FreeValue(ctx, property);
        return out;
    }

    inline std::string JSToStdString(JSContext* ctx, JSValue obj)
    {
        std::string str;
        size_t len;
        if (const char* buf = JS_ToCStringLen(ctx, &len, obj))
        {
            str.assign(buf, len);
            JS_FreeCString(ctx, buf);
        }
        return str;
    }

    inline std::string JSToStdString(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        std::string output = JSToStdString(ctx, val);
        JS_FreeValue(ctx, val);
        return output;
    }

    inline JSValue JSFromStdString(JSContext* ctx, const std::string_view str)
    {
        return JS_NewStringLen(ctx, str.data(), str.length());
    }

    inline std::optional<std::string> JSToOptionalStdString(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        std::optional<std::string> output;
        if (JS_IsString(val))
        {
            output.emplace(JSToStdString(ctx, val));
        }
        JS_FreeValue(ctx, val);
        return output;
    }

    inline std::optional<int32_t> JSToOptionalInt(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        std::optional<int32_t> output;
        if (JS_IsNumber(val))
        {
            int32_t v;
            if (JS_ToInt32(ctx, &v, val) >= 0)
            {
                output.emplace(v);
            }
        }
        JS_FreeValue(ctx, val);
        return output;
    }

    inline std::optional<int64_t> JSToOptionalInt64(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        std::optional<int64_t> output;
        if (JS_IsNumber(val))
        {
            int64_t v;
            if (JS_ToInt64(ctx, &v, val) >= 0)
            {
                output.emplace(v);
            }
        }
        JS_FreeValue(ctx, val);
        return output;
    }

    inline std::optional<uint32_t> JSToOptionalUint(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        std::optional<uint32_t> output;
        if (JS_IsNumber(val))
        {
            uint32_t v;
            if (JS_ToUint32(ctx, &v, val) >= 0)
            {
                output.emplace(v);
            }
        }
        JS_FreeValue(ctx, val);
        return output;
    }

    inline std::optional<bool> JSToOptionalBool(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        std::optional<bool> output;
        if (JS_IsBool(val))
        {
            int32_t v = JS_ToBool(ctx, val);
            if (v >= 0)
            {
                output.emplace(v != 0);
            }
        }
        JS_FreeValue(ctx, val);
        return output;
    }

    template<typename Callback>
    inline void JSIterateArray(JSContext* ctx, JSValue val, Callback callback)
    {
        if (JS_IsArray(val))
        {
            int64_t arrayLen;
            if (JS_GetLength(ctx, val, &arrayLen) >= 0)
            {
                for (int64_t i = 0; i < arrayLen; i++)
                {
                    JSValue elem = JS_GetPropertyInt64(ctx, val, i);
                    callback(ctx, elem);
                    JS_FreeValue(ctx, elem);
                }
            }
        }
    }

    template<typename Callback>
    inline void JSIterateArray(JSContext* ctx, JSValue obj, std::string_view property, Callback callback)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        JSIterateArray(ctx, val, std::move(callback));
        JS_FreeValue(ctx, val);
    }

    inline int32_t JSToInt(JSContext* ctx, JSValue val)
    {
        int32_t output = -1;
        if (JS_IsNumber(val))
        {
            JS_ToInt32(ctx, &output, val);
        }
        return output;
    }

    inline int32_t JSToInt(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        int32_t output = JSToInt(ctx, val);
        JS_FreeValue(ctx, val);
        return output;
    }

    inline int64_t JSToInt64(JSContext* ctx, JSValue val)
    {
        int64_t output = -1;
        if (JS_IsNumber(val))
        {
            JS_ToInt64(ctx, &output, val);
        }
        return output;
    }

    inline int64_t JSToInt64(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        int64_t output = JSToInt64(ctx, val);
        JS_FreeValue(ctx, val);
        return output;
    }

    inline uint32_t JSToUint(JSContext* ctx, JSValue val)
    {
        uint32_t output = 0;
        if (JS_IsNumber(val))
        {
            JS_ToUint32(ctx, &output, val);
        }
        return output;
    }

    inline uint32_t JSToUint(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        uint32_t output = JSToUint(ctx, val);
        JS_FreeValue(ctx, val);
        return output;
    }

    inline CoordsXY JStoCoordsXY(JSContext* ctx, JSValue obj)
    {
        return { JSToOptionalInt(ctx, obj, "x").value_or(0), JSToOptionalInt(ctx, obj, "y").value_or(0) };
    }

    inline CoordsXY JSToCoordsXY(JSContext* ctx, JSValue obj, std::string_view property)
    {
        JSValue val = JSGetPropertyStrView(ctx, obj, property);
        CoordsXY output = JStoCoordsXY(ctx, val);
        JS_FreeValue(ctx, val);
        return output;
    }

    inline CoordsXYZ JStoCoordsXYZ(JSContext* ctx, JSValue obj)
    {
        CoordsXYZ result;
        if (JS_IsObject(obj))
        {
            result.x = JSToOptionalInt(ctx, obj, "x").value_or(0);
            result.y = JSToOptionalInt(ctx, obj, "y").value_or(0);
            result.z = JSToOptionalInt(ctx, obj, "z").value_or(0);
        }
        else
        {
            result.setNull();
        }
        return result;
    }

    inline CoordsXYZD JStoCoordsXYZD(JSContext* ctx, JSValue obj)
    {
        CoordsXYZD result;
        if (JS_IsObject(obj))
        {
            result = CoordsXYZD(JStoCoordsXYZ(ctx, obj), JSToOptionalInt(ctx, obj, "direction").value_or(0));
        }
        else
        {
            result.setNull();
        }
        return result;
    }

    inline JSValue ToJSValue(JSContext* ctx, uint8_t val)
    {
        return JS_NewInt32(ctx, val);
    }

    inline JSValue ToJSValue(JSContext* ctx, const CoordsXY& coords)
    {
        JSValue obj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, obj, "x", JS_NewInt32(ctx, coords.x));
        JS_SetPropertyStr(ctx, obj, "y", JS_NewInt32(ctx, coords.y));
        return obj;
    }

    inline JSValue ToJSValue(JSContext* ctx, const TileCoordsXY& coords)
    {
        JSValue obj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, obj, "x", JS_NewInt32(ctx, coords.x));
        JS_SetPropertyStr(ctx, obj, "y", JS_NewInt32(ctx, coords.y));
        return obj;
    }

    inline JSValue ToJSValue(JSContext* ctx, const ScreenCoordsXY& coords)
    {
        JSValue obj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, obj, "x", JS_NewInt32(ctx, coords.x));
        JS_SetPropertyStr(ctx, obj, "y", JS_NewInt32(ctx, coords.y));
        return obj;
    }

    inline JSValue ToJSValue(JSContext* ctx, const ScreenSize& size)
    {
        JSValue obj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, obj, "width", JS_NewInt32(ctx, size.width));
        JS_SetPropertyStr(ctx, obj, "height", JS_NewInt32(ctx, size.height));
        return obj;
    }

    inline JSValue ToJSValue(JSContext* ctx, const CoordsXYZ& value)
    {
        if (value.isNull())
        {
            return JS_NULL;
        }

        JSValue obj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, obj, "x", JS_NewInt32(ctx, value.x));
        JS_SetPropertyStr(ctx, obj, "y", JS_NewInt32(ctx, value.y));
        JS_SetPropertyStr(ctx, obj, "z", JS_NewInt32(ctx, value.z));
        return obj;
    }

    inline JSValue ToJSValue(JSContext* ctx, const CoordsXYZD& value)
    {
        if (value.isNull())
        {
            return JS_NULL;
        }

        JSValue obj = ToJSValue(ctx, static_cast<const CoordsXYZ&>(value));
        JS_SetPropertyStr(ctx, obj, "direction", JS_NewUint32(ctx, value.direction));
        return obj;
    }

    template<typename T>
    JSValue ToJSValue(JSContext* ctx, const std::optional<T>& value)
    {
        return value ? ToJSValue(ctx, *value) : JS_NULL;
    }

    // NOLINTBEGIN(cppcoreguidelines-macro-usage)
    #define JS_THROW_IF_GAME_STATE_NOT_MUTABLE()                                                                               \
        if (!Scripting::IsGameStateMutable())                                                                                  \
        {                                                                                                                      \
            return JS_ThrowPlainError(ctx, "Game state is not mutable in this context.");                                      \
        }

    #define JS_NULL_DURING_METADATA_DISCOVERY(plugin)                                                                          \
        if (plugin)                                                                                                            \
        {                                                                                                                      \
            if (plugin->IsStopping())                                                                                          \
            {                                                                                                                  \
                return JS_ThrowPlainError(ctx, "Plugin is stopping.");                                                         \
            }                                                                                                                  \
            if (plugin->IsMetadataDiscovery())                                                                                 \
            {                                                                                                                  \
                return JS_NULL;                                                                                                \
            }                                                                                                                  \
        }

    #define JS_VOID_DURING_METADATA_DISCOVERY(plugin)                                                                          \
        if (plugin)                                                                                                            \
        {                                                                                                                      \
            if (plugin->IsStopping())                                                                                          \
            {                                                                                                                  \
                return JS_ThrowPlainError(ctx, "Plugin is stopping.");                                                         \
            }                                                                                                                  \
            if (plugin->IsMetadataDiscovery())                                                                                 \
            {                                                                                                                  \
                return JS_UNDEFINED;                                                                                           \
            }                                                                                                                  \
        }

    #define JS_UNPACK_INT32(var, ctx, val)                                                                                     \
        int32_t var;                                                                                                           \
        if (!JS_IsNumber(val))                                                                                                 \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected number");                                                                  \
        }                                                                                                                      \
        if (JS_ToInt32(ctx, &var, val) < 0)                                                                                    \
        {                                                                                                                      \
            return JS_EXCEPTION;                                                                                               \
        }

    #define JS_UNPACK_INT64(var, ctx, val)                                                                                     \
        int64_t var;                                                                                                           \
        if (!JS_IsNumber(val))                                                                                                 \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected number");                                                                  \
        }                                                                                                                      \
        if (JS_ToInt64(ctx, &var, val) < 0)                                                                                    \
        {                                                                                                                      \
            return JS_EXCEPTION;                                                                                               \
        }

    #define JS_UNPACK_UINT32(var, ctx, val)                                                                                    \
        uint32_t var;                                                                                                          \
        if (!JS_IsNumber(val))                                                                                                 \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected number");                                                                  \
        }                                                                                                                      \
        if (JS_ToUint32(ctx, &var, val) < 0)                                                                                   \
        {                                                                                                                      \
            return JS_EXCEPTION;                                                                                               \
        }

    #define JS_UNPACK_MONEY64(var, ctx, val)                                                                                   \
        money64 var;                                                                                                           \
        if (!JS_IsNumber(val))                                                                                                 \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected number");                                                                  \
        }                                                                                                                      \
        if (JS_ToInt64(ctx, &var, val) < 0)                                                                                    \
        {                                                                                                                      \
            return JS_EXCEPTION;                                                                                               \
        }

    #define JS_UNPACK_STR(var, ctx, val)                                                                                       \
        std::string var;                                                                                                       \
        if (!JS_IsString(val))                                                                                                 \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected string");                                                                  \
        }                                                                                                                      \
        {                                                                                                                      \
            size_t len;                                                                                                        \
            if (const char* buf = JS_ToCStringLen(ctx, &len, val))                                                             \
            {                                                                                                                  \
                var.assign(buf, len);                                                                                          \
                JS_FreeCString(ctx, buf);                                                                                      \
            }                                                                                                                  \
            else                                                                                                               \
            {                                                                                                                  \
                return JS_EXCEPTION;                                                                                           \
            }                                                                                                                  \
        }

    #define JS_UNPACK_BOOL(var, ctx, val)                                                                                      \
        bool var;                                                                                                              \
        if (!JS_IsBool(val))                                                                                                   \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected boolean");                                                                 \
        }                                                                                                                      \
        {                                                                                                                      \
            const int result = JS_ToBool(ctx, val);                                                                            \
            if (result < 0)                                                                                                    \
            {                                                                                                                  \
                return JS_EXCEPTION;                                                                                           \
            }                                                                                                                  \
            var = result != 0;                                                                                                 \
        }

    #define JS_UNPACK_ARRAY(var, ctx, val)                                                                                     \
        JSValue var = val;                                                                                                     \
        if (!JS_IsArray(val))                                                                                                  \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected array");                                                                   \
        }

    #define JS_UNPACK_CALLBACK(var, ctx, val)                                                                                  \
        JSCallback var(ctx, val);                                                                                              \
        if (!var.IsValid())                                                                                                    \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected function");                                                                \
        }

    #define JS_UNPACK_OBJECT(var, ctx, val)                                                                                    \
        JSValue var = val;                                                                                                     \
        if (!JS_IsObject(var))                                                                                                 \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected object");                                                                  \
        }
    // NOLINTEND(cppcoreguidelines-macro-usage)
} // namespace OpenRCT2::Scripting

#endif

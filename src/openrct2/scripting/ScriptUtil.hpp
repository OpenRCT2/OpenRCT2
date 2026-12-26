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

    #include <memory>
    #include <optional>
    #include <string>
    #include <string_view>
    #include <type_traits>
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
        JSScopedValue() noexcept = default;

        explicit JSScopedValue(JSRuntime* runtime, JSValue value = JS_UNDEFINED) noexcept
            : _runtime(runtime)
            , _value(value)
        {
        }

        explicit JSScopedValue(JSContext* context, JSValue value = JS_UNDEFINED) noexcept
            : JSScopedValue(JS_GetRuntime(context), value)
        {
        }

        ~JSScopedValue() noexcept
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

        JSValueConst get() const noexcept
        {
            return _value;
        }

        [[nodiscard]] JSValue release() noexcept
        {
            return std::exchange(_value, JS_UNDEFINED);
        }

        void reset(JSValue value = JS_UNDEFINED) noexcept
        {
            if (_runtime)
            {
                JS_FreeValueRT(_runtime, _value);
            }
            _value = value;
        }

        void reset(JSRuntime* runtime, JSValue value = JS_UNDEFINED) noexcept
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

    inline JSCallback JSToCallback(JSContext* ctx, JSValueConst obj, std::string_view name)
    {
        JSValue property = JSGetPropertyStrView(ctx, obj, name);
        JSCallback out(ctx, property);
        JS_FreeValue(ctx, property);
        return out;
    }

    namespace Detail
    {
        struct JSCStringDeleter
        {
            JSContext* _ctx;

            void operator()(const char* str) const noexcept
            {
                JS_FreeCString(_ctx, str);
            }
        };

        inline auto MakeScopedCStringLen(JSContext* ctx, size_t* plen, JSValueConst val1)
        {
            return std::unique_ptr<const char, JSCStringDeleter>(JS_ToCStringLen(ctx, plen, val1), JSCStringDeleter{ ctx });
        }

        inline void ThrowIfIsException(JSValueConst val)
        {
            if (JS_IsException(val))
            {
                throw JSInternalException();
            }
        }

        inline void ThrowIfIsException(const JSScopedValue& val)
        {
            if (JS_IsException(val.get()))
            {
                throw JSInternalException();
            }
        }

        inline void ThrowIfFailed(int val)
        {
            if (val < 0)
            {
                throw JSInternalException();
            }
        }

        inline void ThrowIfNull(const void* val)
        {
            if (val == nullptr)
            {
                throw JSInternalException();
            }
        }

        template<typename T, typename D>
        inline void ThrowIfNull(const std::unique_ptr<T, D>& val)
        {
            if (!val)
            {
                throw JSInternalException();
            }
        }

        inline auto JSToStdString(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsString(val))
            {
                throw JSTypeException(ctx, "Expected string");
            }

            size_t len;
            auto buf = MakeScopedCStringLen(ctx, &len, val);
            ThrowIfNull(buf);
            return std::string(buf.get(), len);
        }

        template<bool kIsOptional>
        inline auto JSToStdString(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<std::string>, std::string>
        {
            JSScopedValue val(ctx, JSGetPropertyStrView(ctx, obj, property));
            ThrowIfIsException(val);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsString(val.get()))
            {
                throw JSTypeException(ctx, "'{}' expected string", property);
            }

            size_t len;
            auto buf = MakeScopedCStringLen(ctx, &len, val.get());
            ThrowIfNull(buf);
            if constexpr (kIsOptional)
            {
                return std::make_optional<std::string>(buf.get(), len);
            }
            else
            {
                return std::string(buf.get(), len);
            }
        }

        inline auto JSToInt(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsNumber(val))
            {
                throw JSTypeException(ctx, "Expected number");
            }
            int32_t v;
            ThrowIfFailed(JS_ToInt32(ctx, &v, val));
            return v;
        }

        template<bool kIsOptional>
        inline auto JSToInt(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<int32_t>, int32_t>
        {
            JSScopedValue val(ctx, JSGetPropertyStrView(ctx, obj, property));
            ThrowIfIsException(val);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsNumber(val.get()))
            {
                throw JSTypeException(ctx, "'{}' expected number", property);
            }
            int32_t v;
            ThrowIfFailed(JS_ToInt32(ctx, &v, val.get()));
            return v;
        }

        inline auto JSToUint(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsNumber(val))
            {
                throw JSTypeException(ctx, "Expected number");
            }
            uint32_t v;
            ThrowIfFailed(JS_ToUint32(ctx, &v, val));
            return v;
        }

        template<bool kIsOptional>
        inline auto JSToUint(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<uint32_t>, uint32_t>
        {
            JSScopedValue val(ctx, JSGetPropertyStrView(ctx, obj, property));
            ThrowIfIsException(val);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsNumber(val.get()))
            {
                throw JSTypeException(ctx, "'{}' expected number", property);
            }
            uint32_t v;
            ThrowIfFailed(JS_ToUint32(ctx, &v, val.get()));
            return v;
        }

        inline auto JSToInt64(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsNumber(val))
            {
                throw JSTypeException(ctx, "Expected number");
            }
            int64_t v;
            ThrowIfFailed(JS_ToInt64(ctx, &v, val));
            return v;
        }

        template<bool kIsOptional>
        inline auto JSToInt64(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<int64_t>, int64_t>
        {
            JSScopedValue val(ctx, JSGetPropertyStrView(ctx, obj, property));
            ThrowIfIsException(val);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsNumber(val.get()))
            {
                throw JSTypeException(ctx, "'{}' expected number", property);
            }
            int64_t v;
            ThrowIfFailed(JS_ToInt64(ctx, &v, val.get()));
            return v;
        }

        inline auto JSToBool(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsBool(val))
            {
                throw JSTypeException(ctx, "Expected boolean");
            }
            int v = JS_ToBool(ctx, val);
            ThrowIfFailed(v);
            return v != 0;
        }

        template<bool kIsOptional>
        inline auto JSToBool(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<bool>, bool>
        {
            JSScopedValue val(ctx, JSGetPropertyStrView(ctx, obj, property));
            ThrowIfIsException(val);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsBool(val.get()))
            {
                throw JSTypeException(ctx, "'{}' expected boolean", property);
            }
            int v = JS_ToBool(ctx, val.get());
            ThrowIfFailed(v);
            return v != 0;
        }

    } // namespace Detail

    inline std::string JSToStdString(JSContext* ctx, JSValueConst obj)
    {
        return Detail::JSToStdString(ctx, obj);
    }

    inline std::string JSToStdString(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToStdString<false>(ctx, obj, property);
    }

    inline JSValue JSFromStdString(JSContext* ctx, const std::string_view str) noexcept
    {
        return JS_NewStringLen(ctx, str.empty() ? "" : str.data(), str.length());
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<std::string> JSToOptionalStdString(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToStdString<true>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<int32_t> JSToOptionalInt(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToInt<true>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<int64_t> JSToOptionalInt64(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToInt64<true>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<uint32_t> JSToOptionalUint(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToUint<true>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<bool> JSToOptionalBool(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToBool<true>(ctx, obj, property);
    }

    template<typename Callback>
    inline void JSIterateArray(JSContext* ctx, JSValueConst val, Callback callback)
    {
        if (JS_IsArray(val))
        {
            int64_t arrayLen;
            Detail::ThrowIfFailed(JS_GetLength(ctx, val, &arrayLen));

            for (int64_t i = 0; i < arrayLen; i++)
            {
                JSScopedValue elem(ctx, JS_GetPropertyInt64(ctx, val, i));
                Detail::ThrowIfIsException(elem);
                callback(ctx, elem.get());
            }
        }
    }

    template<typename Callback>
    inline void JSIterateArray(JSContext* ctx, JSValueConst obj, std::string_view property, Callback callback)
    {
        JSScopedValue val(ctx, JSGetPropertyStrView(ctx, obj, property));
        Detail::ThrowIfIsException(val);
        JSIterateArray(ctx, val.get(), std::move(callback));
    }

    inline int32_t JSToInt(JSContext* ctx, JSValueConst val)
    {
        return Detail::JSToInt(ctx, val);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline int32_t JSToInt(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToInt<false>(ctx, obj, property);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline int64_t JSToInt64(JSContext* ctx, JSValueConst val)
    {
        return Detail::JSToInt64(ctx, val);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline int64_t JSToInt64(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToInt64<false>(ctx, obj, property);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline uint32_t JSToUint(JSContext* ctx, JSValueConst val)
    {
        return Detail::JSToUint(ctx, val);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline uint32_t JSToUint(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::JSToUint<false>(ctx, obj, property);
    }

    inline CoordsXY JStoCoordsXY(JSContext* ctx, JSValueConst obj)
    {
        return { JSToOptionalInt(ctx, obj, "x").value_or(0), JSToOptionalInt(ctx, obj, "y").value_or(0) };
    }

    inline CoordsXY JSToCoordsXY(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        JSScopedValue val(ctx, JSGetPropertyStrView(ctx, obj, property));
        Detail::ThrowIfIsException(val);
        return JStoCoordsXY(ctx, val.get());
    }

    inline CoordsXYZ JStoCoordsXYZ(JSContext* ctx, JSValueConst obj)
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

    inline CoordsXYZD JStoCoordsXYZD(JSContext* ctx, JSValueConst obj)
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

    inline JSValue ToJSValue(JSContext* ctx, uint8_t val) noexcept
    {
        return JS_NewInt32(ctx, val);
    }

    inline JSValue ToJSValue(JSContext* ctx, const CoordsXY& coords)
    {
        JSScopedValue obj(ctx, JS_NewObject(ctx));
        Detail::ThrowIfIsException(obj);
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "x", JS_NewInt32(ctx, coords.x)));
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "y", JS_NewInt32(ctx, coords.y)));
        return obj.release();
    }

    inline JSValue ToJSValue(JSContext* ctx, const TileCoordsXY& coords)
    {
        JSScopedValue obj(ctx, JS_NewObject(ctx));
        Detail::ThrowIfIsException(obj);
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "x", JS_NewInt32(ctx, coords.x)));
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "y", JS_NewInt32(ctx, coords.y)));
        return obj.release();
    }

    inline JSValue ToJSValue(JSContext* ctx, const ScreenCoordsXY& coords)
    {
        JSScopedValue obj(ctx, JS_NewObject(ctx));
        Detail::ThrowIfIsException(obj);
        JS_SetPropertyStr(ctx, obj.get(), "x", JS_NewInt32(ctx, coords.x));
        JS_SetPropertyStr(ctx, obj.get(), "y", JS_NewInt32(ctx, coords.y));
        return obj.release();
    }

    inline JSValue ToJSValue(JSContext* ctx, const ScreenSize& size)
    {
        JSScopedValue obj(ctx, JS_NewObject(ctx));
        Detail::ThrowIfIsException(obj);
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "width", JS_NewInt32(ctx, size.width)));
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "height", JS_NewInt32(ctx, size.height)));
        return obj.release();
    }

    inline JSValue ToJSValue(JSContext* ctx, const CoordsXYZ& value)
    {
        if (value.isNull())
        {
            return JS_NULL;
        }

        JSScopedValue obj(ctx, JS_NewObject(ctx));
        Detail::ThrowIfIsException(obj);
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "x", JS_NewInt32(ctx, value.x)));
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "y", JS_NewInt32(ctx, value.y)));
        Detail::ThrowIfFailed(JS_SetPropertyStr(ctx, obj.get(), "z", JS_NewInt32(ctx, value.z)));
        return obj.release();
    }

    inline JSValue ToJSValue(JSContext* ctx, const CoordsXYZD& value)
    {
        if (value.isNull())
        {
            return JS_NULL;
        }

        JSScopedValue obj(ctx, ToJSValue(ctx, static_cast<const CoordsXYZ&>(value)));
        Detail::ThrowIfIsException(obj);
        JS_SetPropertyStr(ctx, obj.get(), "direction", JS_NewUint32(ctx, value.direction));
        return obj.release();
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

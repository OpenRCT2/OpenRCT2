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
    #include <span>
    #include <string>
    #include <string_view>
    #include <type_traits>
    #include <utility>

// Items in the JS namespace are C++ takes on JS_ functions and types from QuickJS.
// They work as lightweight exception-safe wrappers, with a few changes:
// * STL types are used where appropriate
// * Error codes and JS_EXCEPTION are never returned from those utils. Instead, subclasses of JS::Exception are thrown.
namespace OpenRCT2::Scripting::JS
{
    struct Callback
    {
        JSContext* context = nullptr;
        JSValue callback = JS_UNDEFINED;

        Callback() = default;

        Callback(JSContext* ctx, JSValue func)
            : context(ctx)
            , callback(ctx && JS_IsFunction(ctx, func) ? JS_DupValue(ctx, func) : JS_UNDEFINED)
        {
        }

        Callback(const Callback& other)
            : context(other.context)
            , callback(
                  other.context && JS_IsFunction(other.context, other.callback) ? JS_DupValue(other.context, other.callback)
                                                                                : JS_UNDEFINED)
        {
        }

        Callback(Callback&& other) noexcept
            : context(other.context)
            , callback(other.callback)
        {
            other.context = nullptr;
            other.callback = JS_UNDEFINED;
        }

        Callback& operator=(const Callback& other)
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

        Callback& operator=(Callback&& other) noexcept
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

        ~Callback() noexcept
        {
            if (context)
            {
                JS_FreeValue(context, callback);
            }
        }
    };

    // RAII wrapper around JSValue, working like std::unique_ptr. Adopts ownership of the variable, unless released.
    // Throws JS::InternalException if JS_EXCEPTION gets assigned to it.
    class ScopedValue
    {
    public:
        ScopedValue() noexcept = default;

        explicit ScopedValue(JSRuntime* runtime, JSValue value = JS_UNDEFINED)
            : _runtime(runtime)
            , _value(value)
        {
            ThrowIfIsException(value);
        }

        explicit ScopedValue(JSContext* context, JSValue value = JS_UNDEFINED)
            : ScopedValue(JS_GetRuntime(context), value)
        {
        }

        ~ScopedValue() noexcept
        {
            if (_runtime)
            {
                JS_FreeValueRT(_runtime, _value);
            }
        }

        ScopedValue(const ScopedValue&) = delete;
        ScopedValue& operator=(const ScopedValue&) = delete;

        ScopedValue(ScopedValue&& other) noexcept
            : _runtime(other._runtime)
            , _value(std::exchange(other._value, JS_UNDEFINED))
        {
        }

        ScopedValue& operator=(ScopedValue&& other) noexcept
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

        void reset(JSValue value = JS_UNDEFINED)
        {
            ThrowIfIsException(value);

            if (_runtime)
            {
                JS_FreeValueRT(_runtime, _value);
            }
            _value = value;
        }

        void reset(JSRuntime* runtime, JSValue value = JS_UNDEFINED)
        {
            reset(value);
            _runtime = runtime;
        }

        ScopedValue duplicate() const
        {
            return ScopedValue(_runtime, JS_DupValueRT(_runtime, _value));
        }

    private:
        JSRuntime* _runtime = nullptr;
        JSValue _value = JS_UNDEFINED;
    };

    inline ScopedValue Exception::extract(JSContext* ctx) const
    {
        return ScopedValue(ctx, JS_GetException(ctx));
    }

    inline ScopedValue GetPropertyStr(JSContext* ctx, JSValueConst this_obj, std::string_view prop)
    {
        JSAtom atom = JS_NewAtomLen(ctx, prop.data(), prop.length());
        if (atom == JS_ATOM_NULL)
            throw InternalException();
        JSValue ret = JS_GetProperty(ctx, this_obj, atom);
        JS_FreeAtom(ctx, atom);
        return ScopedValue(ctx, ret);
    }

    inline ScopedValue GetPropertyUint32(JSContext* ctx, JSValueConst this_obj, uint32_t idx)
    {
        return ScopedValue(ctx, JS_GetPropertyUint32(ctx, this_obj, idx));
    }

    inline ScopedValue GetPropertyInt64(JSContext* ctx, JSValueConst this_obj, int64_t idx)
    {
        return ScopedValue(ctx, JS_GetPropertyInt64(ctx, this_obj, idx));
    }

    inline void SetPropertyStr(JSContext* ctx, JSValueConst this_obj, std::string_view prop, ScopedValue val)
    {
        JSAtom atom = JS_NewAtomLen(ctx, prop.data(), prop.length());
        if (atom == JS_ATOM_NULL)
            throw InternalException();

        int result = JS_SetProperty(ctx, this_obj, atom, val.release());
        JS_FreeAtom(ctx, atom);
        ThrowIfFailed(result);
    }

    inline void SetPropertyUint32(JSContext* ctx, JSValueConst this_obj, uint32_t idx, ScopedValue val)
    {
        ThrowIfFailed(JS_SetPropertyUint32(ctx, this_obj, idx, val.release()));
    }

    inline void SetPropertyInt64(JSContext* ctx, JSValueConst this_obj, int64_t idx, ScopedValue val)
    {
        ThrowIfFailed(JS_SetPropertyInt64(ctx, this_obj, idx, val.release()));
    }

    inline ScopedValue NewObject(JSContext* ctx)
    {
        return ScopedValue(ctx, JS_NewObject(ctx));
    }

    inline ScopedValue NewArray(JSContext* ctx)
    {
        return ScopedValue(ctx, JS_NewArray(ctx));
    }

    inline ScopedValue NewArray(JSContext* ctx, std::span<ScopedValue> elems)
    {
        ScopedValue result = NewArray(ctx);

        uint32_t index = 0;
        for (auto& elem : elems)
        {
            SetPropertyUint32(ctx, result.get(), index++, std::move(elem));
        }
        return result;
    }

    inline ScopedValue NewBool(JSContext* ctx, bool val)
    {
        return ScopedValue(ctx, JS_NewBool(ctx, val));
    }

    inline ScopedValue NewInt32(JSContext* ctx, int32_t val)
    {
        return ScopedValue(ctx, JS_NewInt32(ctx, val));
    }

    inline ScopedValue NewInt64(JSContext* ctx, int64_t val)
    {
        return ScopedValue(ctx, JS_NewInt64(ctx, val));
    }

    inline ScopedValue NewUint32(JSContext* ctx, uint32_t val)
    {
        return ScopedValue(ctx, JS_NewUint32(ctx, val));
    }

    inline ScopedValue NewFloat64(JSContext* ctx, double val)
    {
        return ScopedValue(ctx, JS_NewFloat64(ctx, val));
    }

    inline ScopedValue NewString(JSContext* ctx, std::string_view str)
    {
        return ScopedValue(ctx, JS_NewStringLen(ctx, str.data(), str.length()));
    }

    inline Callback ToCallback(JSContext* ctx, JSValueConst obj, std::string_view name)
    {
        ScopedValue property = GetPropertyStr(ctx, obj, name);
        Callback out(ctx, property.get());
        return out;
    }

    namespace Detail
    {
        struct CStringDeleter
        {
            JSContext* _ctx;

            void operator()(const char* str) const noexcept
            {
                JS_FreeCString(_ctx, str);
            }
        };

        inline auto MakeScopedCStringLen(JSContext* ctx, size_t* plen, JSValueConst val1)
        {
            return std::unique_ptr<const char, CStringDeleter>(
                ThrowIfNull(JS_ToCStringLen(ctx, plen, val1)), CStringDeleter{ ctx });
        }

        inline auto ToStdString(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsString(val))
            {
                throw TypeException(ctx, "Expected string");
            }

            size_t len;
            auto buf = MakeScopedCStringLen(ctx, &len, val);
            return std::string(buf.get(), len);
        }

        template<bool kIsOptional>
        inline auto ToStdString(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<std::string>, std::string>
        {
            ScopedValue val = GetPropertyStr(ctx, obj, property);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsString(val.get()))
            {
                throw TypeException(ctx, "'{}' expected string", property);
            }

            size_t len;
            auto buf = MakeScopedCStringLen(ctx, &len, val.get());
            if constexpr (kIsOptional)
            {
                return std::make_optional<std::string>(buf.get(), len);
            }
            else
            {
                return std::string(buf.get(), len);
            }
        }

        inline auto ToInt(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsNumber(val))
            {
                throw TypeException(ctx, "Expected number");
            }
            int32_t v;
            ThrowIfFailed(JS_ToInt32(ctx, &v, val));
            return v;
        }

        template<bool kIsOptional>
        inline auto ToInt(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<int32_t>, int32_t>
        {
            ScopedValue val = GetPropertyStr(ctx, obj, property);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsNumber(val.get()))
            {
                throw TypeException(ctx, "'{}' expected number", property);
            }
            int32_t v;
            ThrowIfFailed(JS_ToInt32(ctx, &v, val.get()));
            return v;
        }

        inline auto ToUint(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsNumber(val))
            {
                throw TypeException(ctx, "Expected number");
            }
            uint32_t v;
            ThrowIfFailed(JS_ToUint32(ctx, &v, val));
            return v;
        }

        template<bool kIsOptional>
        inline auto ToUint(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<uint32_t>, uint32_t>
        {
            ScopedValue val = GetPropertyStr(ctx, obj, property);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsNumber(val.get()))
            {
                throw TypeException(ctx, "'{}' expected number", property);
            }
            uint32_t v;
            ThrowIfFailed(JS_ToUint32(ctx, &v, val.get()));
            return v;
        }

        inline auto ToInt64(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsNumber(val))
            {
                throw TypeException(ctx, "Expected number");
            }
            int64_t v;
            ThrowIfFailed(JS_ToInt64(ctx, &v, val));
            return v;
        }

        template<bool kIsOptional>
        inline auto ToInt64(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<int64_t>, int64_t>
        {
            ScopedValue val = GetPropertyStr(ctx, obj, property);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsNumber(val.get()))
            {
                throw TypeException(ctx, "'{}' expected number", property);
            }
            int64_t v;
            ThrowIfFailed(JS_ToInt64(ctx, &v, val.get()));
            return v;
        }

        inline auto ToBool(JSContext* ctx, JSValueConst val)
        {
            if (!JS_IsBool(val))
            {
                throw TypeException(ctx, "Expected boolean");
            }
            int v = JS_ToBool(ctx, val);
            ThrowIfFailed(v);
            return v != 0;
        }

        template<bool kIsOptional>
        inline auto ToBool(JSContext* ctx, JSValueConst obj, std::string_view property)
            -> std::conditional_t<kIsOptional, std::optional<bool>, bool>
        {
            ScopedValue val = GetPropertyStr(ctx, obj, property);
            if constexpr (kIsOptional)
            {
                if (JS_IsUndefined(val.get()))
                {
                    return std::nullopt;
                }
            }
            if (!JS_IsBool(val.get()))
            {
                throw TypeException(ctx, "'{}' expected boolean", property);
            }
            int v = JS_ToBool(ctx, val.get());
            ThrowIfFailed(v);
            return v != 0;
        }

        template<typename Callback>
        inline void IterateArrayProperties(JSContext* ctx, JSValueConst val, Callback callback)
        {
            int64_t arrayLen;
            ThrowIfFailed(JS_GetLength(ctx, val, &arrayLen));

            for (int64_t i = 0; i < arrayLen; i++)
            {
                ScopedValue elem = GetPropertyInt64(ctx, val, i);
                callback(ctx, elem.get());
            }
        }

        template<typename Callback>
        inline void IterateArrayPropertiesN(JSContext* ctx, JSValueConst val, size_t maxCount, Callback callback)
        {
            int64_t arrayLen;
            ThrowIfFailed(JS_GetLength(ctx, val, &arrayLen));

            for (int64_t i = 0; i < arrayLen && std::cmp_less(i, maxCount); i++)
            {
                ScopedValue elem = GetPropertyInt64(ctx, val, i);
                callback(ctx, elem.get());
            }
        }

    } // namespace Detail

    inline std::string ToStdString(JSContext* ctx, JSValueConst obj)
    {
        return Detail::ToStdString(ctx, obj);
    }

    inline std::string ToStdString(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToStdString<false>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<std::string> ToOptionalStdString(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToStdString<true>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<int32_t> ToOptionalInt(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToInt<true>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<int64_t> ToOptionalInt64(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToInt64<true>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<uint32_t> ToOptionalUint(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToUint<true>(ctx, obj, property);
    }

    // Throws on error or type mismatch, nullopt if the value is absent
    inline std::optional<bool> ToOptionalBool(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToBool<true>(ctx, obj, property);
    }

    inline auto MakeScopedCStringLen(JSContext* ctx, size_t* plen, JSValueConst val1)
    {
        return Detail::MakeScopedCStringLen(ctx, plen, val1);
    }

    template<typename Callback>
    inline void IterateArray(JSContext* ctx, JSValueConst val, Callback callback)
    {
        if (JS_IsUndefined(val))
        {
            return;
        }

        if (!JS_IsArray(val))
        {
            throw TypeException(ctx, "Expected array");
        }

        Detail::IterateArrayProperties(ctx, val, std::move(callback));
    }

    template<typename Callback>
    inline void IterateArray(JSContext* ctx, JSValueConst obj, std::string_view property, Callback callback)
    {
        ScopedValue val = GetPropertyStr(ctx, obj, property);
        if (JS_IsUndefined(val.get()))
        {
            return;
        }

        if (!JS_IsArray(val.get()))
        {
            throw TypeException(ctx, "'{}' expected array", property);
        }

        Detail::IterateArrayProperties(ctx, val.get(), std::move(callback));
    }

    template<typename Callback>
    inline void IterateArrayN(JSContext* ctx, JSValueConst val, size_t maxCount, Callback callback)
    {
        if (JS_IsUndefined(val))
        {
            return;
        }

        if (!JS_IsArray(val))
        {
            throw TypeException(ctx, "Expected array");
        }

        Detail::IterateArrayPropertiesN(ctx, val, maxCount, std::move(callback));
    }

    template<typename Callback>
    inline void IterateArrayN(JSContext* ctx, JSValueConst obj, size_t maxCount, std::string_view property, Callback callback)
    {
        ScopedValue val = GetPropertyStr(ctx, obj, property);
        if (JS_IsUndefined(val.get()))
        {
            return;
        }

        if (!JS_IsArray(val.get()))
        {
            throw TypeException(ctx, "'{}' expected array", property);
        }

        Detail::IterateArrayPropertiesN(ctx, val.get(), maxCount, std::move(callback));
    }

    inline int32_t ToInt(JSContext* ctx, JSValueConst val)
    {
        return Detail::ToInt(ctx, val);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline int32_t ToInt(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToInt<false>(ctx, obj, property);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline int64_t ToInt64(JSContext* ctx, JSValueConst val)
    {
        return Detail::ToInt64(ctx, val);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline int64_t ToInt64(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToInt64<false>(ctx, obj, property);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline uint32_t ToUint(JSContext* ctx, JSValueConst val)
    {
        return Detail::ToUint(ctx, val);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline uint32_t ToUint(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToUint<false>(ctx, obj, property);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline bool ToBool(JSContext* ctx, JSValueConst val)
    {
        return Detail::ToBool(ctx, val);
    }

    // Throws on error, type mismatch, or when the value is absent
    inline bool ToBool(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        return Detail::ToBool<false>(ctx, obj, property);
    }

    inline CoordsXY ToCoordsXY(JSContext* ctx, JSValueConst obj)
    {
        return { ToOptionalInt(ctx, obj, "x").value_or(0), ToOptionalInt(ctx, obj, "y").value_or(0) };
    }

    inline CoordsXY ToCoordsXY(JSContext* ctx, JSValueConst obj, std::string_view property)
    {
        ScopedValue val = GetPropertyStr(ctx, obj, property);
        return ToCoordsXY(ctx, val.get());
    }

    inline CoordsXYZ ToCoordsXYZ(JSContext* ctx, JSValueConst obj)
    {
        CoordsXYZ result;
        if (JS_IsObject(obj))
        {
            result.x = ToOptionalInt(ctx, obj, "x").value_or(0);
            result.y = ToOptionalInt(ctx, obj, "y").value_or(0);
            result.z = ToOptionalInt(ctx, obj, "z").value_or(0);
        }
        else
        {
            result.setNull();
        }
        return result;
    }

    inline CoordsXYZD ToCoordsXYZD(JSContext* ctx, JSValueConst obj)
    {
        CoordsXYZD result;
        if (JS_IsObject(obj))
        {
            result = CoordsXYZD(ToCoordsXYZ(ctx, obj), ToOptionalInt(ctx, obj, "direction").value_or(0));
        }
        else
        {
            result.setNull();
        }
        return result;
    }

    inline ScopedValue ToJSValue(JSContext* ctx, uint8_t val) noexcept
    {
        return NewInt32(ctx, val);
    }

    inline ScopedValue ToJSValue(JSContext* ctx, const CoordsXY& coords)
    {
        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "x", NewInt32(ctx, coords.x));
        SetPropertyStr(ctx, obj.get(), "y", NewInt32(ctx, coords.y));
        return obj;
    }

    inline ScopedValue ToJSValue(JSContext* ctx, const TileCoordsXY& coords)
    {
        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "x", NewInt32(ctx, coords.x));
        SetPropertyStr(ctx, obj.get(), "y", NewInt32(ctx, coords.y));
        return obj;
    }

    inline ScopedValue ToJSValue(JSContext* ctx, const ScreenCoordsXY& coords)
    {
        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "x", NewInt32(ctx, coords.x));
        SetPropertyStr(ctx, obj.get(), "y", NewInt32(ctx, coords.y));
        return obj;
    }

    inline ScopedValue ToJSValue(JSContext* ctx, const ScreenSize& size)
    {
        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "width", NewInt32(ctx, size.width));
        SetPropertyStr(ctx, obj.get(), "height", NewInt32(ctx, size.height));
        return obj;
    }

    inline ScopedValue ToJSValue(JSContext* ctx, const CoordsXYZ& value)
    {
        if (value.isNull())
        {
            return ScopedValue(ctx, JS_NULL);
        }

        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "x", NewInt32(ctx, value.x));
        SetPropertyStr(ctx, obj.get(), "y", NewInt32(ctx, value.y));
        SetPropertyStr(ctx, obj.get(), "z", NewInt32(ctx, value.z));
        return obj;
    }

    inline ScopedValue ToJSValue(JSContext* ctx, const CoordsXYZD& value)
    {
        if (value.isNull())
        {
            return ScopedValue(ctx, JS_NULL);
        }

        ScopedValue obj = ToJSValue(ctx, static_cast<const CoordsXYZ&>(value));
        SetPropertyStr(ctx, obj.get(), "direction", NewUint32(ctx, value.direction));
        return obj;
    }

    template<typename T>
    ScopedValue ToJSValue(JSContext* ctx, const std::optional<T>& value)
    {
        return value ? ToJSValue(ctx, *value) : ScopedValue(ctx, JS_NULL);
    }

    // NOLINTBEGIN(cppcoreguidelines-macro-usage)
    #define JS_THROW_IF_GAME_STATE_NOT_MUTABLE()                                                                               \
        if (!Scripting::IsGameStateMutable()) [[unlikely]]                                                                     \
        {                                                                                                                      \
            return JS_ThrowPlainError(ctx, "Game state is not mutable in this context.");                                      \
        }

    #define JS_NULL_DURING_METADATA_DISCOVERY(plugin)                                                                          \
        if (plugin)                                                                                                            \
        {                                                                                                                      \
            if (plugin->IsStopping()) [[unlikely]]                                                                             \
            {                                                                                                                  \
                return JS_ThrowPlainError(ctx, "Plugin is stopping.");                                                         \
            }                                                                                                                  \
            if (plugin->IsMetadataDiscovery()) [[unlikely]]                                                                    \
            {                                                                                                                  \
                return JS_NULL;                                                                                                \
            }                                                                                                                  \
        }

    #define JS_VOID_DURING_METADATA_DISCOVERY(plugin)                                                                          \
        if (plugin)                                                                                                            \
        {                                                                                                                      \
            if (plugin->IsStopping()) [[unlikely]]                                                                             \
            {                                                                                                                  \
                return JS_ThrowPlainError(ctx, "Plugin is stopping.");                                                         \
            }                                                                                                                  \
            if (plugin->IsMetadataDiscovery()) [[unlikely]]                                                                    \
            {                                                                                                                  \
                return JS_UNDEFINED;                                                                                           \
            }                                                                                                                  \
        }

    #define JS_UNPACK_INT32(var, ctx, val)                                                                                     \
        int32_t var;                                                                                                           \
        if (!JS_IsNumber(val)) [[unlikely]]                                                                                    \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected number");                                                                  \
        }                                                                                                                      \
        if (JS_ToInt32(ctx, &var, val) < 0) [[unlikely]]                                                                       \
        {                                                                                                                      \
            return JS_EXCEPTION;                                                                                               \
        }

    #define JS_UNPACK_INT64(var, ctx, val)                                                                                     \
        int64_t var;                                                                                                           \
        if (!JS_IsNumber(val)) [[unlikely]]                                                                                    \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected number");                                                                  \
        }                                                                                                                      \
        if (JS_ToInt64(ctx, &var, val) < 0) [[unlikely]]                                                                       \
        {                                                                                                                      \
            return JS_EXCEPTION;                                                                                               \
        }

    #define JS_UNPACK_UINT32(var, ctx, val)                                                                                    \
        uint32_t var;                                                                                                          \
        if (!JS_IsNumber(val)) [[unlikely]]                                                                                    \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected number");                                                                  \
        }                                                                                                                      \
        if (JS_ToUint32(ctx, &var, val) < 0) [[unlikely]]                                                                      \
        {                                                                                                                      \
            return JS_EXCEPTION;                                                                                               \
        }

    #define JS_UNPACK_MONEY64(var, ctx, val)                                                                                   \
        money64 var;                                                                                                           \
        if (!JS_IsNumber(val)) [[unlikely]]                                                                                    \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected number");                                                                  \
        }                                                                                                                      \
        if (JS_ToInt64(ctx, &var, val) < 0) [[unlikely]]                                                                       \
        {                                                                                                                      \
            return JS_EXCEPTION;                                                                                               \
        }

    #define JS_UNPACK_STR(var, ctx, val)                                                                                       \
        std::string var;                                                                                                       \
        if (!JS_IsString(val)) [[unlikely]]                                                                                    \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected string");                                                                  \
        }                                                                                                                      \
        {                                                                                                                      \
            size_t len;                                                                                                        \
            if (const char* buf = JS_ToCStringLen(ctx, &len, val)) [[likely]]                                                  \
            {                                                                                                                  \
                var.assign(buf, len);                                                                                          \
                JS_FreeCString(ctx, buf);                                                                                      \
            }                                                                                                                  \
            else [[unlikely]]                                                                                                  \
            {                                                                                                                  \
                return JS_EXCEPTION;                                                                                           \
            }                                                                                                                  \
        }

    #define JS_UNPACK_BOOL(var, ctx, val)                                                                                      \
        bool var;                                                                                                              \
        if (!JS_IsBool(val)) [[unlikely]]                                                                                      \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected boolean");                                                                 \
        }                                                                                                                      \
        {                                                                                                                      \
            const int result = JS_ToBool(ctx, val);                                                                            \
            if (result < 0) [[unlikely]]                                                                                       \
            {                                                                                                                  \
                return JS_EXCEPTION;                                                                                           \
            }                                                                                                                  \
            var = result != 0;                                                                                                 \
        }

    #define JS_UNPACK_ARRAY(var, ctx, val)                                                                                     \
        JSValueConst var = val;                                                                                                \
        if (!JS_IsArray(val)) [[unlikely]]                                                                                     \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected array");                                                                   \
        }

    #define JS_UNPACK_CALLBACK(var, ctx, val)                                                                                  \
        JS::Callback var(ctx, val);                                                                                            \
        if (!var.IsValid()) [[unlikely]]                                                                                       \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected function");                                                                \
        }

    #define JS_UNPACK_OBJECT(var, ctx, val)                                                                                    \
        JSValueConst var = val;                                                                                                \
        if (!JS_IsObject(var)) [[unlikely]]                                                                                    \
        {                                                                                                                      \
            return JS_ThrowTypeError(ctx, "Expected object");                                                                  \
        }
    // NOLINTEND(cppcoreguidelines-macro-usage)
} // namespace OpenRCT2::Scripting::JS

#endif

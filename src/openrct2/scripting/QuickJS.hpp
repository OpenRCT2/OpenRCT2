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

    #include <exception>
    #include <format>
    #include <quickjs.h>
    #include <string_view>
    #include <utility>

    // We redefine JS_CFUNC_DEF and JS_CGETSET_DEF from QuickJS so we can automatically wrap every native call without modifying
    // hundreds of macro uses. If OpenRCT2 ever uses more JS_x_DEF, the same should be done.
    #undef JS_CFUNC_DEF
    #undef JS_CGETSET_DEF

namespace OpenRCT2::Scripting::JS
{
    class ScopedValue;
    class Exception
    {
    public:
        Exception() noexcept = default;

        ScopedValue extract(JSContext* ctx) const;

        JSValue propagate(JSContext* /*ctx*/) const noexcept
        {
            // For now this just returns a constant value, but this may change in the future (if Exception gets generalized to
            // transport errors too).
            return JS_EXCEPTION;
        }
    };

    // Those exception subclasses roughly correspond to JS error types, but they do not map 1:1.
    // Since we can't cleanly infer the error type from errors thrown by the JS runtime internally, we always throw them as
    // JS::InternalException even if they are of different error type. Exceptions thrown by us directly map 1:1 to JS error
    // types. Unlike JS error types using printf format style, our constructors use std::format style.

    class InternalException : public Exception
    {
    public:
        using Exception::Exception;

        InternalException(JSContext* ctx, std::string_view message) noexcept
        {
            JS_ThrowInternalError(ctx, "%.*s", static_cast<int>(message.size()), message.empty() ? "" : message.data());
        }

        template<typename... Args>
            requires(sizeof...(Args) > 0)
        InternalException(JSContext* ctx, std::format_string<Args...> message, Args&&... args)
        {
            JS_ThrowInternalError(ctx, "%s", std::format(message, std::forward<Args>(args)...).c_str());
        }
    };

    class TypeException : public Exception
    {
    public:
        using Exception::Exception;

        TypeException(JSContext* ctx, std::string_view message) noexcept
        {
            JS_ThrowTypeError(ctx, "%.*s", static_cast<int>(message.size()), message.empty() ? "" : message.data());
        }

        template<typename... Args>
            requires(sizeof...(Args) > 0)
        TypeException(JSContext* ctx, std::format_string<Args...> message, Args&&... args)
        {
            JS_ThrowTypeError(ctx, "%s", std::format(message, std::forward<Args>(args)...).c_str());
        }
    };

    class RangeException : public Exception
    {
    public:
        using Exception::Exception;

        RangeException(JSContext* ctx, std::string_view message) noexcept
        {
            JS_ThrowRangeError(ctx, "%.*s", static_cast<int>(message.size()), message.empty() ? "" : message.data());
        }

        template<typename... Args>
            requires(sizeof...(Args) > 0)
        RangeException(JSContext* ctx, std::format_string<Args...> message, Args&&... args)
        {
            JS_ThrowRangeError(ctx, "%s", std::format(message, std::forward<Args>(args)...).c_str());
        }
    };

    inline void ThrowIfIsException(JSValueConst val)
    {
        if (JS_IsException(val)) [[unlikely]]
        {
            throw InternalException();
        }
    }

    inline void ThrowIfFailed(int val)
    {
        if (val < 0) [[unlikely]]
        {
            throw InternalException();
        }
    }

    template<typename T>
    inline T* ThrowIfNull(T* val)
    {
        if (val == nullptr) [[unlikely]]
        {
            throw InternalException();
        }
        return val;
    }

    template<JSCFunction* Fn>
    inline JSValue CFuncExceptionWrapper(JSContext* ctx, JSValueConst thisVal, int argc, JSValueConst* argv) noexcept
    try
    {
        return Fn(ctx, thisVal, argc, argv);
    }
    catch (const Exception& e)
    {
        return e.propagate(ctx);
    }
    catch (const std::exception& e)
    {
        return JS_ThrowInternalError(ctx, "Native exception: %s", e.what());
    }
    catch (...)
    {
        return JS_ThrowInternalError(ctx, "Unknown native exception");
    }

    template<JSValue (*Getter)(JSContext*, JSValueConst)>
    inline JSValue GetterExceptionWrapper(JSContext* ctx, JSValueConst thisVal) noexcept
    try
    {
        return Getter(ctx, thisVal);
    }
    catch (const Exception& e)
    {
        return e.propagate(ctx);
    }
    catch (const std::exception& e)
    {
        return JS_ThrowInternalError(ctx, "Native exception: %s", e.what());
    }
    catch (...)
    {
        return JS_ThrowInternalError(ctx, "Unknown native exception");
    }

    template<JSValue (*Setter)(JSContext*, JSValueConst, JSValueConst)>
    inline JSValue SetterExceptionWrapper(JSContext* ctx, JSValueConst thisVal, JSValueConst value) noexcept
    try
    {
        return Setter(ctx, thisVal, value);
    }
    catch (const Exception& e)
    {
        return e.propagate(ctx);
    }
    catch (const std::exception& e)
    {
        return JS_ThrowInternalError(ctx, "Native exception: %s", e.what());
    }
    catch (...)
    {
        return JS_ThrowInternalError(ctx, "Unknown native exception");
    }

    template<JSValue (*Getter)(JSContext*, JSValueConst)>
    inline consteval auto PickGetter()
    {
        if constexpr (Getter == nullptr)
        {
            return nullptr;
        }
        else
        {
            return GetterExceptionWrapper<Getter>;
        }
    }

    template<JSValue (*Setter)(JSContext*, JSValueConst, JSValueConst)>
    inline consteval auto PickSetter()
    {
        if constexpr (Setter == nullptr)
        {
            return nullptr;
        }
        else
        {
            return SetterExceptionWrapper<Setter>;
        }
    }

} // namespace OpenRCT2::Scripting::JS

// NOLINTBEGIN(cppcoreguidelines-macro-usage)
    #define JS_CFUNC_DEF(name, length, func1)                                                                                  \
        {                                                                                                                      \
            name, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE, JS_DEF_CFUNC, 0,                                                    \
            {                                                                                                                  \
                .func = { length, JS_CFUNC_generic, { .generic = OpenRCT2::Scripting::JS::CFuncExceptionWrapper<func1> } }     \
            }                                                                                                                  \
        }
    #define JS_CGETSET_DEF(name, fgetter, fsetter)                                                                             \
        {                                                                                                                      \
            name, JS_PROP_CONFIGURABLE, JS_DEF_CGETSET, 0,                                                                     \
            {                                                                                                                  \
                .getset = {                                                                                                    \
                    .get = { .getter = OpenRCT2::Scripting::JS::PickGetter<fgetter>() },                                       \
                    .set = { .setter = OpenRCT2::Scripting::JS::PickSetter<fsetter>() }                                        \
                }                                                                                                              \
            }                                                                                                                  \
        }
  // NOLINTEND(cppcoreguidelines-macro-usage)

#endif

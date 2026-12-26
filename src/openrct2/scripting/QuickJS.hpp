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
    #include <quickjs.h>

    // We redefine JS_CFUNC_DEF and JS_CGETSET_DEF from QuickJS so we can automatically wrap every native call without modifying
    // hundreds of macro uses. If OpenRCT2 ever uses more JS_x_DEF, the same should be done.
    #undef JS_CFUNC_DEF
    #undef JS_CGETSET_DEF

namespace OpenRCT2::Scripting
{
    template<JSCFunction* Fn>
    inline JSValue JSCFuncExceptionWrapper(JSContext* ctx, JSValueConst thisVal, int argc, JSValueConst* argv) noexcept
    try
    {
        return Fn(ctx, thisVal, argc, argv);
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
    inline JSValue JSGetterExceptionWrapper(JSContext* ctx, JSValueConst thisVal) noexcept
    try
    {
        return Getter(ctx, thisVal);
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
    inline JSValue JSSetterExceptionWrapper(JSContext* ctx, JSValueConst thisVal, JSValueConst value) noexcept
    try
    {
        return Setter(ctx, thisVal, value);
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
    inline consteval auto JSPickGetter()
    {
        if constexpr (Getter == nullptr)
        {
            return nullptr;
        }
        else
        {
            return JSGetterExceptionWrapper<Getter>;
        }
    }

    template<JSValue (*Setter)(JSContext*, JSValueConst, JSValueConst)>
    inline consteval auto JSPickSetter()
    {
        if constexpr (Setter == nullptr)
        {
            return nullptr;
        }
        else
        {
            return JSSetterExceptionWrapper<Setter>;
        }
    }

} // namespace OpenRCT2::Scripting

// NOLINTBEGIN(cppcoreguidelines-macro-usage)
    #define JS_CFUNC_DEF(name, length, func1)                                                                                  \
        {                                                                                                                      \
            name, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE, JS_DEF_CFUNC, 0,                                                    \
            {                                                                                                                  \
                .func = { length, JS_CFUNC_generic, { .generic = OpenRCT2::Scripting::JSCFuncExceptionWrapper<func1> } }       \
            }                                                                                                                  \
        }
    #define JS_CGETSET_DEF(name, fgetter, fsetter)                                                                             \
        {                                                                                                                      \
            name, JS_PROP_CONFIGURABLE, JS_DEF_CGETSET, 0,                                                                     \
            {                                                                                                                  \
                .getset = {                                                                                                    \
                    .get = { .getter = OpenRCT2::Scripting::JSPickGetter<fgetter>() },                                         \
                    .set = { .setter = OpenRCT2::Scripting::JSPickSetter<fsetter>() }                                          \
                }                                                                                                              \
            }                                                                                                                  \
        }
  // NOLINTEND(cppcoreguidelines-macro-usage)

#endif

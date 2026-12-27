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

    #include "../../../profiling/Profiling.h"
    #include "../../ScriptEngine.h"

namespace OpenRCT2::Scripting
{
    class ScProfiler;
    extern ScProfiler gScProfiler;
    class ScProfiler final : public ScBase
    {
    private:
        static JS::ScopedValue GetFunctionIndexArray(
            JSContext* ctx, const std::vector<Profiling::Function*>& all, const std::vector<Profiling::Function*>& items)
        {
            using namespace JS;
            ScopedValue functionArray = NewArray(ctx);
            int64_t index = 0;
            for (const auto& item : items)
            {
                auto it = std::find(all.begin(), all.end(), item);
                if (it != all.end())
                {
                    auto value = static_cast<uint64_t>(std::distance(all.begin(), it));
                    SetPropertyInt64(ctx, functionArray.get(), index++, NewInt64(ctx, value));
                }
            }
            return functionArray;
        }

        static JSValue getData(JSContext* ctx, JSValue, int, JSValue*)
        {
            using namespace JS;
            const auto& data = Profiling::getData();
            ScopedValue profileData = NewArray(ctx);
            int64_t index = 0;
            for (const auto& f : data)
            {
                ScopedValue val = NewObject(ctx);
                SetPropertyStr(ctx, val.get(), "name", NewString(ctx, f->getName()));
                SetPropertyStr(ctx, val.get(), "callCount", NewInt64(ctx, f->getCallCount()));
                SetPropertyStr(ctx, val.get(), "minTime", NewFloat64(ctx, f->getMinTime()));
                SetPropertyStr(ctx, val.get(), "maxTime", NewFloat64(ctx, f->getMaxTime()));
                SetPropertyStr(ctx, val.get(), "totalTime", NewFloat64(ctx, f->getTotalTime()));
                SetPropertyStr(ctx, val.get(), "averageTime", NewFloat64(ctx, f->getAverageTime()));
                SetPropertyStr(ctx, val.get(), "parents", GetFunctionIndexArray(ctx, data, f->getParents()));
                SetPropertyStr(ctx, val.get(), "children", GetFunctionIndexArray(ctx, data, f->getChildren()));
                SetPropertyInt64(ctx, profileData.get(), index++, std::move(val));
            }
            return profileData.release();
        }

        static JSValue start(JSContext*, JSValue, int, JSValue*)
        {
            Profiling::enable();
            return JS_UNDEFINED;
        }

        static JSValue stop(JSContext*, JSValue, int, JSValue*)
        {
            Profiling::disable();
            return JS_UNDEFINED;
        }

        static JSValue reset(JSContext*, JSValue, int, JSValue*)
        {
            Profiling::resetData();
            return JS_UNDEFINED;
        }

        static JSValue enabled_get(JSContext* ctx, JSValue)
        {
            return JS_NewBool(ctx, Profiling::isEnabled());
        }

    public:
        JSValue New(JSContext* ctx)
        {
            return MakeWithOpaque(ctx, nullptr);
        }

        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry funcs[] = {
                JS_CFUNC_DEF("getData", 0, ScProfiler::getData),
                JS_CFUNC_DEF("start", 0, ScProfiler::start),
                JS_CFUNC_DEF("stop", 0, ScProfiler::stop),
                JS_CFUNC_DEF("reset", 0, ScProfiler::reset),
                JS_CGETSET_DEF("enabled", ScProfiler::enabled_get, nullptr),
            };
            RegisterBase(ctx, "Profiler", nullptr, funcs);
        }
    };
} // namespace OpenRCT2::Scripting

#endif

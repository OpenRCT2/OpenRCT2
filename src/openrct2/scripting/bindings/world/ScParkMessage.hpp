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

    #include "../../../management/NewsItem.h"
    #include "../../ScriptEngine.h"

    #include <string>

namespace OpenRCT2::Scripting
{
    static constexpr const char* kParkMessageTypeStrings[] = {
        "attraction", "peep_on_attraction", "peep", "money", "blank", "research", "guests", "award", "chart", "campaign",
    };

    inline News::ItemType GetParkMessageType(const std::string& key)
    {
        // Get the first ItemType that appears in kParkMessageTypeStrings that isn't Null
        auto firstType = static_cast<uint8_t>(News::ItemType::ride);

        auto begin = std::begin(kParkMessageTypeStrings);
        auto end = std::end(kParkMessageTypeStrings);

        auto it = std::find(begin, end, key);
        return it != end ? static_cast<News::ItemType>(firstType + std::distance(begin, it)) : News::ItemType::blank;
    }

    inline std::string GetParkMessageType(News::ItemType type)
    {
        // Decrement 1 as kParkMessageTypeStrings doesn't contain the null type
        auto scriptType = static_cast<size_t>(type) - 1;

        if (scriptType < std::size(kParkMessageTypeStrings))
        {
            return kParkMessageTypeStrings[scriptType];
        }
        return {};
    }

    inline News::Item NewsItemFromJS(JSContext* ctx, JSValueConst value)
    {
        News::Item result{};
        result.type = GetParkMessageType(JS::ToStdString(ctx, value, "type"));
        result.assoc = JS::ToOptionalUint(ctx, value, "subject").value_or(0);
        result.ticks = JS::ToUint(ctx, value, "tickCount");
        result.monthYear = JS::ToUint(ctx, value, "month");
        result.day = JS::ToUint(ctx, value, "day");
        result.text = JS::ToStdString(ctx, value, "text");
        return result;
    }

    class ScParkMessage;
    extern ScParkMessage gScParkMessage;
    class ScParkMessage : public ScBase
    {
    private:
        static News::Item* GetMessage(JSValue thisVal);

        static JSValue isArchived_get(JSContext* ctx, JSValue thisVal);

        static JSValue month_get(JSContext* ctx, JSValue thisVal);
        static JSValue month_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue day_get(JSContext* ctx, JSValue thisVal);
        static JSValue day_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue tickCount_get(JSContext* ctx, JSValue thisVal);
        static JSValue tickCount_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue type_get(JSContext* ctx, JSValue thisVal);
        static JSValue type_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue subject_get(JSContext* ctx, JSValue thisVal);
        static JSValue subject_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue text_get(JSContext* ctx, JSValue thisVal);
        static JSValue text_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue remove(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);

    public:
        JSValue New(JSContext* ctx, size_t index);

        void Register(JSContext* ctx);

    private:
        static void Finalize(JSRuntime* rt, JSValue thisVal);
    };

} // namespace OpenRCT2::Scripting

#endif

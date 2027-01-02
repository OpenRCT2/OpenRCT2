/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "ScParkMessage.hpp"

    #include "../../../GameState.h"

namespace OpenRCT2::Scripting
{
    using OpaqueParkMessageData = struct
    {
        size_t index;
    };

    News::Item* ScParkMessage::GetMessage(JSValue thisVal)
    {
        auto index = gScParkMessage.GetOpaque<OpaqueParkMessageData*>(thisVal)->index;

        if (index < News::kNewsQueueSize)
            return &getGameState().park.newsItems.queue[index];

        return &getGameState().park.newsItems.archive[index - News::kNewsQueueSize];
    }

    JSValue ScParkMessage::isArchived_get(JSContext* ctx, JSValue thisVal)
    {
        auto index = gScParkMessage.GetOpaque<OpaqueParkMessageData*>(thisVal)->index;
        return JS_NewBool(ctx, index >= News::kNewsQueueSize);
    }

    JSValue ScParkMessage::month_get(JSContext* ctx, JSValue thisVal)
    {
        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            return JS_NewUint32(ctx, msg->monthYear);
        }
        return JS_NewUint32(ctx, 0);
    }

    JSValue ScParkMessage::month_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_UINT32(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();

        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            msg->monthYear = static_cast<uint16_t>(value);
        }
        return JS_UNDEFINED;
    }

    JSValue ScParkMessage::day_get(JSContext* ctx, JSValue thisVal)
    {
        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            return JS_NewUint32(ctx, msg->day);
        }
        return JS_NewUint32(ctx, 0);
    }

    JSValue ScParkMessage::day_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_UINT32(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();

        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            msg->day = static_cast<uint8_t>(value);
        }
        return JS_UNDEFINED;
    }

    JSValue ScParkMessage::tickCount_get(JSContext* ctx, JSValue thisVal)
    {
        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            return JS_NewUint32(ctx, msg->ticks);
        }
        return JS_NewUint32(ctx, 0);
    }

    JSValue ScParkMessage::tickCount_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_UINT32(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();

        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            msg->ticks = static_cast<uint16_t>(value);
        }
        return JS_UNDEFINED;
    }

    JSValue ScParkMessage::type_get(JSContext* ctx, JSValue thisVal)
    {
        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            return JS::NewString(ctx, GetParkMessageType(msg->type)).release();
        }
        return JS_NewString(ctx, "");
    }

    JSValue ScParkMessage::type_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_STR(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();

        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            msg->type = GetParkMessageType(value);
        }
        return JS_UNDEFINED;
    }

    JSValue ScParkMessage::subject_get(JSContext* ctx, JSValue thisVal)
    {
        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            return JS_NewUint32(ctx, msg->assoc);
        }
        return JS_NewUint32(ctx, 0);
    }

    JSValue ScParkMessage::subject_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_UINT32(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();

        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            msg->assoc = value;
        }
        return JS_UNDEFINED;
    }

    JSValue ScParkMessage::text_get(JSContext* ctx, JSValue thisVal)
    {
        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            return JS::NewString(ctx, msg->text).release();
        }
        return JS_NewString(ctx, "");
    }

    JSValue ScParkMessage::text_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_STR(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();

        auto msg = GetMessage(thisVal);
        if (msg != nullptr)
        {
            msg->text = value;
        }
        return JS_UNDEFINED;
    }

    JSValue ScParkMessage::remove(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
    {
        auto index = gScParkMessage.GetOpaque<OpaqueParkMessageData*>(thisVal)->index;

        if (index < News::kNewsQueueSize)
            getGameState().park.newsItems.queue.remove(static_cast<int32_t>(index));
        else
            getGameState().park.newsItems.archive.remove(static_cast<int32_t>(index - News::kNewsQueueSize));

        return JS_UNDEFINED;
    }

    JSValue ScParkMessage::New(JSContext* ctx, size_t index)
    {
        return MakeWithOpaque(ctx, new OpaqueParkMessageData{ index });
    }

    void ScParkMessage::Register(JSContext* ctx)
    {
        static constexpr JSCFunctionListEntry funcs[] = {
            JS_CGETSET_DEF("isArchived", ScParkMessage::isArchived_get, nullptr),
            JS_CGETSET_DEF("month", ScParkMessage::month_get, ScParkMessage::month_set),
            JS_CGETSET_DEF("day", ScParkMessage::day_get, ScParkMessage::day_set),
            JS_CGETSET_DEF("tickCount", ScParkMessage::tickCount_get, ScParkMessage::tickCount_set),
            JS_CGETSET_DEF("type", ScParkMessage::type_get, ScParkMessage::type_set),
            JS_CGETSET_DEF("subject", ScParkMessage::subject_get, ScParkMessage::subject_set),
            JS_CGETSET_DEF("text", ScParkMessage::text_get, ScParkMessage::text_set),
            JS_CFUNC_DEF("remove", 0, ScParkMessage::remove),
        };
        RegisterBase(ctx, "ParkMessage", Finalize, funcs);
    }

    void ScParkMessage::Finalize(JSRuntime*, JSValue thisVal)
    {
        auto* data = gScParkMessage.GetOpaque<OpaqueParkMessageData*>(thisVal);
        if (data)
            delete data;
    }

} // namespace OpenRCT2::Scripting

#endif

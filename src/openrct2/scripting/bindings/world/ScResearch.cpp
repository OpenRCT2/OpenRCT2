/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "ScResearch.hpp"

    #include "../../../Context.h"
    #include "../../../GameState.h"
    #include "../../../core/EnumMap.hpp"
    #include "../../../ride/RideData.h"
    #include "../object/ScObject.hpp"

using namespace OpenRCT2;

namespace OpenRCT2::Scripting
{
    static const EnumMap<uint8_t> ResearchStageMap(
        {
            { "initial_research", RESEARCH_STAGE_INITIAL_RESEARCH },
            { "designing", RESEARCH_STAGE_DESIGNING },
            { "completing_design", RESEARCH_STAGE_COMPLETING_DESIGN },
            { "unknown", RESEARCH_STAGE_UNKNOWN },
            { "finished_all", RESEARCH_STAGE_FINISHED_ALL },
        });

    static const EnumMap<ResearchCategory> ResearchCategoryMap(
        {
            { "transport", ResearchCategory::transport },
            { "gentle", ResearchCategory::gentle },
            { "rollercoaster", ResearchCategory::rollercoaster },
            { "thrill", ResearchCategory::thrill },
            { "water", ResearchCategory::water },
            { "shop", ResearchCategory::shop },
            { "scenery", ResearchCategory::sceneryGroup },
        });

    static const EnumMap<Research::EntryType> ResearchEntryTypeMap(
        {
            { "ride", Research::EntryType::ride },
            { "scenery", Research::EntryType::scenery },
        });

    static inline JS::ScopedValue ResearchItemToJSValue(JSContext* ctx, const ResearchItem& value)
    {
        using namespace JS;
        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "category", JS::NewString(ctx, ResearchCategoryMap[value.category]));
        SetPropertyStr(ctx, obj.get(), "type", JS::NewString(ctx, ResearchEntryTypeMap[value.type]));
        if (value.type == Research::EntryType::ride)
        {
            SetPropertyStr(ctx, obj.get(), "rideType", NewUint32(ctx, value.baseRideType));
        }
        SetPropertyStr(ctx, obj.get(), "object", NewUint32(ctx, value.entryIndex));
        return obj;
    }

    static inline Research::EntryType GetResearchType(JSContext* ctx, JSValue value)
    {
        auto type = JS::ToOptionalStdString(ctx, value, "type");
        if (type.has_value())
        {
            auto it = ResearchEntryTypeMap.find(type.value());
            if (it != ResearchEntryTypeMap.end())
            {
                return it->second;
            }
        }
        return Research::EntryType::scenery;
    }

    static inline ResearchItem GetResearchItem(JSContext* ctx, JSValue value)
    {
        ResearchItem result;
        result.baseRideType = 0;
        result.category = {}; // We ignore category because it will be derived from ride type
        result.flags = 0;
        result.type = GetResearchType(ctx, value);
        result.entryIndex = JS::ToUint(ctx, value, "object");

        auto rideType = JS::ToOptionalUint(ctx, value, "rideType");
        if (rideType.has_value())
        {
            result.baseRideType = static_cast<uint8_t>(rideType.value());
        }
        return result;
    }

    JSValue ScResearch::funding_get(JSContext* ctx, JSValue thisVal)
    {
        return JS_NewUint32(ctx, getGameState().researchFundingLevel);
    }

    JSValue ScResearch::funding_set(JSContext* ctx, JSValue thisVal, JSValue value)
    {
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        JS_UNPACK_UINT32(val, ctx, value);
        getGameState().researchFundingLevel = std::clamp<uint8_t>(
            static_cast<uint8_t>(val), RESEARCH_FUNDING_NONE, RESEARCH_FUNDING_MAXIMUM);
        return JS_UNDEFINED;
    }

    JSValue ScResearch::priorities_get(JSContext* ctx, JSValue thisVal)
    {
        using namespace JS;
        ScopedValue result = NewArray(ctx);
        int64_t index = 0;
        for (auto i = EnumValue(ResearchCategory::transport); i <= EnumValue(ResearchCategory::sceneryGroup); i++)
        {
            auto category = static_cast<ResearchCategory>(i);
            if (getGameState().researchPriorities.has(category))
            {
                SetPropertyInt64(ctx, result.get(), index++, JS::NewString(ctx, ResearchCategoryMap[category]));
            }
        }
        return result.release();
    }

    JSValue ScResearch::priorities_set(JSContext* ctx, JSValue thisVal, JSValue value)
    {
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        JS_UNPACK_ARRAY(values, ctx, value);

        ResearchPriorities priorities = {};
        JS::IterateArray(ctx, values, [&priorities](JSContext* ctx2, JSValue val) {
            auto item = JS::ToStdString(ctx2, val);
            auto category = ResearchCategoryMap.TryGet(item);
            if (category)
            {
                priorities.set(*category);
            }
        });

        getGameState().researchPriorities = priorities;
        return JS_UNDEFINED;
    }

    JSValue ScResearch::stage_get(JSContext* ctx, JSValue thisVal)
    {
        return JS::NewString(ctx, ResearchStageMap[getGameState().researchProgressStage]).release();
    }

    JSValue ScResearch::stage_set(JSContext* ctx, JSValue thisVal, JSValue value)
    {
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        JS_UNPACK_STR(stage, ctx, value);
        auto it = ResearchStageMap.find(stage);
        if (it != ResearchStageMap.end())
        {
            getGameState().researchProgressStage = it->second;
        }
        return JS_UNDEFINED;
    }

    JSValue ScResearch::progress_get(JSContext* ctx, JSValue thisVal)
    {
        return JS_NewUint32(ctx, getGameState().researchProgress);
    }

    JSValue ScResearch::progress_set(JSContext* ctx, JSValue thisVal, JSValue value)
    {
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        JS_UNPACK_UINT32(progress, ctx, value);
        getGameState().researchProgress = progress;
        return JS_UNDEFINED;
    }

    JSValue ScResearch::expectedMonth_get(JSContext* ctx, JSValue thisVal)
    {
        const auto& gameState = getGameState();
        if (gameState.researchProgressStage == RESEARCH_STAGE_INITIAL_RESEARCH || gameState.researchExpectedDay == 255)
            return JS_NULL;
        return JS_NewUint32(ctx, gameState.researchExpectedMonth);
    }

    JSValue ScResearch::expectedDay_get(JSContext* ctx, JSValue thisVal)
    {
        const auto& gameState = getGameState();
        if (gameState.researchProgressStage == RESEARCH_STAGE_INITIAL_RESEARCH || gameState.researchExpectedDay == 255)
            return JS_NULL;
        return JS_NewUint32(ctx, gameState.researchExpectedDay + 1);
    }

    JSValue ScResearch::lastResearchedItem_get(JSContext* ctx, JSValue thisVal)
    {
        const auto& gameState = getGameState();
        if (!gameState.researchLastItem)
            return JS_NULL;
        return ResearchItemToJSValue(ctx, *gameState.researchLastItem).release();
    }

    JSValue ScResearch::expectedItem_get(JSContext* ctx, JSValue thisVal)
    {
        const auto& gameState = getGameState();
        if (gameState.researchProgressStage == RESEARCH_STAGE_INITIAL_RESEARCH || !gameState.researchNextItem)
            return JS_NULL;
        return ResearchItemToJSValue(ctx, *gameState.researchNextItem).release();
    }

    JSValue ScResearch::inventedItems_get(JSContext* ctx, JSValue thisVal)
    {
        using namespace JS;
        ScopedValue result = NewArray(ctx);
        int64_t index = 0;
        for (auto& item : getGameState().researchItemsInvented)
        {
            SetPropertyInt64(ctx, result.get(), index++, ResearchItemToJSValue(ctx, item));
        }
        return result.release();
    }

    JSValue ScResearch::inventedItems_set(JSContext* ctx, JSValue thisVal, JSValue value)
    {
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        JS_UNPACK_ARRAY(array, ctx, value);
        auto list = ConvertResearchList(ctx, array);
        getGameState().researchItemsInvented = std::move(list);
        ResearchFix();
        return JS_UNDEFINED;
    }

    JSValue ScResearch::uninventedItems_get(JSContext* ctx, JSValue thisVal)
    {
        using namespace JS;
        ScopedValue result = NewArray(ctx);
        int64_t index = 0;
        for (auto& item : getGameState().researchItemsUninvented)
        {
            SetPropertyInt64(ctx, result.get(), index++, ResearchItemToJSValue(ctx, item));
        }
        return result.release();
    }

    JSValue ScResearch::uninventedItems_set(JSContext* ctx, JSValue thisVal, JSValue value)
    {
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        JS_UNPACK_ARRAY(array, ctx, value);
        auto list = ConvertResearchList(ctx, array);
        getGameState().researchItemsUninvented = std::move(list);
        ResearchFix();
        return JS_UNDEFINED;
    }

    JSValue ScResearch::isObjectResearched(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
    {
        JS_UNPACK_STR(typez, ctx, argv[0]);
        JS_UNPACK_UINT32(index, ctx, argv[1]);

        auto type = objectTypeFromString(typez);
        if (type == ObjectType::none)
        {
            return JS_ThrowPlainError(ctx, "Invalid object type.");
        }

        auto result = ResearchIsInvented(type, static_cast<ObjectEntryIndex>(index));
        return JS_NewBool(ctx, result);
    }

    void ScResearch::Register(JSContext* ctx)
    {
        static constexpr JSCFunctionListEntry funcs[] = {
            JS_CGETSET_DEF("funding", ScResearch::funding_get, ScResearch::funding_set),
            JS_CGETSET_DEF("priorities", ScResearch::priorities_get, ScResearch::priorities_set),
            JS_CGETSET_DEF("stage", ScResearch::stage_get, ScResearch::stage_set),
            JS_CGETSET_DEF("progress", ScResearch::progress_get, ScResearch::progress_set),
            JS_CGETSET_DEF("expectedMonth", ScResearch::expectedMonth_get, nullptr),
            JS_CGETSET_DEF("expectedDay", ScResearch::expectedDay_get, nullptr),
            JS_CGETSET_DEF("lastResearchedItem", ScResearch::lastResearchedItem_get, nullptr),
            JS_CGETSET_DEF("expectedItem", ScResearch::expectedItem_get, nullptr),
            JS_CGETSET_DEF("inventedItems", ScResearch::inventedItems_get, ScResearch::inventedItems_set),
            JS_CGETSET_DEF("uninventedItems", ScResearch::uninventedItems_get, ScResearch::uninventedItems_set),
            JS_CFUNC_DEF("isObjectResearched", 2, ScResearch::isObjectResearched),
        };
        RegisterBase(ctx, "Research", nullptr, funcs);
    }

    JSValue ScResearch::New(JSContext* ctx)
    {
        return MakeWithOpaque(ctx, nullptr);
    }

    std::vector<ResearchItem> ScResearch::ConvertResearchList(JSContext* ctx, JSValue value)
    {
        auto& objManager = GetContext()->GetObjectManager();
        std::vector<ResearchItem> result;
        JS::IterateArray(ctx, value, [&result, &objManager](JSContext* ctx2, JSValue val) {
            auto researchItem = GetResearchItem(ctx2, val);
            researchItem.flags = 0;
            if (researchItem.type == Research::EntryType::ride)
            {
                auto rideEntry = GetRideEntryByIndex(researchItem.entryIndex);
                if (rideEntry != nullptr)
                {
                    researchItem.category = GetRideTypeDescriptor(researchItem.baseRideType).GetResearchCategory();
                    result.push_back(researchItem);
                }
            }
            else
            {
                auto sceneryGroup = objManager.GetLoadedObject<SceneryGroupObject>(researchItem.entryIndex);
                if (sceneryGroup != nullptr)
                {
                    researchItem.baseRideType = 0;
                    researchItem.category = ResearchCategory::sceneryGroup;
                    result.push_back(researchItem);
                }
            }
        });
        return result;
    }
} // namespace OpenRCT2::Scripting

#endif

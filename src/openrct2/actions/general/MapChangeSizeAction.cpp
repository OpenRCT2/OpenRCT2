/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "MapChangeSizeAction.h"

#include "../../Context.h"
#include "../../GameState.h"
#include "../../OpenRCT2.h"
#include "../../drawing/Drawing.Screen.h"
#include "../../entity/EntityList.h"
#include "../../entity/Litter.h"
#include "../../ride/Ride.h"
#include "../../scripting/ScriptEngine.h"
#include "../../ui/UiContext.h"
#include "../../ui/WindowManager.h"
#include "../../windows/Intent.h"
#include "../../world/Map.h"
#include "../../world/Park.h"
#include "../GameActionRunner.h"
#include "../ride/RideDemolishAction.h"

namespace OpenRCT2::GameActions
{
    MapChangeSizeAction::MapChangeSizeAction(const TileCoordsXY& targetSize)
        : MapChangeSizeAction(targetSize, TileCoordsXY())
    {
    }

    MapChangeSizeAction::MapChangeSizeAction(const TileCoordsXY& targetSize, const TileCoordsXY& shift)
        : _targetSize(targetSize)
        , _shift(shift)
    {
    }

    uint16_t MapChangeSizeAction::GetActionFlags() const
    {
        return GameAction::GetActionFlags() | Flags::EditorOnly | Flags::AllowWhilePaused;
    }

    void MapChangeSizeAction::Serialise(DataSerialiser& stream)
    {
        GameAction::Serialise(stream);
        stream << DS_TAG(_targetSize);
        stream << DS_TAG(_shift);
    }

    Result MapChangeSizeAction::Query(GameState_t& gameState, Park::ParkData& park) const
    {
        if (!isInEditorMode() && !gameState.cheats.sandboxMode)
        {
            return Result(Status::notInEditorMode, STR_CANT_DO_THIS, kStringIdNone);
        }
        if (_targetSize.x > kMaximumMapSizeTechnical || _targetSize.y > kMaximumMapSizeTechnical)
        {
            return Result(Status::invalidParameters, STR_CANT_INCREASE_MAP_SIZE_ANY_FURTHER, STR_ERR_VALUE_OUT_OF_RANGE);
        }
        if (_targetSize.x < kMinimumMapSizeTechnical || _targetSize.y < kMinimumMapSizeTechnical)
        {
            return Result(Status::invalidParameters, STR_CANT_DECREASE_MAP_SIZE_ANY_FURTHER, STR_ERR_VALUE_OUT_OF_RANGE);
        }
        return Result();
    }

    Result MapChangeSizeAction::Execute(GameState_t& gameState, Park::ParkData& park) const
    {
        // Expand map
        while (_targetSize.x > gameState.mapSize.x)
        {
            gameState.mapSize.x++;
            MapExtendBoundarySurfaceX();
        }
        while (_targetSize.y > gameState.mapSize.y)
        {
            gameState.mapSize.y++;
            MapExtendBoundarySurfaceY();
        }

        // Shift the map (allows increasing the map at the 0,0 position
        ShiftMap(_shift);

        // Shrink map
        if (_targetSize.x < gameState.mapSize.x || _targetSize.y < gameState.mapSize.y)
        {
            gameState.mapSize = _targetSize;
            MapRemoveOutOfRangeElements();
        }

        // Demolish rides that lost all their track, so no vehicles or riders are left behind.
        for (const auto rideId : GetTracklessRides())
        {
            // Keep rides that have not had any track placed yet.
            auto* ride = GetRide(rideId);
            if (ride == nullptr || ride->overallView.isNull())
                continue;

            // Indestructible rides have to go as well, as their track is already gone.
            ride->flags.unset(RideFlag::indestructible, RideFlag::indestructibleTrack);

            auto demolishAction = RideDemolishAction(rideId, RideModifyType::demolish);
            demolishAction.SetFlags(GetFlags());
            ExecuteNested(&demolishAction, gameState);
        }

        // Remove litter outside the map, as handymen can no longer reach it.
        for (auto* litter : EntityList<Litter>())
        {
            if (MapIsEdge(litter->getLocation()))
                gameState.entities.entityRemove(litter);
        }

        auto* ctx = GetContext();
        auto& uiContext = ctx->GetUiContext();
        auto* windowManager = uiContext.GetWindowManager();

        Park::UpdateSize(park);

        windowManager->BroadcastIntent(Intent(INTENT_ACTION_MAP));
        Drawing::GfxInvalidateScreen();

#ifdef ENABLE_SCRIPTING
        auto& hookEngine = ctx->GetScriptEngine().GetHookEngine();
        if (hookEngine.HasSubscriptions(OpenRCT2::Scripting::HookType::mapResize))
        {
            auto sctx = GetContext()->GetScriptEngine().GetContext();
            JSValue obj = JS_NewObject(sctx);

            JS_SetPropertyStr(sctx, obj, "targetSizeX", JS_NewInt32(sctx, _targetSize.x));
            JS_SetPropertyStr(sctx, obj, "targetSizeY", JS_NewInt32(sctx, _targetSize.y));
            JS_SetPropertyStr(sctx, obj, "shiftX", JS_NewInt32(sctx, _shift.x));
            JS_SetPropertyStr(sctx, obj, "shiftY", JS_NewInt32(sctx, _shift.y));

            hookEngine.Call(OpenRCT2::Scripting::HookType::mapResize, obj, true);
        }
#endif
        return Result();
    }

    void MapChangeSizeAction::AcceptParameters(GameActionParameterVisitor& visitor)
    {
        visitor.Visit("targetSizeX", _targetSize.x);
        visitor.Visit("targetSizeY", _targetSize.y);
        visitor.Visit("shiftX", _shift.x);
        visitor.Visit("shiftY", _shift.y);
    }
} // namespace OpenRCT2::GameActions

/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "GameAction.hpp"

#include "../Context.h"
#include "../core/Guard.hpp"
#include "../scripting/HookEngine.h"
#include "../scripting/ScriptEngine.h"
#include "../world/Map.h"
#include "GameActionRegistry.h"

namespace OpenRCT2::GameActions
{
    const char* GameAction::GetName() const
    {
        return GameActions::GetName(_type);
    }

    bool GameAction::LocationValid(const CoordsXY& coords) const
    {
        auto result = MapIsLocationValid(coords);
        if (!result)
            return false;
#ifdef ENABLE_SCRIPTING
        auto& hookEngine = GetContext()->GetScriptEngine().GetHookEngine();
        if (hookEngine.HasSubscriptions(Scripting::HookType::actionLocation))
        {
            using namespace Scripting::JS;
            auto ctx = GetContext()->GetScriptEngine().GetContext();
            try
            {
                // Create event args object
                ScopedValue obj = NewObject(ctx);
                SetPropertyStr(ctx, obj.get(), "x", NewInt32(ctx, coords.x));
                SetPropertyStr(ctx, obj.get(), "y", NewInt32(ctx, coords.y));
                SetPropertyStr(ctx, obj.get(), "player", NewInt32(ctx, _playerId));
                SetPropertyStr(ctx, obj.get(), "type", NewInt32(ctx, EnumValue(_type)));

                auto flags = GetActionFlags();
                SetPropertyStr(ctx, obj.get(), "isClientOnly", NewBool(ctx, (flags & Flags::ClientOnly) != 0));
                SetPropertyStr(ctx, obj.get(), "result", NewBool(ctx, true));

                // Call the subscriptions
                hookEngine.Call(Scripting::HookType::actionLocation, obj.get(), true, true);

                return ToOptionalBool(ctx, obj.get(), "result").value_or(true);
            }
            catch (const Exception& e)
            {
                ScopedValue error(ctx, e.extract(ctx));
                GetContext()->WriteErrorLine(Scripting::Stringify(ctx, error.get()));
            }
        }
#endif
        return true;
    }

    GameAction::Ptr Create(GameCommand id)
    {
        GameAction* result = nullptr;

        auto factory = getFactory(id);
        if (factory.has_value())
        {
            result = (*factory)();
        }

        Guard::ArgumentNotNull(result, "Attempting to create unregistered game action: %u", id);
        return std::unique_ptr<GameAction>(result);
    }

    GameAction::Ptr Clone(const GameAction* action)
    {
        std::unique_ptr<GameAction> ga = Create(action->GetType());
        ga->SetCallback(action->GetCallback());

        // Serialise action data into stream.
        DataSerialiser dsOut(true);
        action->Serialise(dsOut);

        // Serialise into new action.
        IStream& stream = dsOut.getStream();
        stream.SetPosition(0);

        DataSerialiser dsIn(false, stream);
        ga->Serialise(dsIn);

        return ga;
    }

} // namespace OpenRCT2::GameActions

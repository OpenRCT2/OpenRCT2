/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING
    #include "CustomAction.h"

    #include "../../Context.h"
    #include "../../scripting/ScriptEngine.h"

namespace OpenRCT2::GameActions
{
    CustomAction::CustomAction(std::string id, std::string json, std::string sourceName)
        : _id(std::move(id))
        , _json(std::move(json))
        , _sourceName(std::move(sourceName))
    {
    }

    const std::string& CustomAction::GetId() const
    {
        return _id;
    }

    const std::string& CustomAction::GetJson() const
    {
        return _json;
    }

    const std::string& CustomAction::GetSourceName() const
    {
        return _sourceName;
    }

    uint16_t CustomAction::GetActionFlags() const
    {
        return GameAction::GetActionFlags() | Flags::AllowWhilePaused;
    }

    void CustomAction::Serialise(DataSerialiser& stream)
    {
        GameAction::Serialise(stream);
        stream << DS_TAG(_id) << DS_TAG(_json);
    }

    Result CustomAction::Query(GameState_t& gameState, Park::ParkData& park) const
    {
        auto& scriptingEngine = GetContext()->GetScriptEngine();
        return scriptingEngine.QueryOrExecuteCustomGameAction(*this, false);
    }

    Result CustomAction::Execute(GameState_t& gameState, Park::ParkData& park) const
    {
        auto& scriptingEngine = GetContext()->GetScriptEngine();
        return scriptingEngine.QueryOrExecuteCustomGameAction(*this, true);
    }
} // namespace OpenRCT2::GameActions

#endif

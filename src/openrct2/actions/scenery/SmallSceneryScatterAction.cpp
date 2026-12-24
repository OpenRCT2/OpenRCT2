/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "SmallSceneryScatterAction.h"

#include "../../Diagnostic.h"
#include "../../core/Random.hpp"
#include "../../localisation/StringIds.h"
#include "../../management/Finance.h"
#include "../../object/ObjectEntryManager.h"
#include "../../object/SmallSceneryEntry.h"
#include "../../world/Location.hpp"
#include "../../world/Map.h"
#include "../GameActionRunner.h"
#include "SmallSceneryPlaceAction.h"

#include <optional>
#include <vector>

namespace OpenRCT2::GameActions
{
    static std::optional<int32_t> getScatterQuantity(uint16_t size, ScatterToolDensity density)
    {
        switch (density)
        {
            case ScatterToolDensity::lowDensity:
                return size;
            case ScatterToolDensity::mediumDensity:
                return size * 2;
            case ScatterToolDensity::highDensity:
                return size * 3;
        }
        return std::nullopt;
    }

    SmallSceneryScatterAction::SmallSceneryScatterAction(
        const CoordsXYZD& loc, uint8_t quadrant, ObjectEntryIndex sceneryType, Drawing::Colour primaryColour,
        Drawing::Colour secondaryColour, Drawing::Colour tertiaryColour, uint16_t size, ScatterToolDensity density,
        uint32_t seed, bool searchForHeight)
        : _loc(loc)
        , _quadrant(quadrant)
        , _sceneryType(sceneryType)
        , _primaryColour(primaryColour)
        , _secondaryColour(secondaryColour)
        , _tertiaryColour(tertiaryColour)
        , _size(size)
        , _density(density)
        , _seed(seed)
        , _searchForHeight(searchForHeight)
    {
    }

    void SmallSceneryScatterAction::AcceptParameters(GameActionParameterVisitor& visitor)
    {
        visitor.Visit(_loc);
        visitor.Visit("quadrant", _quadrant);
        visitor.Visit("object", _sceneryType);
        visitor.Visit("primaryColour", _primaryColour);
        visitor.Visit("secondaryColour", _secondaryColour);
        visitor.Visit("tertiaryColour", _tertiaryColour);
        visitor.Visit("size", _size);
        visitor.Visit("density", _density);
        visitor.Visit("seed", _seed);
        visitor.Visit("searchForHeight", _searchForHeight);
    }

    uint32_t SmallSceneryScatterAction::GetCooldownTime() const
    {
        return 20;
    }

    uint16_t SmallSceneryScatterAction::GetActionFlags() const
    {
        return GameAction::GetActionFlags();
    }

    void SmallSceneryScatterAction::Serialise(DataSerialiser& stream)
    {
        GameAction::Serialise(stream);

        stream << DS_TAG(_loc) << DS_TAG(_quadrant) << DS_TAG(_sceneryType) << DS_TAG(_primaryColour)
               << DS_TAG(_secondaryColour) << DS_TAG(_tertiaryColour) << DS_TAG(_size) << DS_TAG(_density) << DS_TAG(_seed)
               << DS_TAG(_searchForHeight);
    }

    Result SmallSceneryScatterAction::Query(GameState_t& gameState, Park::ParkData& park) const
    {
        return queryExecute(gameState, false);
    }

    Result SmallSceneryScatterAction::Execute(GameState_t& gameState, Park::ParkData& park) const
    {
        return queryExecute(gameState, true);
    }

    Result SmallSceneryScatterAction::queryExecute(GameState_t& gameState, bool executing) const
    {
        auto res = Result();
        res.expenditure = ExpenditureType::landscaping;
        res.errorTitle = STR_CANT_POSITION_THIS_HERE;

        const auto centre = CoordsXY{ _loc }.toTileCentre();
        res.position = { centre, TileElementHeight(centre) };

        if (_size < kScatterToolMinimumSize || _size > kScatterToolMaximumSize)
        {
            LOG_ERROR("Invalid scatter size %u", _size);
            return Result(Status::invalidParameters, STR_CANT_POSITION_THIS_HERE, STR_ERR_VALUE_OUT_OF_RANGE);
        }

        const auto quantity = getScatterQuantity(_size, _density);
        if (!quantity.has_value())
        {
            LOG_ERROR("Invalid scatter density %u", EnumValue(_density));
            return Result(Status::invalidParameters, STR_CANT_POSITION_THIS_HERE, STR_ERR_VALUE_OUT_OF_RANGE);
        }

        const auto* sceneryEntry = ObjectEntryManager::GetObjectEntry<SmallSceneryEntry>(_sceneryType);
        if (sceneryEntry == nullptr)
        {
            LOG_ERROR("Invalid small scenery type %u", _sceneryType);
            return Result(Status::invalidParameters, STR_CANT_POSITION_THIS_HERE, STR_ERR_VALUE_OUT_OF_RANGE);
        }

        Random::RCT2::Seed seed{ _seed, ~_seed };
        Random::RCT2::Engine rng;
        rng.seed(seed);

        const auto fitsFourPerTile = !sceneryEntry->flags.hasAny(
            SmallSceneryFlag::occupiesFullTile, SmallSceneryFlag::occupiesHalfTile, SmallSceneryFlag::occupiesThreeQuarters);
        const auto searchForHeight = _loc.z != 0 && _searchForHeight;
        std::vector<bool> takenSpots(_size * _size * 4);

        auto quadrant = _quadrant;
        auto rotation = _loc.direction;
        auto anyPlaced = false;
        std::optional<Result> failure;
        money64 totalCost = 0;

        for (int32_t i = 0; i < quantity.value(); i++)
        {
            if (!sceneryEntry->flags.has(SmallSceneryFlag::occupiesFullTile))
            {
                quadrant = rng() & 3;
            }

            const auto column = rng() % _size;
            const auto row = rng() % _size;
            auto xOffset = static_cast<int32_t>(column) - (_size / 2);
            auto yOffset = static_cast<int32_t>(row) - (_size / 2);
            if (_size % 2 == 0)
            {
                xOffset += 1;
                yOffset += 1;
            }

            // Scenery that cannot be rotated by the player uses its rotation to pick a variation instead.
            if (!sceneryEntry->flags.has(SmallSceneryFlag::isRotatable))
            {
                rotation = (rotation + 1) & 3;
            }

            // A query places nothing, so it would charge for every item that lands on the same spot. When searching for a
            // height, such items are stacked instead.
            const auto spot = (column * _size + row) * 4 + (fitsFourPerTile ? quadrant & 3 : 0);
            if (!searchForHeight && takenSpots[spot])
            {
                continue;
            }
            takenSpots[spot] = true;

            auto loc = CoordsXYZD{ _loc.x + xOffset * kCoordsXYStep, _loc.y + yOffset * kCoordsXYStep, _loc.z, rotation };

            // A height picked with shift held is only a starting point; the tool searches upwards from there.
            auto zAttempts = searchForHeight ? 20 : 1;
            auto outOfFunds = false;

            for (; zAttempts != 0; zAttempts--)
            {
                auto placeAction = SmallSceneryPlaceAction(
                    loc, quadrant, _sceneryType, _primaryColour, _secondaryColour, _tertiaryColour);
                // In multiplayer this keeps the query hook from running per item: a server plugin rejecting one would leave the
                // clients, which do not have that plugin, with a different map.
                placeAction.SetFlags(GetFlags().without(CommandFlag::networked));
                const auto placeRes = executing ? ExecuteNested(&placeAction, gameState) : QueryNested(&placeAction, gameState);
                if (placeRes.error == Status::ok)
                {
                    totalCost += placeRes.cost;
                    anyPlaced = true;
                    break;
                }

                failure = placeRes;
                if (placeRes.error == Status::insufficientFunds)
                {
                    outOfFunds = true;
                    break;
                }

                loc.z += kCoordsZStep;
            }

            if (outOfFunds)
            {
                break;
            }
        }

        if (!anyPlaced && failure.has_value())
        {
            res.error = failure->error;
            res.errorMessage = failure->errorMessage;
            res.errorMessageArgs = failure->errorMessageArgs;
        }

        res.cost = totalCost;
        return res;
    }
} // namespace OpenRCT2::GameActions

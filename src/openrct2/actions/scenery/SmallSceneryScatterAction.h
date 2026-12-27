/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../../world/Scenery.h"
#include "../GameAction.hpp"

namespace OpenRCT2::GameActions
{
    class SmallSceneryScatterAction final : public GameActionBase<GameCommand::scatterSmallScenery>
    {
    private:
        CoordsXYZD _loc;
        uint8_t _quadrant{};
        ObjectEntryIndex _sceneryType{ kObjectEntryIndexNull };
        Drawing::Colour _primaryColour{};
        Drawing::Colour _secondaryColour{};
        Drawing::Colour _tertiaryColour{};
        uint16_t _size{ kScatterToolMinimumSize };
        ScatterToolDensity _density{ ScatterToolDensity::mediumDensity };
        uint32_t _seed{};
        bool _searchForHeight{};

    public:
        SmallSceneryScatterAction() = default;
        SmallSceneryScatterAction(
            const CoordsXYZD& loc, uint8_t quadrant, ObjectEntryIndex sceneryType, Drawing::Colour primaryColour,
            Drawing::Colour secondaryColour, Drawing::Colour tertiaryColour, uint16_t size, ScatterToolDensity density,
            uint32_t seed, bool searchForHeight);

        void AcceptParameters(GameActionParameterVisitor&) final;

        uint32_t GetCooldownTime() const final;
        uint16_t GetActionFlags() const override;

        void Serialise(DataSerialiser& stream) override;
        Result Query(GameState_t& gameState, Park::ParkData& park) const override;
        Result Execute(GameState_t& gameState, Park::ParkData& park) const override;

    private:
        Result queryExecute(GameState_t& gameState, bool executing) const;
    };
} // namespace OpenRCT2::GameActions

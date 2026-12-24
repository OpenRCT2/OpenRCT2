/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "Cheats.h"
#include "Date.h"
#include "Limits.h"
#include "core/Random.hpp"
#include "entity/EntityRegistry.h"
#include "interface/ZoomLevel.h"
#include "ride/Ride.h"
#include "ride/RideRatings.h"
#include "scenario/ScenarioOptions.h"
#include "scenes/editor/EditorStep.h"
#include "world/Banner.h"
#include "world/Location.hpp"
#include "world/ParkData.h"
#include "world/ScenerySelection.h"
#include "world/Weather.h"

#include <array>
#include <memory>
#include <vector>

namespace OpenRCT2
{
    using PeepSpawn = CoordsXYZD;

    struct GameState_t
    {
        Park::ParkData park{};
        Scenario::Options scenarioOptions;
        std::string pluginStorage;
        uint32_t currentTicks{};
        Date date;

        Weather::State weatherCurrent;
        Weather::State weatherNext;
        uint16_t weatherUpdateTimer;

        uint32_t nextGuestNumber;

        money64 scenarioCompletedCompanyValue;
        money64 scenarioCompanyValueRecord;
        random_engine_t scenarioRand;

        TileCoordsXY mapSize;

        Editor::Step editorStep;

        std::string scenarioCompletedBy;
        std::string scenarioFileName;

        std::vector<Banner> banners;

        EntityRegistry entities;

        // Ride storage for all the rides in the park, rides with RideId::Null are considered free.
        std::array<Ride, Limits::kMaxRidesInPark> rides{};
        size_t ridesEndOfUsedRange{};
        RideRating::UpdateStates rideRatingUpdateStates;
        std::vector<TileElement> tileElements;

        std::vector<ScenerySelection> restrictedScenery;

        std::vector<PeepSpawn> peepSpawns;

        uint16_t grassSceneryTileLoopPosition;
        CoordsXY widePathTileLoopPosition;

        uint8_t researchFundingLevel;
        ResearchPriorities researchPriorities;
        uint16_t researchProgress;
        uint8_t researchProgressStage;
        uint8_t researchExpectedMonth;
        uint8_t researchExpectedDay;
        std::optional<ResearchItem> researchLastItem;
        std::optional<ResearchItem> researchNextItem;
        std::vector<ResearchItem> researchItemsUninvented;
        std::vector<ResearchItem> researchItemsInvented;
        uint8_t researchUncompletedCategories;

        ScreenCoordsXY savedView;
        uint8_t savedViewRotation;
        ZoomLevel savedViewZoom;

        ObjectEntryIndex lastEntranceStyle;

        CheatsState cheats;
    };

    namespace Detail
    {
        // Only for getGameState() and swapGameState().
        extern std::unique_ptr<GameState_t> gGameState;
    } // namespace Detail

    inline GameState_t& getGameState()
    {
        return *Detail::gGameState;
    }

    void swapGameState(std::unique_ptr<GameState_t>& otherState);

    void gameStateInitAll(GameState_t& gameState, const TileCoordsXY& mapSize);
    void gameStateTick();
    void gameStateUpdateLogic();

} // namespace OpenRCT2

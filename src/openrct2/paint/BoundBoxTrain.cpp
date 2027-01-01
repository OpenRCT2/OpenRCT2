/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "BoundBoxTrain.h"

#include "../interface/Viewport.h"
#include "../ride/CarEntry.h"
#include "../ride/Ride.h"
#include "../ride/RideData.h"
#include "../ride/RideEntry.h"
#include "../ride/Track.h"
#include "../ride/TrackData.h"
#include "../ride/TrackIteration.h"
#include "../ride/Vehicle.h"
#include "../ride/VehicleGeometry.h"
#include "../ride/VehicleSubpositionData.h"
#include "../ride/ted/TrackElementDescriptor.h"
#include "../world/Map.h"
#include "../world/tile_element/TileElement.h"
#include "../world/tile_element/TrackElement.h"
#include "Paint.h"
#include "entity/Paint.Vehicle.h"

#include <algorithm>
#include <vector>

using namespace OpenRCT2::TrackMetadata;

namespace OpenRCT2::BoundBoxTrain
{
    static std::optional<Position> _position;
    static std::vector<Vehicle> _cars;

    bool Position::isOnSamePiece(const Position& rhs) const
    {
        return ride == rhs.ride && origin == rhs.origin && type == rhs.type;
    }

    int32_t getNumSteps(const Position& position)
    {
        return VehicleGetMoveInfoSize(VehicleTrackSubposition::standard, position.type, position.origin.direction);
    }

    static const VehicleInfo& getInfo(const Position& position)
    {
        const auto typeAndDirection = (EnumValue(position.type) << 2) | position.origin.direction;
        return gTrackVehicleInfo[EnumValue(VehicleTrackSubposition::standard)][typeAndDirection]->info[position.step];
    }

    static CoordsXYE getElement(const Position& position)
    {
        const auto& ted = GetTrackElementDescriptor(position.type);
        auto location = position.origin;
        location.z += ted.sequenceData.sequences[0].clearance.z;
        auto* trackElement = MapGetTrackElementAtOfTypeSeq(location, position.type, 0);
        return { position.origin, trackElement == nullptr ? nullptr : trackElement->as<TileElement>() };
    }

    static std::optional<Position> getAdjacentPiece(const Position& position, bool forwards)
    {
        auto element = getElement(position);
        if (element.element == nullptr)
            return std::nullopt;

        if (forwards)
        {
            CoordsXYE next;
            if (!trackBlockGetNext(&element, &next, nullptr, nullptr))
                return std::nullopt;
            element = next;
        }
        else
        {
            TrackBeginEnd previous;
            if (!trackBlockGetPrevious(element, &previous))
                return std::nullopt;
            element = { previous.end_x, previous.end_y, previous.begin_element };
        }

        const auto origin = GetTrackSegmentOrigin(element);
        if (!origin.has_value())
            return std::nullopt;

        Position result{ position.ride, *origin, element.element->asTrack()->getTrackType(), 0 };
        const auto numSteps = getNumSteps(result);
        if (numSteps == 0)
            return std::nullopt;
        result.step = forwards ? 0 : numSteps - 1;
        return result;
    }

    static bool step(Position& position, bool forwards)
    {
        const auto next = position.step + (forwards ? 1 : -1);
        if (next >= 0 && next < getNumSteps(position))
        {
            position.step = next;
            return true;
        }
        const auto piece = getAdjacentPiece(position, forwards);
        if (piece.has_value())
            position = *piece;
        return piece.has_value();
    }

    static CoordsXYZ getLocation(const Position& position)
    {
        const auto& info = getInfo(position);
        const auto& ted = GetTrackElementDescriptor(position.type);
        const auto* ride = GetRide(position.ride);
        const auto zOffset = ted.coordinates.zBegin + ride->getRideTypeDescriptor().Heights.VehicleZOffset;
        return CoordsXYZ{ position.origin } + CoordsXYZ{ info.x, info.y, info.z + zOffset };
    }

    static bool moveBack(Position& position, int32_t distance)
    {
        while (distance > 0)
        {
            const auto before = getLocation(position);
            if (!step(position, false))
                return false;
            distance -= RideVehicle::Geometry::getTranslationDistance(before - getLocation(position), false);
        }
        return true;
    }

    static bool createCars(const Position& head)
    {
        _cars.clear();
        const auto* ride = GetRide(head.ride);
        const auto* rideEntry = ride == nullptr ? nullptr : ride->getRideEntry();
        if (rideEntry == nullptr || getElement(head).element == nullptr)
            return false;

        auto position = head;
        int32_t previousSpacing = 0;
        for (int32_t i = 0; i < ride->numCarsPerTrain; i++)
        {
            const auto carIndex = ride->flags.has(RideFlag::reversedTrains) ? ride->numCarsPerTrain - 1 - i : i;
            const auto carEntryIndex = RideEntryGetVehicleAtPosition(ride->subtype, ride->numCarsPerTrain, carIndex);
            const auto spacing = static_cast<int32_t>(rideEntry->Cars[carEntryIndex].spacing / 2);
            if (i > 0 && !moveBack(position, previousSpacing + spacing))
                break;
            previousSpacing = spacing;

            const auto& info = getInfo(position);
            const auto location = getLocation(position);
            Vehicle car{};
            car.type = EntityType::vehicle;
            car.ride = ride->id;
            car.ride_subtype = ride->subtype;
            car.vehicle_type = carEntryIndex;
            car.SubType = i == 0 ? Vehicle::Type::head : Vehicle::Type::tail;
            car.x = location.x;
            car.y = location.y;
            car.z = location.z;
            car.orientation = info.yaw;
            car.pitch = info.pitch;
            car.roll = info.roll;
            car.target_seat_rotation = 4;
            car.seat_rotation = 4;
            car.colours = ride->vehicleColours
                              [ride->vehicleColourSettings == VehicleColourSettings::perCar
                                   ? std::min<int32_t>(carIndex, Limits::kMaxCarsPerTrain - 1)
                                   : 0];
            car.flags.set(VehicleFlag::carIsInverted, getElement(position).element->asTrack()->isInverted());
            car.flags.set(VehicleFlag::carIsReversed, ride->flags.has(RideFlag::reversedTrains));
            for (auto& peep : car.peep)
                peep = EntityId::GetNull();
            _cars.push_back(car);
        }
        return !_cars.empty();
    }

    bool show(const Position& position)
    {
        const auto numSteps = getNumSteps(position);
        hide();
        if (numSteps == 0)
            return false;

        auto head = position;
        head.step = std::clamp(head.step, 0, numSteps - 1);
        if (!createCars(head))
            return false;
        _position = head;
        return true;
    }

    void hide()
    {
        _position.reset();
        _cars.clear();
    }

    void move(int32_t steps)
    {
        if (!_position.has_value() || GetRide(_position->ride) == nullptr)
        {
            hide();
            return;
        }
        auto position = *_position;
        for (; steps > 0 && step(position, true); steps--)
            ;
        for (; steps < 0 && step(position, false); steps++)
            ;
        show(position);
    }

    std::optional<Position> getPosition()
    {
        return _position;
    }

    void paint(PaintSession& session, const CoordsXY& tilePos)
    {
        for (const auto& car : _cars)
        {
            if (CoordsXY{ car.x, car.y }.toTileStart() != tilePos)
                continue;

            session.CurrentlyDrawnEntity = nullptr;
            session.SpritePosition.x = car.x;
            session.SpritePosition.y = car.y;
            session.InteractionType = ViewportInteractionItem::none;
            PaintVehicle(session, car, ((session.CurrentRotation << 3) + car.orientation) & 0x1F);
        }
    }
} // namespace OpenRCT2::BoundBoxTrain

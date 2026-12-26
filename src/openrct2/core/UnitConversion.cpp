/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "UnitConversion.h"

namespace OpenRCT2
{
    uint64_t SquaredMetresToSquaredFeet(uint64_t squaredMetres)
    {
        // 1 metre squared = 10.7639104 feet squared
        // RCT2 approximates as 11
        return squaredMetres * 11uLL;
    }

    int64_t MetresToFeet(int32_t metres)
    {
        // 1 metre = 3.2808399 feet
        // RCT2 approximates as 3.28125 (840 / 256 == 105 / 32)
        return (metres * 105LL) / 32LL;
    }

    int32_t FeetToMetres(int32_t feet)
    {
        return static_cast<int32_t>((feet * 32LL) / 105LL);
    }

    int64_t MphToKmph(int32_t mph)
    {
        // 1 mph = 1.60934 kmph
        // RCT2 approximates as 1.609375
        return (mph * 1648LL) >> 10;
    }

    int64_t MphToDmps(int32_t mph)
    {
        // 1 mph = 4.4704 decimeters/s
        return (mph * 73243LL) >> 14;
    }

    int16_t BaseZToMetres(int16_t baseZ)
    {
        // (X / 2 - 7) * 1.5
        return static_cast<int16_t>(((baseZ / 2 - 7) * 3) / 2);
    }

    int32_t MetresToBaseZ(int16_t metres)
    {
        // ((X / 1.5) + 7) * 2
        return (metres * 4 + 42) / 3;
    }

    int32_t HeightUnitsToMetres(int32_t heightUnit)
    {
        // 1 unit = 0.75 metres
        return static_cast<int32_t>((heightUnit * 3LL) >> 2);
    }

    int32_t ToHumanReadableSpeed(int32_t baseSpeed)
    {
        // Divide this value by 29127 to get the human-readable max speed
        // (in RCT2, display_speed = (maxSpeed * 9) >> 18)
        return static_cast<int32_t>((baseSpeed * 9LL) >> 18);
    }

    int32_t ToHumanReadableAirTime(uint16_t airTime)
    {
        return airTime * 3;
    }

    int32_t ToHumanReadableRideLength(int32_t rideLength)
    {
        return rideLength >> 16;
    }
} // namespace OpenRCT2

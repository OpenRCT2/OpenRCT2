/*****************************************************************************
 * Copyright (c) 2020 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#ifdef ENABLE_SCRIPTING

    #include "../../ScriptEngine.h"

namespace OpenRCT2::Scripting
{

    inline JS::ScopedValue ToJSValue(JSContext* ctx, const VehicleColour& value)
    {
        using namespace JS;

        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "body", NewInt32(ctx, EnumValue(value.Body)));
        SetPropertyStr(ctx, obj.get(), "trim", NewInt32(ctx, EnumValue(value.Trim)));
        SetPropertyStr(ctx, obj.get(), "ternary", NewInt32(ctx, EnumValue(value.Tertiary)));
        SetPropertyStr(ctx, obj.get(), "tertiary", NewInt32(ctx, EnumValue(value.Tertiary)));
        return obj;
    }

    inline VehicleColour JSToVehicleColours(JSContext* ctx, JSValueConst val)
    {
        VehicleColour result{};
        result.Body = Drawing::clampColour(JS::ToOptionalUint(ctx, val, "body").value_or(0));
        result.Trim = Drawing::clampColour(JS::ToOptionalUint(ctx, val, "trim").value_or(0));
        if (const auto optTertiary = JS::ToOptionalUint(ctx, val, "tertiary"); optTertiary.has_value())
        {
            result.Tertiary = Drawing::clampColour(optTertiary.value());
        }
        else if (const auto optTernary = JS::ToOptionalUint(ctx, val, "ternary"); optTernary.has_value())
        {
            result.Tertiary = Drawing::clampColour(optTernary.value());
        }
        return result;
    }

    inline JS::ScopedValue ToJSValue(JSContext* ctx, const TrackColour& value)
    {
        using namespace JS;

        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "main", NewInt32(ctx, EnumValue(value.main)));
        SetPropertyStr(ctx, obj.get(), "additional", NewInt32(ctx, EnumValue(value.additional)));
        SetPropertyStr(ctx, obj.get(), "supports", NewInt32(ctx, EnumValue(value.supports)));
        return obj;
    }

    inline TrackColour JSToTrackColour(JSContext* ctx, JSValueConst val)
    {
        TrackColour result{};
        result.main = Drawing::clampColour(JS::ToOptionalUint(ctx, val, "main").value_or(0));
        result.additional = Drawing::clampColour(JS::ToOptionalUint(ctx, val, "additional").value_or(0));
        result.supports = Drawing::clampColour(JS::ToOptionalUint(ctx, val, "supports").value_or(0));
        return result;
    }

    class ScRide;
    extern ScRide gScRide;

    class ScRide final : public ScBase
    {
    private:
        struct RideData
        {
            RideId _rideId = RideId::GetNull();
        };

    public:
        void Register(JSContext* ctx);
        JSValue New(JSContext* ctx, RideId rideId);

    private:
        static void Finalize(JSRuntime* rt, JSValue thisVal);
        static RideData* GetRideData(JSValue thisVal);
        static Ride* GetRide(JSValue thisVal);

        static JSValue id_get(JSContext* ctx, JSValue thisVal);
        static JSValue object_get(JSContext* ctx, JSValue thisVal);
        static JSValue type_get(JSContext* ctx, JSValue thisVal);
        static JSValue classification_get(JSContext* ctx, JSValue thisVal);
        static JSValue category_get(JSContext* ctx, JSValue thisVal);
        static JSValue name_get(JSContext* ctx, JSValue thisVal);
        static JSValue name_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue status_get(JSContext* ctx, JSValue thisVal);
        static JSValue flags_get(JSContext* ctx, JSValue thisVal);
        static JSValue flags_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue mode_get(JSContext* ctx, JSValue thisVal);
        static JSValue mode_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue departFlags_get(JSContext* ctx, JSValue thisVal);
        static JSValue departFlags_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue minimumWaitingTime_get(JSContext* ctx, JSValue thisVal);
        static JSValue minimumWaitingTime_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue maximumWaitingTime_get(JSContext* ctx, JSValue thisVal);
        static JSValue maximumWaitingTime_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue vehicles_get(JSContext* ctx, JSValue thisVal);
        static JSValue vehicleColours_get(JSContext* ctx, JSValue thisVal);
        static JSValue vehicleColours_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue colourSchemes_get(JSContext* ctx, JSValue thisVal);
        static JSValue colourSchemes_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue stationStyle_get(JSContext* ctx, JSValue thisVal);
        static JSValue stationStyle_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue music_get(JSContext* ctx, JSValue thisVal);
        static JSValue music_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue stations_get(JSContext* ctx, JSValue thisVal);
        static JSValue price_get(JSContext* ctx, JSValue thisVal);
        static JSValue price_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue excitement_get(JSContext* ctx, JSValue thisVal);
        static JSValue excitement_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue intensity_get(JSContext* ctx, JSValue thisVal);
        static JSValue intensity_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue nausea_get(JSContext* ctx, JSValue thisVal);
        static JSValue nausea_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue totalCustomers_get(JSContext* ctx, JSValue thisVal);
        static JSValue totalCustomers_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue customerHistory_get(JSContext* ctx, JSValue thisVal);
        static JSValue itemsSold_get(JSContext* ctx, JSValue thisVal);
        static JSValue buildDate_get(JSContext* ctx, JSValue thisVal);
        static JSValue buildDate_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue age_get(JSContext* ctx, JSValue thisVal);
        static JSValue runningCost_get(JSContext* ctx, JSValue thisVal);
        static JSValue runningCost_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue totalProfit_get(JSContext* ctx, JSValue thisVal);
        static JSValue totalProfit_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue inspectionInterval_get(JSContext* ctx, JSValue thisVal);
        static JSValue inspectionInterval_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue value_get(JSContext* ctx, JSValue thisVal);
        static JSValue value_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue downtime_get(JSContext* ctx, JSValue thisVal);
        static JSValue reliability_get(JSContext* ctx, JSValue thisVal);
        static JSValue guestCount_get(JSContext* ctx, JSValue thisVal);
        static JSValue isEmpty_get(JSContext* ctx, JSValue thisVal);
        static JSValue incomePerHour_get(JSContext* ctx, JSValue thisVal);
        static JSValue profit_get(JSContext* ctx, JSValue thisVal);
        static JSValue liftHillSpeed_get(JSContext* ctx, JSValue thisVal);
        static JSValue liftHillSpeed_set(JSContext* ctx, JSValue thisVal, JSValue value);
        static JSValue maxLiftHillSpeed_get(JSContext* ctx, JSValue thisVal);
        static JSValue minLiftHillSpeed_get(JSContext* ctx, JSValue thisVal);
        static JSValue satisfaction_get(JSContext* ctx, JSValue thisVal);
        static JSValue popularity_get(JSContext* ctx, JSValue thisVal);
        static JSValue maxSpeed_get(JSContext* ctx, JSValue thisVal);
        static JSValue averageSpeed_get(JSContext* ctx, JSValue thisVal);
        static JSValue rideTime_get(JSContext* ctx, JSValue thisVal);
        static JSValue rideLength_get(JSContext* ctx, JSValue thisVal);
        static JSValue maxPositiveVerticalGs_get(JSContext* ctx, JSValue thisVal);
        static JSValue maxNegativeVerticalGs_get(JSContext* ctx, JSValue thisVal);
        static JSValue maxLateralGs_get(JSContext* ctx, JSValue thisVal);
        static JSValue totalAirTime_get(JSContext* ctx, JSValue thisVal);
        static JSValue numDrops_get(JSContext* ctx, JSValue thisVal);
        static JSValue numLiftHills_get(JSContext* ctx, JSValue thisVal);
        static JSValue highestDropHeight_get(JSContext* ctx, JSValue thisVal);
        static JSValue bonusValue_get(JSContext* ctx, JSValue thisVal);
        static JSValue numInversions_get(JSContext* ctx, JSValue thisVal);
        static JSValue numHoles_get(JSContext* ctx, JSValue thisVal);
        static JSValue trackShelteredEighths_get(JSContext* ctx, JSValue thisVal);
        static JSValue hasWaterSplashOrSpinningTunnel_get(JSContext* ctx, JSValue thisVal);
        static JSValue breakdown_get(JSContext* ctx, JSValue thisVal);
        static JSValue setBreakdown(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);
        static JSValue fixBreakdown(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);
    };
} // namespace OpenRCT2::Scripting

#endif

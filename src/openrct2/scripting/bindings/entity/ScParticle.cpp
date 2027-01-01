/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "ScParticle.hpp"

    #include "../../../GameState.h"
    #include "../../../core/EnumMap.hpp"
    #include "../../../entity/Particle.h"
    #include "../../../world/Location.hpp"

namespace OpenRCT2::Scripting
{
    static const EnumMap<uint8_t> CrashParticleTypeMap(
        {
            { "corner", 0 },
            { "rod", 1 },
            { "wheel", 2 },
            { "panel", 3 },
            { "seat", 4 },
        });

    ScCrashedVehicleParticle gScCrashedVehicleParticle;

    JSValue ScCrashedVehicleParticle::New(JSContext* ctx, EntityId entityId)
    {
        return gScEntity.NewDerivedInstance(ctx, entityId, gScCrashedVehicleParticle.GetProto());
    }

    void ScCrashedVehicleParticle::Register(JSContext* ctx)
    {
        static constexpr JSCFunctionListEntry funcs[] = {
            JS_CGETSET_DEF(
                "acceleration", &ScCrashedVehicleParticle::acceleration_get, &ScCrashedVehicleParticle::acceleration_set),
            JS_CGETSET_DEF("velocity", &ScCrashedVehicleParticle::velocity_get, &ScCrashedVehicleParticle::velocity_set),
            JS_CGETSET_DEF("colours", &ScCrashedVehicleParticle::colours_get, &ScCrashedVehicleParticle::colours_set),
            JS_CGETSET_DEF("timeToLive", &ScCrashedVehicleParticle::timeToLive_get, &ScCrashedVehicleParticle::timeToLive_set),
            JS_CGETSET_DEF(
                "crashParticleType", &ScCrashedVehicleParticle::crashedSpriteBase_get,
                &ScCrashedVehicleParticle::crashedSpriteBase_set),
            JS_CGETSET_DEF("frame", &ScCrashedVehicleParticle::frame_get, &ScCrashedVehicleParticle::frame_set),
            JS_CFUNC_DEF("launch", 1, &ScCrashedVehicleParticle::Launch),
        };
        gScCrashedVehicleParticle.RegisterDerived(ctx, gScEntity, funcs);
    }

    VehicleCrashParticle* ScCrashedVehicleParticle::GetCrashedVehicleParticle(JSValue thisVal)
    {
        auto id = GetEntityId(thisVal);
        return getGameState().entities.getEntity<VehicleCrashParticle>(id);
    }

    JSValue ScCrashedVehicleParticle::frame_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_UINT32(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            entity->frame = std::clamp<uint16_t>(value, 0, kCrashedVehicleParticleNumberSprites - 1)
                * kCrashedVehicleParticleFrameToSprite;
            entity->invalidate();
        }
        return JS_UNDEFINED;
    }
    JSValue ScCrashedVehicleParticle::frame_get(JSContext* ctx, JSValue thisVal)
    {
        auto entity = GetCrashedVehicleParticle(thisVal);
        auto frame = (entity != nullptr) ? entity->frame / kCrashedVehicleParticleFrameToSprite : 0;
        return JS_NewUint32(ctx, frame);
    }

    JSValue ScCrashedVehicleParticle::crashedSpriteBase_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_STR(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            auto newCrashedVehicleBase = CrashParticleTypeMap.TryGet(value);
            if (!newCrashedVehicleBase.has_value())
            {
                return JS_ThrowRangeError(ctx, "Unknown CrashParticleType '%s'", value.c_str());
            }
            entity->crashedSpriteBase = *newCrashedVehicleBase;
            entity->invalidate();
        }
        return JS_UNDEFINED;
    }
    JSValue ScCrashedVehicleParticle::crashedSpriteBase_get(JSContext* ctx, JSValue thisVal)
    {
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            return JS::NewString(ctx, CrashParticleTypeMap[entity->crashedSpriteBase]).release();
        }
        return JS_UNDEFINED;
    }

    JSValue ScCrashedVehicleParticle::timeToLive_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_UINT32(value, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            entity->timeToLive = value;
        }
        return JS_UNDEFINED;
    }
    JSValue ScCrashedVehicleParticle::timeToLive_get(JSContext* ctx, JSValue thisVal)
    {
        auto entity = GetCrashedVehicleParticle(thisVal);
        return JS_NewUint32(ctx, entity == nullptr ? 0 : entity->timeToLive);
    }

    JSValue ScCrashedVehicleParticle::velocity_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_OBJECT(obj, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            auto velocity = JS::ToCoordsXYZ(ctx, obj);
            entity->velocityX = velocity.x;
            entity->velocityY = velocity.y;
            entity->velocityZ = velocity.z;
        }
        return JS_UNDEFINED;
    }
    JSValue ScCrashedVehicleParticle::velocity_get(JSContext* ctx, JSValue thisVal)
    {
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            return JS::ToJSValue(ctx, CoordsXYZ(entity->velocityX, entity->velocityY, entity->velocityZ)).release();
        }
        return JS_UNDEFINED;
    }

    JSValue ScCrashedVehicleParticle::acceleration_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_OBJECT(obj, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            auto acceleration = JS::ToCoordsXYZ(ctx, obj);
            entity->accelerationX = acceleration.x;
            entity->accelerationY = acceleration.y;
            entity->accelerationZ = acceleration.z;
        }
        return JS_UNDEFINED;
    }
    JSValue ScCrashedVehicleParticle::acceleration_get(JSContext* ctx, JSValue thisVal)
    {
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            return JS::ToJSValue(ctx, CoordsXYZ(entity->accelerationX, entity->accelerationY, entity->accelerationZ)).release();
        }
        return JS_UNDEFINED;
    }

    JSValue ScCrashedVehicleParticle::Launch(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
    {
        JSValueConst launchData = argv[0];
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();

        if (!JS_IsUndefined(launchData) && !JS_IsObject(launchData))
            return JS_ThrowTypeError(ctx, "Expected object");

        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            using namespace JS;

            if (JS_IsUndefined(launchData))
            {
                entity->setSpriteData();
                entity->launch();
                return JS_UNDEFINED;
            }

            auto colours = GetPropertyStr(ctx, launchData, "colours");
            auto acceleration = GetPropertyStr(ctx, launchData, "acceleration");
            auto velocity = GetPropertyStr(ctx, launchData, "velocity");
            auto timeToLive = GetPropertyStr(ctx, launchData, "timeToLive");
            auto frame = GetPropertyStr(ctx, launchData, "frame");
            auto crashParticleType = GetPropertyStr(ctx, launchData, "crashParticleType");

            std::optional<std::array<Drawing::Colour, 2>> newColours;
            if (!JS_IsUndefined(colours.get()))
            {
                newColours = std::array{ static_cast<Drawing::Colour>(ToUint(ctx, colours.get(), "body")),
                                         static_cast<Drawing::Colour>(ToUint(ctx, colours.get(), "trim")) };
            }

            std::optional<CoordsXYZ> newAcceleration;
            if (!JS_IsUndefined(acceleration.get()))
            {
                newAcceleration = ToCoordsXYZ(ctx, acceleration.get());
            }

            std::optional<CoordsXYZ> newVelocity;
            if (!JS_IsUndefined(velocity.get()))
            {
                newVelocity = ToCoordsXYZ(ctx, velocity.get());
            }

            std::optional<uint16_t> newTimeToLive;
            if (!JS_IsUndefined(timeToLive.get()))
            {
                newTimeToLive = ToUint(ctx, timeToLive.get());
            }

            std::optional<uint16_t> newFrame;
            if (!JS_IsUndefined(frame.get()))
            {
                newFrame = std::min<uint32_t>(ToUint(ctx, frame.get()), kCrashedVehicleParticleNumberSprites - 1)
                    * kCrashedVehicleParticleFrameToSprite;
            }

            std::optional<uint16_t> newCrashedSpriteBase;
            if (!JS_IsUndefined(crashParticleType.get()))
            {
                auto key = ToStdString(ctx, crashParticleType.get());
                newCrashedSpriteBase = CrashParticleTypeMap.TryGet(key);
                if (!newCrashedSpriteBase.has_value())
                {
                    throw JS::RangeException(ctx, "Unknown CrashParticleType '{}'", key);
                }
            }

            entity->setSpriteData();
            entity->launch();

            if (newColours.has_value())
            {
                entity->colour[0] = (*newColours)[0];
                entity->colour[1] = (*newColours)[1];
            }
            if (newAcceleration.has_value())
            {
                entity->accelerationX = newAcceleration->x;
                entity->accelerationY = newAcceleration->y;
                entity->accelerationZ = newAcceleration->z;
            }
            if (newVelocity.has_value())
            {
                entity->velocityX = newVelocity->x;
                entity->velocityY = newVelocity->y;
                entity->velocityZ = newVelocity->z;
            }
            if (newTimeToLive.has_value())
            {
                entity->timeToLive = *newTimeToLive;
            }
            if (newFrame.has_value())
            {
                entity->frame = *newFrame;
            }
            if (newCrashedSpriteBase.has_value())
            {
                entity->crashedSpriteBase = *newCrashedSpriteBase;
            }

            entity->invalidate();
        }
        return JS_UNDEFINED;
    }

    JSValue ScCrashedVehicleParticle::colours_get(JSContext* ctx, JSValue thisVal)
    {
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            using namespace JS;

            ScopedValue obj = NewObject(ctx);
            SetPropertyStr(ctx, obj.get(), "body", NewInt32(ctx, EnumValue(entity->colour[0])));
            SetPropertyStr(ctx, obj.get(), "trim", NewInt32(ctx, EnumValue(entity->colour[1])));
            return obj.release();
        }
        return JS_UNDEFINED;
    }
    JSValue ScCrashedVehicleParticle::colours_set(JSContext* ctx, JSValue thisVal, JSValue jsValue)
    {
        JS_UNPACK_OBJECT(obj, ctx, jsValue);
        JS_THROW_IF_GAME_STATE_NOT_MUTABLE();
        auto entity = GetCrashedVehicleParticle(thisVal);
        if (entity != nullptr)
        {
            entity->colour[0] = static_cast<Drawing::Colour>(JS::ToUint(ctx, obj, "body"));
            entity->colour[1] = static_cast<Drawing::Colour>(JS::ToUint(ctx, obj, "trim"));
            entity->invalidate();
        }
        return JS_UNDEFINED;
    }
} // namespace OpenRCT2::Scripting

#endif

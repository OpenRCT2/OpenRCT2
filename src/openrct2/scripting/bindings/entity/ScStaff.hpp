/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#ifdef ENABLE_SCRIPTING

    #include "ScPeep.hpp"

namespace OpenRCT2
{
    enum class PeepAnimationType : uint8_t;
    enum class StaffType : uint8_t;
} // namespace OpenRCT2

namespace OpenRCT2::Scripting
{
    class ScPatrolArea;
    extern ScPatrolArea gScPatrolArea;

    class ScPatrolArea final : public ScBase
    {
    public:
        JSValue New(JSContext* ctx, EntityId staffId);
        void Register(JSContext* ctx);

    private:
        static void Finalize(JSRuntime* rt, JSValue thisVal);
        static Staff* GetStaff(JSValue thisVal);
        static void ModifyArea(
            JSContext* ctx, JSValueConst thisVal, JSValueConst coordsOrRange, bool reset, bool clearPrevious = false);

        static JSValue tiles_get(JSContext* ctx, JSValue thisVal);
        static JSValue tiles_set(JSContext* ctx, JSValue thisVal, JSValue value);

        static JSValue clear(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);
        static JSValue add(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);
        static JSValue remove(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);
        static JSValue contains(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);
    };

    class ScStaff : public ScPeep
    {
    public:
        static JSValue New(JSContext* ctx, EntityId entityId);
        void Register(JSContext* ctx);

    protected:
        static Staff* GetStaff(JSValue thisVal);

    private:
        static JSValue staffType_get(JSContext* ctx, JSValue thisVal);
        static JSValue staffType_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue colour_get(JSContext* ctx, JSValue thisVal);
        static JSValue colour_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue availableCostumes_get(JSContext* ctx, JSValue thisVal);
        static JSValue getCostumeStrings(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);
        static JSValue costume_get(JSContext* ctx, JSValue thisVal);
        static JSValue costume_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static JSValue patrolArea_get(JSContext* ctx, JSValue thisVal);

        static JSValue orders_get(JSContext* ctx, JSValue thisVal);
        static JSValue orders_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);

        static EnumMap<PeepAnimationType> animationsByStaffType(StaffType staffType);
        static JSValue getAnimationSpriteIds(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv);
        static JSValue availableAnimations_get(JSContext* ctx, JSValue thisVal);
        static JSValue animation_get(JSContext* ctx, JSValue thisVal);
        static JSValue animation_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);
        static JSValue animationOffset_get(JSContext* ctx, JSValue thisVal);
        static JSValue animationOffset_set(JSContext* ctx, JSValue thisVal, JSValue jsValue);
        static JSValue animationLength_get(JSContext* ctx, JSValue thisVal);
    };

    extern ScStaff gScStaff;

    class ScHandyman final : public ScStaff
    {
    public:
        static JSValue New(JSContext* ctx, EntityId entityId);
        void Register(JSContext* ctx);

    private:
        static JSValue lawnsMown_get(JSContext* ctx, JSValue thisVal);

        static JSValue gardensWatered_get(JSContext* ctx, JSValue thisVal);

        static JSValue litterSwept_get(JSContext* ctx, JSValue thisVal);

        static JSValue binsEmptied_get(JSContext* ctx, JSValue thisVal);
    };

    class ScHandyman;
    extern ScHandyman gScHandyman;

    class ScMechanic final : public ScStaff
    {
    public:
        static JSValue New(JSContext* ctx, EntityId entityId);
        void Register(JSContext* ctx);

    private:
        static JSValue ridesFixed_get(JSContext* ctx, JSValue thisVal);

        static JSValue ridesInspected_get(JSContext* ctx, JSValue thisVal);
    };

    class ScMechanic;
    extern ScMechanic gScMechanic;

    class ScSecurity final : public ScStaff
    {
    public:
        static JSValue New(JSContext* ctx, EntityId entityId);
        void Register(JSContext* ctx);

    private:
        static JSValue vandalsStopped_get(JSContext* ctx, JSValue thisVal);
    };

    class ScSecurity;
    extern ScSecurity gScSecurity;

    class ScEntertainer final : public ScStaff
    {
    public:
        static JSValue New(JSContext* ctx, EntityId entityId);
        void Register(JSContext* ctx);

    private:
        static JSValue guestsEntertained_get(JSContext* ctx, JSValue thisVal);
    };

    class ScEntertainer;
    extern ScEntertainer gScEntertainer;

} // namespace OpenRCT2::Scripting

#endif

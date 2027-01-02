/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "HookEngine.h"

    #include "../core/EnumMap.hpp"
    #include "ScriptEngine.h"

    #include <ranges>

using namespace OpenRCT2::Scripting;

static const EnumMap<HookType> HooksLookupTable(
    {
        { "action.query", HookType::actionQuery },
        { "action.execute", HookType::actionExecute },
        { "interval.tick", HookType::intervalTick },
        { "interval.day", HookType::intervalDay },
        { "network.chat", HookType::networkChat },
        { "network.authenticate", HookType::networkAuthenticate },
        { "network.join", HookType::networkJoin },
        { "network.leave", HookType::networkLeave },
        { "ride.ratings.calculate", HookType::rideRatingsCalculate },
        { "action.location", HookType::actionLocation },
        { "guest.generation", HookType::guestGeneration },
        { "vehicle.crash", HookType::vehicleCrash },
        { "map.change", HookType::mapChange },
        { "map.changed", HookType::mapChanged },
        { "map.resize", HookType::mapResize },
        { "map.save", HookType::mapSave },
        { "park.guest.softcap.calculate", HookType::parkCalculateGuestCap },
        { "ride.breakdown", HookType::rideBreakDown },
    });

HookType OpenRCT2::Scripting::GetHookType(const std::string& name)
{
    auto result = HooksLookupTable.find(name);
    return (result != HooksLookupTable.end()) ? result->second : HookType::notDefined;
}

HookEngine::HookEngine(ScriptEngine& scriptEngine)
    : _scriptEngine(scriptEngine)
{
    _hookMap.resize(kHookTypeCount);
    for (size_t i = 0; i < kHookTypeCount; i++)
    {
        _hookMap[i].Type = static_cast<HookType>(i);
    }
}

uint32_t HookEngine::Subscribe(HookType type, const std::shared_ptr<Plugin>& owner, const JS::Callback& function)
{
    auto& hookList = GetHookList(type);
    auto cookie = _nextCookie++;
    hookList.Hooks.emplace_back(cookie, owner, function);
    return cookie;
}

void HookEngine::Unsubscribe(HookType type, uint32_t cookie)
{
    auto& hookList = GetHookList(type);
    auto& hooks = hookList.Hooks;
    for (auto it = hooks.begin(); it != hooks.end(); it++)
    {
        if (it->Cookie == cookie)
        {
            hooks.erase(it);
            break;
        }
    }
}

void HookEngine::UnsubscribeAll(const std::shared_ptr<const Plugin>& owner)
{
    for (auto& hookList : _hookMap)
    {
        auto& hooks = hookList.Hooks;
        auto isOwner = [&](auto& obj) { return obj.Owner == owner; };
        hooks.erase(std::remove_if(hooks.begin(), hooks.end(), isOwner), hooks.end());
    }
}

void HookEngine::UnsubscribeAll()
{
    for (auto& hookList : _hookMap)
    {
        auto& hooks = hookList.Hooks;
        hooks.clear();
    }
}

bool HookEngine::HasSubscriptions(HookType type) const
{
    auto& hookList = GetHookList(type);
    return !hookList.Hooks.empty();
}

bool HookEngine::IsValidHookForPlugin(HookType type, Plugin& plugin) const
{
    if (type == HookType::mapChanged && plugin.GetMetadata().Type != PluginType::intransient)
    {
        return false;
    }
    return true;
}

void HookEngine::Call(HookType type, bool isGameStateMutable)
{
    // Hooks vector might be mutated by ExecutePluginCall, so we need to save all cookies and re-find them every iteration.
    const auto& hookList = GetHookList(type);
    const auto& hooks = hookList.Hooks;
    const auto cookies = hookList.getCookies();
    for (const auto cookie : cookies)
    {
        auto it = std::ranges::find(hooks, cookie, &Hook::Cookie);
        if (it == hooks.end())
        {
            continue;
        }
        _scriptEngine.ExecutePluginCall(it->Owner, it->Function.callback, {}, isGameStateMutable);
    }
}

void HookEngine::Call(HookType type, const JSValue arg, bool isGameStateMutable, bool keepArgsAlive)
{
    const auto& hookList = GetHookList(type);
    const auto& hooks = hookList.Hooks;
    const auto cookies = hookList.getCookies();
    for (const auto cookie : cookies)
    {
        auto it = std::ranges::find(hooks, cookie, &Hook::Cookie);
        if (it == hooks.end())
        {
            continue;
        }
        JSContext* ctx = it->Owner ? it->Owner->GetContext() : _scriptEngine.GetContext();
        _scriptEngine.ExecutePluginCall(it->Owner, it->Function.callback, { JS_DupValue(ctx, arg) }, isGameStateMutable, false);
    }

    if (!keepArgsAlive)
    {
        // One final free as we are the "owner" of the passed arg
        JSContext* ctx = _scriptEngine.GetContext();
        JS_FreeValue(ctx, arg);
    }
}

void HookEngine::Call(
    HookType type, const std::initializer_list<std::pair<std::string, HookValue>>& args, bool isGameStateMutable)
{
    const auto& hookList = GetHookList(type);
    const auto& hooks = hookList.Hooks;
    const auto cookies = hookList.getCookies();
    for (const auto cookie : cookies)
    {
        auto it = std::ranges::find(hooks, cookie, &Hook::Cookie);
        if (it == hooks.end())
        {
            continue;
        }
        using namespace JS;
        JSContext* ctx = it->Owner.get()->GetContext();

        // Convert key/value pairs into an object
        ScopedValue obj = NewObject(ctx);
        for (const auto& arg : args)
        {
            ScopedValue member = std::visit(
                HookValuesToJS{
                    [ctx](int64_t v) { return NewInt64(ctx, v); },
                    [ctx](uint32_t v) { return NewInt64(ctx, v); },
                    [ctx](int32_t v) { return NewInt32(ctx, v); },
                    [ctx](uint16_t v) { return NewInt32(ctx, v); },
                    [ctx](int16_t v) { return NewInt32(ctx, v); },
                    [ctx](const std::string& v) { return NewString(ctx, v); },
                },
                arg.second);
            SetPropertyStr(ctx, obj.get(), arg.first, std::move(member));
        }

        _scriptEngine.ExecutePluginCall(it->Owner, it->Function.callback, { obj.get() }, isGameStateMutable, true);
    }
}

HookList& HookEngine::GetHookList(HookType type)
{
    auto index = static_cast<size_t>(type);
    return _hookMap[index];
}

const HookList& HookEngine::GetHookList(HookType type) const
{
    auto index = static_cast<size_t>(type);
    return _hookMap[index];
}

std::vector<uint32_t> OpenRCT2::Scripting::HookList::getCookies() const
{
    std::vector<uint32_t> result;
    result.reserve(Hooks.size());
    for (const auto& hook : Hooks)
    {
        result.emplace_back(hook.Cookie);
    }
    return result;
}

#endif

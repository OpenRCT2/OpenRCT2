/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "ScriptEngine.h"

    #include "../Context.h"
    #include "../Diagnostic.h"
    #include "../PlatformEnvironment.h"
    #include "../actions/GameAction.hpp"
    #include "../actions/general/CustomAction.h"
    #include "../actions/peep/StaffHireNewAction.h"
    #include "../actions/scenery/BannerPlaceAction.h"
    #include "../actions/scenery/LargeSceneryPlaceAction.h"
    #include "../actions/scenery/WallPlaceAction.h"
    #include "../config/Config.h"
    #include "../core/Console.hpp"
    #include "../core/EnumMap.hpp"
    #include "../core/File.h"
    #include "../core/FileScanner.h"
    #include "../core/FileWatcher.h"
    #include "../core/Path.hpp"
    #include "../interface/InteractiveConsole.h"
    #include "../platform/Platform.h"
    #include "../ride/ted/PitchAndRoll.h"
    #include "bindings/entity/ScBalloon.hpp"
    #include "bindings/entity/ScDuck.hpp"
    #include "bindings/entity/ScEntity.hpp"
    #include "bindings/entity/ScGuest.hpp"
    #include "bindings/entity/ScLitter.hpp"
    #include "bindings/entity/ScMoneyEffect.hpp"
    #include "bindings/entity/ScParticle.hpp"
    #include "bindings/entity/ScStaff.hpp"
    #include "bindings/entity/ScVehicle.hpp"
    #include "bindings/game/ScCheats.hpp"
    #include "bindings/game/ScConsole.hpp"
    #include "bindings/game/ScContext.hpp"
    #include "bindings/game/ScDisposable.hpp"
    #include "bindings/game/ScPlugin.hpp"
    #include "bindings/game/ScProfiler.hpp"
    #include "bindings/network/ScNetwork.hpp"
    #include "bindings/network/ScPlayer.hpp"
    #include "bindings/network/ScPlayerGroup.hpp"
    #include "bindings/network/ScSocket.hpp"
    #include "bindings/object/ScInstalledObject.hpp"
    #include "bindings/object/ScObject.hpp"
    #include "bindings/object/ScObjectManager.h"
    #include "bindings/ride/ScRide.hpp"
    #include "bindings/ride/ScRideStation.hpp"
    #include "bindings/ride/ScTrackIterator.h"
    #include "bindings/world/ScAward.hpp"
    #include "bindings/world/ScDate.hpp"
    #include "bindings/world/ScMap.hpp"
    #include "bindings/world/ScPark.hpp"
    #include "bindings/world/ScParkMessage.hpp"
    #include "bindings/world/ScPathConnection.h"
    #include "bindings/world/ScPathNavigator.h"
    #include "bindings/world/ScResearch.hpp"
    #include "bindings/world/ScScenario.hpp"
    #include "bindings/world/ScTile.hpp"
    #include "bindings/world/ScTileElement.hpp"
    #include "bindings/world/ScWeather.hpp"

    #include <memory>
    #include <stdexcept>
    #include <string>

using namespace OpenRCT2;
using namespace OpenRCT2::Scripting;

using OpenRCT2::TrackMetadata::TrackPitch;
using OpenRCT2::TrackMetadata::TrackRoll;

static const EnumMap<ScriptedSessionTickKind> kScriptedSessionYieldKindNames{
    { "scripting", ScriptedSessionTickKind::scripting },
    { "simulation", ScriptedSessionTickKind::simulation },
};

struct ExpressionStringifier final
{
private:
    std::stringstream _ss;
    JSContext* _context{};
    int32_t _indent{};

    ExpressionStringifier(JSContext* ctx)
        : _context(ctx)
    {
    }

    void PushIndent(int32_t c = 1)
    {
        _indent += c;
    }

    void PopIndent(int32_t c = 1)
    {
        _indent -= c;
    }

    void LineFeed()
    {
        _ss << "\n" << std::string(_indent, ' ');
    }

    void Stringify(const JSValue val, bool canStartWithNewLine, int32_t nestLevel)
    {
        if (nestLevel >= 8)
        {
            _ss << "[...]";
            return;
        }

        if (JS_IsUndefined(val))
        {
            _ss << "undefined";
        }
        else if (JS_IsNull(val))
        {
            _ss << "null";
        }
        else if (JS_IsUninitialized(val))
        {
            _ss << "uninitialized";
        }
        else if (JS_IsBool(val))
        {
            _ss << (JS_VALUE_GET_BOOL(val) ? "true" : "false");
        }
        else if (JS_IsNumber(val) || JS_IsBigInt(val))
        {
            StringifyNumber(val);
        }
        else if (JS_IsString(val))
        {
            StringifyString(val);
        }
        else if (JS_IsObject(val))
        {
            if (JS_IsFunction(_context, val))
            {
                StringifyFunction(val);
            }
            else if (JS_IsArray(val))
            {
                StringifyArray(val, canStartWithNewLine, nestLevel);
            }
            else if (JS_IsError(val))
            {
                StringifyError(val);
            }
            else
            {
                StringifyObject(val, canStartWithNewLine, nestLevel);
            }
        }
        else if (JS_IsArrayBuffer(val))
        {
            _ss << "[Buffer]";
        }
        else
        {
            _ss << "[Unknown Value]";
        }
    }

    void StringifyArray(const JSValue val, bool canStartWithNewLine, int32_t nestLevel)
    {
        constexpr int64_t maxItemsToShow = 4;

        int64_t arrayLen;
        if (JS_GetLength(_context, val, &arrayLen) == -1)
        {
            _ss << "[error printing array]";
        }
        else if (arrayLen == 0)
        {
            _ss << "[]";
        }
        else if (arrayLen == 1)
        {
            _ss << "[ ";
            JSValue prop = JS_GetPropertyInt64(_context, val, 0);
            Stringify(prop, false, nestLevel + 1);
            JS_FreeValue(_context, prop);
            _ss << " ]";
        }
        else
        {
            if (canStartWithNewLine)
            {
                PushIndent();
                LineFeed();
            }
            _ss << "[ ";
            PushIndent(2);
            for (int64_t i = 0; i < arrayLen; i++)
            {
                if (i != 0)
                {
                    _ss << ",";
                    LineFeed();
                }
                if (i >= maxItemsToShow)
                {
                    auto remainingItemsNotShown = arrayLen - maxItemsToShow;
                    if (remainingItemsNotShown == 1)
                    {
                        _ss << "... 1 more item";
                    }
                    else
                    {
                        _ss << "... " << std::to_string(remainingItemsNotShown) << " more items";
                    }
                    break;
                }

                JSValue prop = JS_GetPropertyInt64(_context, val, i);
                Stringify(prop, false, nestLevel + 1);
                JS_FreeValue(_context, prop);
            }
            _ss << " ]";
            PopIndent(2);
            if (canStartWithNewLine)
            {
                PopIndent();
            }
        }
    }

    void StringifyObject(const JSValue val, bool canStartWithNewLine, int32_t nestLevel)
    {
        std::vector<JSAtom> propsVec;

        // To correctly get all properties of an object, we must walk up the stack of prototypes until we get to the Object
        // prototype. This is because JS_GetOwnPropertyNames only returns the "own" properties, not inherited ones.
        JSValue blankValue = JS_NewObject(_context);
        JSValue objProto = JS_GetPrototype(_context, blankValue);
        JS_FreeValue(_context, blankValue);
        JSValue propsObj = JS_DupValue(_context, val);
        while (true)
        {
            JSValue nextPropsObj = JS_GetPrototype(_context, propsObj);
            if (JS_IsNull(nextPropsObj))
            {
                // The prototype of the Object prototype is null.
                JS_FreeValue(_context, nextPropsObj);
                break;
            }

            JSPropertyEnum* props;
            uint32_t propsLen;
            if (JS_GetOwnPropertyNames(
                    _context, &props, &propsLen, propsObj, JS_GPN_STRING_MASK | JS_GPN_SYMBOL_MASK | JS_GPN_PRIVATE_MASK)
                == -1)
            {
                JS_FreeValue(_context, nextPropsObj);
                break;
            }
            propsVec.reserve(propsLen);
            for (uint32_t i = 0; i < propsLen; i++)
            {
                JS_DupAtom(_context, props[i].atom);
                propsVec.push_back(props[i].atom);
            }
            JS_FreePropertyEnum(_context, props, propsLen);

            JS_FreeValue(_context, propsObj);
            propsObj = nextPropsObj;
        }
        JS_FreeValue(_context, propsObj);
        JS_FreeValue(_context, objProto);

        if (propsVec.size() == 0)
        {
            _ss << "{}";
        }
        else if (propsVec.size() == 1)
        {
            _ss << "{ ";

            const char* key = JS_AtomToCString(_context, propsVec[0]);
            if (key)
            {
                _ss << key << ": ";
                JS_FreeCString(_context, key);
            }
            else
            {
                // For some reason the key was not a string
                _ss << "?: ";
            }

            JSValue prop = JS_GetProperty(_context, val, propsVec[0]);
            Stringify(prop, true, nestLevel + 1);
            JS_FreeValue(_context, prop);

            _ss << " }";
        }
        else
        {
            if (canStartWithNewLine)
            {
                PushIndent();
                LineFeed();
            }

            _ss << "{ ";
            PushIndent(2);

            for (uint32_t i = 0; i < propsVec.size(); i++)
            {
                if (i != 0)
                {
                    _ss << ",";
                    LineFeed();
                }
                const char* key = JS_AtomToCString(_context, propsVec[i]);
                if (key)
                {
                    _ss << key << ": ";
                    JS_FreeCString(_context, key);
                }
                else
                {
                    // For some reason the key was not a string
                    _ss << "?: ";
                }

                JSValue prop = JS_GetProperty(_context, val, propsVec[i]);
                Stringify(prop, true, nestLevel + 1);
                JS_FreeValue(_context, prop);
            }

            PopIndent(2);
            _ss << " }";

            if (canStartWithNewLine)
            {
                PopIndent();
            }
        }

        for (size_t i = 0; i < propsVec.size(); i++)
        {
            JS_FreeAtom(_context, propsVec[i]);
        }
    }

    void StringifyFunction(const JSValue val)
    {
        if (JS_IsConstructor(_context, val))
        {
            _ss << "[Constructor]";
        }
        else
        {
            _ss << "[Function]";
        }
    }

    void StringifyString(const JSValue val)
    {
        size_t len;
        const char* str = JS_ToCStringLen(_context, &len, val);
        if (str)
        {
            _ss << "'" << std::string_view(str, len) << "'";
            JS_FreeCString(_context, str);
        }
        else
        {
            _ss << "[error printing string]";
        }
    }

    void StringifyNumber(const JSValue val)
    {
        if (JS_VALUE_GET_TAG(val) == JS_TAG_INT)
        {
            _ss << std::to_string(JS_VALUE_GET_INT(val));
        }
        else if (JS_TAG_IS_FLOAT64(JS_VALUE_GET_TAG(val)))
        {
            const double d = JS_VALUE_GET_FLOAT64(val);
            const int64_t i = static_cast<int64_t>(d);
            if (AlmostEqual<double>(d, i))
            {
                _ss << std::to_string(i);
            }
            else
            {
                _ss << std::to_string(d);
            }
        }
        else if (JS_VALUE_GET_TAG(val) == JS_TAG_SHORT_BIG_INT)
        {
            _ss << std::to_string(JS_VALUE_GET_SHORT_BIG_INT(val));
        }
        else if (JS_VALUE_GET_TAG(val) == JS_TAG_BIG_INT)
        {
            const char* str = JS_ToCString(_context, val);
            if (str)
            {
                _ss << str;
                JS_FreeCString(_context, str);
            }
            else
            {
                _ss << "[BitInt error]";
            }
        }
    }

    void StringifyError(const JSValue val)
    {
        const char* str = JS_ToCString(_context, val);
        if (str)
        {
            _ss << str;
            JS_FreeCString(_context, str);
        }
        else
        {
            _ss << "[error]";
        }
        JSValue stackVal = JS_GetPropertyStr(_context, val, "stack");
        if (!JS_IsUndefined(stackVal))
        {
            const char* stackStr = JS_ToCString(_context, stackVal);
            if (stackStr)
            {
                LineFeed();
                std::string_view view(stackStr);
                if (view.ends_with('\n'))
                    view = view.substr(0, view.length() - 1);
                _ss << view;
                JS_FreeCString(_context, stackStr);
            }
            else
            {
                LineFeed();
                _ss << "[no stack trace]";
            }
        }
        JS_FreeValue(_context, stackVal);
    }

    // Taken from http://en.cppreference.com/w/cpp/types/numeric_limits/epsilon
    template<class T>
    static std::enable_if<!std::numeric_limits<T>::is_integer, bool>::type AlmostEqual(T x, T y, int32_t ulp = 20)
    {
        // the machine epsilon has to be scaled to the magnitude of the values used
        // and multiplied by the desired precision in ULPs (units in the last place)
        return std::abs(x - y) <= std::numeric_limits<T>::epsilon() * std::abs(x + y) * ulp
            // unless the result is subnormal
            || std::abs(x - y)
            < (std::numeric_limits<T>::min)(); // TODO: Remove parentheses around min once the macro is removed
    }

public:
    static std::string StringifyExpression(JSContext* ctx, const JSValue val)
    {
        ExpressionStringifier instance(ctx);
        instance.Stringify(val, false, 0);
        return instance._ss.str();
    }
};

ScriptEngine::ScriptEngine(InteractiveConsole& console, IPlatformEnvironment& env)
    : _console(console)
    , _env(env)
    , _hookEngine(*this)
{
}

void ScriptEngine::Initialise()
{
    if (_initialised)
        throw std::runtime_error("Script engine already initialised.");
    if (!_runtime)
    {
        _runtime = JS_NewRuntime();
        if (!_runtime)
            throw std::runtime_error("QuickJS: cannot allocate JS runtime\n");

    #ifndef NDEBUG
        // Dump JS engine memory leaks
        JS_SetDumpFlags(_runtime, JS_DUMP_LEAKS);
    #endif
    }

    JS_SetMaxStackSize(_runtime, kJsStackSize);

    _replContext = JS_NewContext(_runtime);
    if (!_replContext)
        throw std::runtime_error("QuickJS: cannot allocate REPL JS context\n");
    RegisterClasses(_replContext);
    InitialiseContext(_replContext);

    _initialised = true;
    _transientPluginsEnabled = false;
    _transientPluginsStarted = false;

    LoadSharedStorage();
    ClearParkStorage();
}

JSRuntime* ScriptEngine::_runtime = nullptr;
ScAward Scripting::gScAward;
ScCheats Scripting::gScCheats;
ScWeather Scripting::gScWeather;
ScWeatherState Scripting::gScWeatherState;
ScConfiguration Scripting::gScConfiguration;
ScConsole Scripting::gScConsole;
ScContext Scripting::gScContext;
ScDate Scripting::gScDate;
ScDisposable Scripting::gScDisposable;
ScMap Scripting::gScMap;
ScNetwork Scripting::gScNetwork;
ScObjectManager Scripting::gScObjectManager;
ScInstalledObject Scripting::gScInstalledObject;
ScSceneryObject Scripting::gScSceneryObject;
ScSmallSceneryObject Scripting::gScSmallSceneryObject;
ScLargeSceneryObjectTile Scripting::gScLargeSceneryObjectTile;
ScLargeSceneryObject Scripting::gScLargeSceneryObject;
ScFootpathSurfaceObject Scripting::gScFootpathSurfaceObject;
ScSceneryGroupObject Scripting::gScSceneryGroupObject;
ScObject Scripting::gScObject;
ScRideObject Scripting::gScRideObject;
ScPark Scripting::gScPark;
ScParkMessage Scripting::gScParkMessage;
ScPlayer Scripting::gScPlayer;
ScPlayerGroup Scripting::gScPlayerGroup;
ScProfiler Scripting::gScProfiler;
ScResearch Scripting::gScResearch;
ScRide Scripting::gScRide;
ScRideStation Scripting::gScRideStation;
ScRideObjectVehicle Scripting::gScRideObjectVehicle;
ScTile Scripting::gScTile;
ScTileElement Scripting::gScTileElement;
ScTrackIterator Scripting::gScTrackIterator;
ScTrackSegment Scripting::gScTrackSegment;
ScPathConnection Scripting::gScPathConnection;
ScPathNavigator Scripting::gScPathNavigator;
ScEntity Scripting::gScEntity;
ScThought Scripting::gScThought;
    #ifndef DISABLE_NETWORK
ScSocket Scripting::gScSocket;
ScListener Scripting::gScListener;
    #endif
ScScenario Scripting::gScScenario;
ScScenarioObjective Scripting::gScScenarioObjective;
ScPatrolArea Scripting::gScPatrolArea;
ScPlugin Scripting::gScPlugin;

void ScriptEngine::RegisterClasses(JSContext* ctx)
{
    gScAward.Register(ctx);
    gScCheats.Register(ctx);
    gScWeather.Register(ctx);
    gScWeatherState.Register(ctx);
    gScConfiguration.Register(ctx);
    gScConsole.Register(ctx);
    gScContext.Register(ctx);
    gScDate.Register(ctx);
    gScDisposable.Register(ctx);
    gScMap.Register(ctx);
    gScNetwork.Register(ctx);
    gScObjectManager.Register(ctx);
    gScInstalledObject.Register(ctx);
    gScObject.Register(ctx);
    gScRideObject.Register(ctx);
    gScSceneryObject.Register(ctx);
    gScSmallSceneryObject.Register(ctx);
    gScLargeSceneryObjectTile.Register(ctx);
    gScLargeSceneryObject.Register(ctx);
    gScFootpathSurfaceObject.Register(ctx);
    gScSceneryGroupObject.Register(ctx);
    gScPark.Register(ctx);
    gScParkMessage.Register(ctx);
    gScPlayer.Register(ctx);
    gScPlayerGroup.Register(ctx);
    gScProfiler.Register(ctx);
    gScResearch.Register(ctx);
    gScRide.Register(ctx);
    gScRideStation.Register(ctx);
    gScRideObjectVehicle.Register(ctx);
    gScTile.Register(ctx);
    gScTileElement.Register(ctx);
    gScTrackIterator.Register(ctx);
    gScTrackSegment.Register(ctx);
    gScPathConnection.Register(ctx);
    gScPathNavigator.Register(ctx);
    gScEntity.Register(ctx);
    gScPeep.Register(ctx);
    gScGuest.Register(ctx);
    gScDuck.Register(ctx);
    gScStaff.Register(ctx);
    gScHandyman.Register(ctx);
    gScMechanic.Register(ctx);
    gScSecurity.Register(ctx);
    gScEntertainer.Register(ctx);
    gScBalloon.Register(ctx);
    gScLitter.Register(ctx);
    gScMoneyEffect.Register(ctx);
    gScCrashedVehicleParticle.Register(ctx);
    gScVehicle.Register(ctx);
    gScThought.Register(ctx);
    #ifndef DISABLE_NETWORK
    gScSocket.Register(ctx);
    gScListener.Register(ctx);
    #endif
    gScScenario.Register(ctx);
    gScScenarioObjective.Register(ctx);
    gScPatrolArea.Register(ctx);
    gScPlugin.Register(ctx);
}

void ScriptEngine::UnregisterClasses()
{
    gScAward.Unregister();
    gScCheats.Unregister();
    gScWeather.Unregister();
    gScWeatherState.Unregister();
    gScConfiguration.Unregister();
    gScConsole.Unregister();
    gScContext.Unregister();
    gScDate.Unregister();
    gScDisposable.Unregister();
    gScMap.Unregister();
    gScNetwork.Unregister();
    gScObjectManager.Unregister();
    gScInstalledObject.Unregister();
    gScObject.Unregister();
    gScRideObject.Unregister();
    gScSceneryObject.Unregister();
    gScSmallSceneryObject.Unregister();
    gScLargeSceneryObjectTile.Unregister();
    gScLargeSceneryObject.Unregister();
    gScFootpathSurfaceObject.Unregister();
    gScSceneryGroupObject.Unregister();
    gScPark.Unregister();
    gScParkMessage.Unregister();
    gScPlayer.Unregister();
    gScPlayerGroup.Unregister();
    gScProfiler.Unregister();
    gScResearch.Unregister();
    gScRide.Unregister();
    gScRideStation.Unregister();
    gScRideObjectVehicle.Unregister();
    gScTile.Unregister();
    gScTileElement.Unregister();
    gScTrackIterator.Unregister();
    gScTrackSegment.Unregister();
    gScPathConnection.Unregister();
    gScPathNavigator.Unregister();
    gScEntity.Unregister();
    gScPeep.Unregister();
    gScGuest.Unregister();
    gScDuck.Unregister();
    gScStaff.Unregister();
    gScHandyman.Unregister();
    gScMechanic.Unregister();
    gScSecurity.Unregister();
    gScEntertainer.Unregister();
    gScBalloon.Unregister();
    gScLitter.Unregister();
    gScMoneyEffect.Unregister();
    gScCrashedVehicleParticle.Unregister();
    gScVehicle.Unregister();
    gScThought.Unregister();
    #ifndef DISABLE_NETWORK
    gScSocket.Unregister();
    gScListener.Unregister();
    #endif
    gScScenario.Unregister();
    gScScenarioObjective.Unregister();
    gScPatrolArea.Unregister();
    gScPlugin.Unregister();
}

JSContext* ScriptEngine::CreateContext() const
{
    JSContext* newCtx = JS_NewContext(_runtime);
    if (!newCtx)
    {
        throw std::runtime_error("QuickJS: cannot allocate JS context\n");
    }
    InitialiseContext(newCtx);

    for (const auto& ext : _extensions)
    {
        ext.newContext(newCtx);
    }
    return newCtx;
}

void ScriptEngine::InitialiseContext(JSContext* ctx) const
{
    JSValue glb = JS_GetGlobalObject(ctx);
    JS_SetPropertyStr(ctx, glb, "cheats", gScCheats.New(ctx));
    JS_SetPropertyStr(ctx, glb, "climate", gScWeather.New(ctx));
    JS_SetPropertyStr(ctx, glb, "console", gScConsole.New(ctx, _console));
    JS_SetPropertyStr(ctx, glb, "context", gScContext.New(ctx));
    JS_SetPropertyStr(ctx, glb, "date", gScDate.New(ctx));
    JS_SetPropertyStr(ctx, glb, "map", gScMap.New(ctx));
    JS_SetPropertyStr(ctx, glb, "network", gScNetwork.New(ctx));
    JS_SetPropertyStr(ctx, glb, "park", gScPark.New(ctx));
    JS_SetPropertyStr(ctx, glb, "pluginManager", gScPlugin.New(ctx));
    JS_SetPropertyStr(ctx, glb, "profiler", gScProfiler.New(ctx));
    JS_SetPropertyStr(ctx, glb, "scenario", gScScenario.New(ctx));
    JS_SetPropertyStr(ctx, glb, "objectManager", gScObjectManager.New(ctx));
    JS_FreeValue(ctx, glb);

    RegisterConstants(ctx);
}

ScriptEngine::~ScriptEngine()
{
    if (_replContext)
    {
        JS_FreeValue(_replContext, _sharedStorage);
        JS_FreeValue(_replContext, _parkStorage);
        JS_FreeContext(_replContext);
        _replContext = nullptr;
    }
    CleanupScriptedSession();
    for (const ExtensionCallbacks& ext : _extensions)
    {
        ext.unregister();
    }
    UnregisterClasses();
    if (_runtime)
    {
        JS_FreeRuntime(_runtime);
        _runtime = nullptr;
    }
}

class ConstantBuilder
{
private:
    JSContext* _ctx;
    JSValue _obj;

public:
    ConstantBuilder(JSContext* ctx)
        : _ctx(ctx)
    {
        _obj = JS_GetGlobalObject(_ctx);
    }

    ConstantBuilder& Namespace(std::string_view ns)
    {
        // Create a new object for namespace
        // Keep a reference to the namespace object
        JS_FreeValue(_ctx, _obj);
        _obj = JS_NewObject(_ctx);

        // Place the namespace object into the global context
        JSValue global = JS_GetGlobalObject(_ctx);
        JS_SetPropertyStr(_ctx, global, std::string(ns).c_str(), JS_DupValue(_ctx, _obj));
        JS_FreeValue(_ctx, global);

        return *this;
    }

    ConstantBuilder& Constant(std::string_view name, int32_t value)
    {
        JS_SetPropertyStr(_ctx, _obj, std::string(name).c_str(), JS_NewInt32(_ctx, value));
        return *this;
    }

    ~ConstantBuilder()
    {
        JS_FreeValue(_ctx, _obj);
    }
};

void ScriptEngine::RegisterConstants(JSContext* ctx)
{
    ConstantBuilder builder(ctx);
    builder.Namespace("TrackSlope")
        .Constant("None", EnumValue(TrackPitch::none))
        .Constant("Up25", EnumValue(TrackPitch::up25))
        .Constant("Up60", EnumValue(TrackPitch::up60))
        .Constant("Down25", EnumValue(TrackPitch::down25))
        .Constant("Down60", EnumValue(TrackPitch::down60))
        .Constant("Up90", EnumValue(TrackPitch::up90))
        .Constant("Down90", EnumValue(TrackPitch::down90));
    builder.Namespace("TrackBanking")
        .Constant("None", EnumValue(TrackRoll::none))
        .Constant("BankLeft", EnumValue(TrackRoll::left))
        .Constant("BankRight", EnumValue(TrackRoll::right))
        .Constant("UpsideDown", EnumValue(TrackRoll::upsideDown));
}

void ScriptEngine::RefreshPlugins()
{
    // Get a list of removed and added plugin files
    auto pluginFiles = GetPluginFiles();
    std::vector<std::string> plugins;
    std::vector<std::string> removedPlugins;
    std::vector<std::string> addedPlugins;
    for (const auto& plugin : _plugins)
    {
        if (plugin->HasPath())
        {
            plugins.emplace_back(plugin->GetPath());
        }
    }

    // The lists need to be sorted for std::set_difference to work properly
    std::sort(pluginFiles.begin(), pluginFiles.end());
    std::sort(plugins.begin(), plugins.end());

    std::set_difference(
        plugins.begin(), plugins.end(), pluginFiles.begin(), pluginFiles.end(), std::back_inserter(removedPlugins));
    std::set_difference(
        pluginFiles.begin(), pluginFiles.end(), plugins.begin(), plugins.end(), std::back_inserter(addedPlugins));

    // Unregister plugin files that were removed
    for (const auto& plugin : removedPlugins)
    {
        UnregisterPlugin(plugin);
    }

    // Register plugin files that were added
    for (const auto& plugin : addedPlugins)
    {
        RegisterPlugin(plugin);
    }

    // Turn on hot reload if not already enabled
    if (!_hotReloadingInitialised && Config::Get().plugin.enableHotReloading && Network::GetMode() == Network::Mode::none)
    {
        SetupHotReloading();
    }
}

std::vector<std::string> ScriptEngine::GetPluginFiles() const
{
    // Scan for .js files in plugin directory
    std::vector<std::string> pluginFiles;
    auto base = _env.GetDirectoryPath(DirBase::user, DirId::plugins);
    if (Path::DirectoryExists(base))
    {
        auto pattern = Path::Combine(base, u8"*.js");
        auto scanner = Path::scanDirectory(pattern, true);
        while (scanner->next())
        {
            auto path = std::string(scanner->getPath());
            if (ShouldLoadScript(path))
            {
                pluginFiles.push_back(path);
            }
        }
    }
    return pluginFiles;
}

bool ScriptEngine::ShouldLoadScript(std::string_view path)
{
    // A lot of JavaScript is often found in a node_modules directory tree and is most likely unwanted, so ignore it
    return path.find("/node_modules/") == std::string_view::npos && path.find("\\node_modules\\") == std::string_view::npos;
}

void ScriptEngine::UnregisterPlugin(std::string_view path)
{
    try
    {
        auto pluginIt = std::find_if(_plugins.begin(), _plugins.end(), [path](const std::shared_ptr<Plugin>& plugin) {
            return plugin->GetPath() == path;
        });
        auto& plugin = *pluginIt;

        StopPlugin(plugin, true);
        UnloadPlugin(plugin);
        LogPluginInfo(plugin, "Unregistered");

        _plugins.erase(pluginIt);
    }
    catch (const std::exception& e)
    {
        _console.WriteLineError(e.what());
    }
}

void ScriptEngine::RegisterPlugin(std::string_view path)
{
    try
    {
        auto plugin = std::make_shared<Plugin>(path);

        // We must load the plugin to get the metadata for it
        ScriptExecutionInfo::PluginScope scope(_execInfo, plugin, false);
        plugin->Load();

        // Unload the plugin now, metadata is kept
        plugin->Unload();

        LogPluginInfo(plugin, "Registered");
        _plugins.push_back(std::move(plugin));
    }
    catch (const std::exception& e)
    {
        _console.WriteLineError(e.what());
    }
}

void ScriptEngine::StartIntransientPlugins()
{
    LoadSharedStorage();

    for (auto& plugin : _plugins)
    {
        if (!plugin->HasStarted() && !plugin->IsTransient())
        {
            LoadPlugin(plugin);
            StartPlugin(plugin);
        }
    }

    _intransientPluginsStarted = true;
}

void ScriptEngine::StopUnloadRegisterAllPlugins()
{
    std::vector<std::string> pluginPaths;
    for (auto& plugin : _plugins)
    {
        pluginPaths.emplace_back(plugin->GetPath());
        StopPlugin(plugin);
    }
    for (auto& plugin : _plugins)
    {
        UnloadPlugin(plugin);
    }
    for (auto& pluginPath : pluginPaths)
    {
        UnregisterPlugin(pluginPath);
    }
}

void ScriptEngine::LoadTransientPlugins()
{
    if (!_initialised)
    {
        Initialise();
        RefreshPlugins();
    }
    _transientPluginsEnabled = true;
}

void ScriptEngine::LoadPlugin(const std::string& path)
{
    auto plugin = std::make_shared<Plugin>(path);
    LoadPlugin(plugin);
}

void ScriptEngine::LoadPlugin(std::shared_ptr<Plugin>& plugin)
{
    try
    {
        if (!plugin->IsLoaded())
        {
            const auto& metadata = plugin->GetMetadata();
            if (metadata.MinApiVersion <= kPluginApiVersion)
            {
                ScriptExecutionInfo::PluginScope scope(_execInfo, plugin, false);
                plugin->Load();
                LogPluginInfo(plugin, "Loaded");
            }
            else
            {
                LogPluginInfo(plugin, "Requires newer API version: v" + std::to_string(metadata.MinApiVersion));
            }
        }
    }
    catch (const std::exception& e)
    {
        _console.WriteLineError(e.what());
    }
}

void ScriptEngine::UnloadPlugin(std::shared_ptr<Plugin>& plugin)
{
    if (plugin->IsLoaded())
    {
        plugin->Unload();
        LogPluginInfo(plugin, "Unloaded");
        // A GC run is required to clean up all JS objects before the game global context is cleaned up on shut down.
        JS_RunGC(_runtime);
    }
}

void ScriptEngine::StartPlugin(std::shared_ptr<Plugin> plugin)
{
    if (!plugin->HasStarted() && ShouldStartPlugin(plugin))
    {
        ScriptExecutionInfo::PluginScope scope(_execInfo, plugin, false);
        try
        {
            LogPluginInfo(plugin, "Started");
            plugin->Start();
        }
        catch (const std::exception& e)
        {
            _console.WriteLineError(e.what());
        }
    }
}

void ScriptEngine::StopPlugin(std::shared_ptr<Plugin> plugin, bool unregistering)
{
    // This is hacky but on the title screen the plugin can register things without having
    // been started. Therefore when unregistering we must make sure to clean those things up
    if (plugin->HasStarted() || unregistering)
    {
        plugin->StopBegin();

        for (const auto& callback : _pluginStoppedSubscriptions)
        {
            callback(plugin);
        }
        RemoveCustomGameActions(plugin);
        RemoveIntervals(plugin);
        RemoveSockets(plugin);
        _hookEngine.UnsubscribeAll(plugin);

        plugin->StopEnd();
        if (!unregistering)
            LogPluginInfo(plugin, "Stopped");
    }
}

void ScriptEngine::ReloadPlugin(std::shared_ptr<Plugin> plugin)
{
    StopPlugin(plugin);
    {
        ScriptExecutionInfo::PluginScope scope(_execInfo, plugin, false);
        plugin->Load();
        LogPluginInfo(plugin, "Reloaded");
    }
    StartPlugin(plugin);
}

void ScriptEngine::SetupHotReloading()
{
    try
    {
        auto base = _env.GetDirectoryPath(DirBase::user, DirId::plugins);
        if (Path::DirectoryExists(base))
        {
            _pluginFileWatcher = std::make_unique<FileWatcher>(base);
            _pluginFileWatcher->OnFileChanged = [this](u8string_view path) {
                std::lock_guard guard(_changedPluginFilesMutex);
                _changedPluginFiles.emplace(path);
            };
            _hotReloadingInitialised = true;
        }
    }
    catch (const std::exception& e)
    {
        Console::Error::WriteLine("Unable to enable hot reloading of plugins: %s", e.what());
    }
}

void ScriptEngine::DoAutoReloadPluginCheck()
{
    if (_hotReloadingInitialised)
    {
        auto tick = Platform::GetTicks();
        if (tick - _lastHotReloadCheckTick > 1000)
        {
            AutoReloadPlugins();
            _lastHotReloadCheckTick = tick;
        }
    }
}

void ScriptEngine::AutoReloadPlugins()
{
    if (!_changedPluginFiles.empty())
    {
        std::lock_guard guard(_changedPluginFilesMutex);
        for (const auto& path : _changedPluginFiles)
        {
            auto findResult = std::find_if(_plugins.begin(), _plugins.end(), [&path](const std::shared_ptr<Plugin>& plugin) {
                return Path::Equals(path, plugin->GetPath());
            });
            if (findResult != _plugins.end())
            {
                auto& plugin = *findResult;
                try
                {
                    ReloadPlugin(plugin);
                }
                catch (const std::exception& e)
                {
                    _console.WriteLineError(e.what());
                }
            }
        }
        _changedPluginFiles.clear();
    }
}

void ScriptEngine::UnloadTransientPlugins()
{
    // Stop them all first
    for (auto& plugin : _plugins)
    {
        if (plugin->IsTransient())
        {
            StopPlugin(plugin);
        }
    }

    // Now unload them
    for (auto& plugin : _plugins)
    {
        if (plugin->IsTransient())
        {
            UnloadPlugin(plugin);
        }
    }

    _transientPluginsEnabled = false;
    _transientPluginsStarted = false;
}

void ScriptEngine::StartTransientPlugins()
{
    LoadSharedStorage();

    // Load transient plugins
    for (auto& plugin : _plugins)
    {
        if (plugin->IsTransient() && !plugin->IsLoaded() && ShouldStartPlugin(plugin))
        {
            LoadPlugin(plugin);
        }
    }

    // Start transient plugins
    for (auto& plugin : _plugins)
    {
        if (plugin->IsTransient() && plugin->IsLoaded() && !plugin->HasStarted())
        {
            StartPlugin(plugin);
        }
    }

    _transientPluginsStarted = true;
}

bool ScriptEngine::ShouldStartPlugin(const std::shared_ptr<Plugin>& plugin)
{
    auto networkMode = Network::GetMode();
    if (networkMode == Network::Mode::client)
    {
        // Only client plugins and plugins downloaded from server should be started
        const auto& metadata = plugin->GetMetadata();
        if (metadata.Type == PluginType::remote && plugin->HasPath())
        {
            LogPluginInfo(plugin, "Remote plugin not started");
            return false;
        }
    }
    return true;
}

void ScriptEngine::Tick()
{
    if (!_initialised)
    {
        return;
    }

    PROFILED_FUNCTION();

    JSContext* jobCtx;
    while (true)
    {
        // TODO: this is a bit of a hack, perhaps the PluginScope class should be replaced by a better way of tracking context
        // Lookup the plugin from the context with a slow linear search
        JSContext* ctx = JS_GetPendingJobContext(_runtime);
        std::shared_ptr<Plugin> plugin;
        if (ctx != nullptr)
        {
            for (const auto& p : _plugins)
            {
                if (p->GetContext() == ctx)
                {
                    plugin = p;
                    break;
                }
            }
        }
        ScriptExecutionInfo::PluginScope scope(_execInfo, plugin, false);

        if (JS_ExecutePendingJob(_runtime, &jobCtx) == 0)
            break;
    }

    CheckAndStartPlugins();
    UpdateIntervals();
    UpdateSockets();
    ProcessREPL();
    DoAutoReloadPluginCheck();
    TickScriptedSession(ScriptedSessionTickKind::scripting);
}

void ScriptEngine::CheckAndStartPlugins()
{
    auto startIntransient = !_intransientPluginsStarted;
    auto startTransient = !_transientPluginsStarted && _transientPluginsEnabled;

    if (startIntransient || startTransient)
    {
        RefreshPlugins();
    }
    if (startIntransient)
    {
        StartIntransientPlugins();
    }
    if (startTransient)
    {
        StartTransientPlugins();
    }
}

void ScriptEngine::ProcessREPL()
{
    while (!_evalQueue.empty())
    {
        auto item = std::move(_evalQueue.front());
        _evalQueue.pop();
        auto promise = std::move(std::get<0>(item));
        auto command = std::move(std::get<1>(item));

        JSValue res = JS_Eval(_replContext, command.c_str(), command.length(), "<repl>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(res))
        {
            JSValue exceptionVal = JS_GetException(_replContext);
            _console.WriteLineError(Stringify(_replContext, exceptionVal));
            JS_FreeValue(_replContext, exceptionVal);
        }
        else if (!JS_IsUndefined(res))
        {
            _console.WriteLine(Stringify(_replContext, res));
        }
        JS_FreeValue(_replContext, res);

        // Signal the promise so caller can continue
        promise.set_value();
    }
}

void ScriptEngine::TickScriptedSession(ScriptedSessionTickKind tickKind)
{
    if (_scriptedSessionContext == nullptr)
    {
        return;
    }

    if (_scriptedSessionCurrentYieldKind != tickKind)
    {
        return;
    }

    // Compare to 1, not 0, so that 'SimulationTicks(1)' resumes on the
    // next tick, which is a more natural way to read it
    if (_scriptedSessionYieldCounter > 1)
    {
        _scriptedSessionYieldCounter--;
        return;
    }

    JSValue ret = JS_Call(_scriptedSessionNext.context, _scriptedSessionNext.callback, _scriptedSessionGenerator, 0, nullptr);
    if (JS_IsException(ret))
    {
        JSValue exceptionVal = JS_GetException(_scriptedSessionContext);
        std::string details = Stringify(_scriptedSessionContext, exceptionVal);
        JS_FreeValue(_scriptedSessionContext, exceptionVal);
        LOG_ERROR("Session script threw an exception: %s", details.c_str());
        CleanupScriptedSession();
        return;
    }

    bool isDone = Scripting::AsOrDefault(_scriptedSessionContext, ret, "done", false);
    JSValue value = JS_GetPropertyStr(_scriptedSessionContext, ret, "value");
    JS_FreeValue(_scriptedSessionContext, ret);

    if (isDone)
    {
        JS_FreeValue(_scriptedSessionContext, value);
        CleanupScriptedSession();
        return;
    }

    // If the value is 'undefined', resume on the next scripting tick
    if (JS_IsUndefined(value))
    {
        _scriptedSessionCurrentYieldKind = ScriptedSessionTickKind::scripting;
        _scriptedSessionYieldCounter = 0;
        return;
    }

    if (!JS_IsObject(value))
    {
        LOG_ERROR("Session script yielded a non-object value");
        JS_FreeValue(_scriptedSessionContext, value);
        CleanupScriptedSession();
        return;
    }

    std::string kind = AsOrDefault(_scriptedSessionContext, value, "kind", "");
    uint32_t count = AsOrDefault(_scriptedSessionContext, value, "count", 0u);
    JS_FreeValue(_scriptedSessionContext, value);

    auto delayKind = kScriptedSessionYieldKindNames.TryGet(kind);
    if (!delayKind.has_value())
    {
        LOG_ERROR("Session script yielded an unrecognised delay of kind %s", kind.c_str());
        CleanupScriptedSession();
        return;
    }

    _scriptedSessionCurrentYieldKind = delayKind.value();
    _scriptedSessionYieldCounter = count;
}

std::future<void> ScriptEngine::Eval(const std::string& s)
{
    std::promise<void> barrier;
    auto future = barrier.get_future();
    _evalQueue.emplace(std::move(barrier), s);
    return future;
}

void ScriptEngine::ExecutePluginCall(
    const std::shared_ptr<Plugin>& plugin, const JSValue func, const std::vector<JSValue>& args, bool isGameStateMutable,
    bool keepArgsAlive)
{
    ExecutePluginCall(plugin, func, JS_UNDEFINED, args, isGameStateMutable, keepArgsAlive);
}

JSValue ScriptEngine::ExecutePluginCall(
    const std::shared_ptr<Plugin>& plugin, const JSValue func, const JSValue thisValue, const std::vector<JSValue>& args,
    bool isGameStateMutable, bool keepArgsAlive, bool keepRetValueAlive)
{
    JSValue ret = JS_UNDEFINED;

    // Note: the plugin pointer is null when called from the repl, so we assume the repl JSContext in that case.
    JSContext* ctx = plugin ? plugin->GetContext() : _replContext;
    if (JS_IsFunction(ctx, func) && (!plugin || plugin->HasStarted()))
    {
        ScriptExecutionInfo::PluginScope scope(_execInfo, plugin, isGameStateMutable);

        // The call can free itself (by closing windows/clearing timers etc.) so we need to dup the values to keep them alive
        JS_DupValue(ctx, thisValue);
        JS_DupValue(ctx, func);
        ret = JS_Call(ctx, func, thisValue, static_cast<int>(args.size()), const_cast<JSValue*>(args.data()));
        JS_FreeValue(ctx, thisValue);
        JS_FreeValue(ctx, func);

        if (JS_IsException(ret))
        {
            JSValue exceptionVal = JS_GetException(ctx);
            _console.WriteLineError(Stringify(ctx, exceptionVal));
            JS_FreeValue(ctx, exceptionVal);
        }
        if (!keepRetValueAlive)
        {
            JS_FreeValue(ctx, ret);
            ret = JS_UNDEFINED;
        }
    }
    [[likely]] if (!keepArgsAlive)
    {
        for (const JSValue& arg : args)
        {
            JS_FreeValue(ctx, arg);
        }
    }
    return ret;
}

void ScriptEngine::LogPluginInfo(std::string_view message)
{
    auto plugin = _execInfo.GetCurrentPlugin();
    LogPluginInfo(plugin, message);
}

void ScriptEngine::LogPluginInfo(const std::shared_ptr<Plugin>& plugin, std::string_view message)
{
    if (plugin == nullptr)
    {
        _console.WriteLine(message);
    }
    else
    {
        const auto& pluginName = plugin->GetMetadata().Name;
        _console.WriteLine("[" + pluginName + "] " + std::string(message));
    }
}

void ScriptEngine::AddNetworkPlugin(std::string_view code)
{
    auto plugin = std::make_shared<Plugin>(std::string());
    plugin->SetCode(code);
    _plugins.push_back(plugin);
}

void ScriptEngine::RemoveNetworkPlugins()
{
    auto it = _plugins.begin();
    while (it != _plugins.end())
    {
        auto plugin = (*it);
        if (!plugin->HasPath())
        {
            StopPlugin(plugin);
            UnloadPlugin(plugin);
            LogPluginInfo(plugin, "Unregistered network plugin");

            it = _plugins.erase(it);
        }
        else
        {
            it++;
        }
    }
}

GameActions::Result ScriptEngine::QueryOrExecuteCustomGameAction(const GameActions::CustomAction& customAction, bool isExecute)
{
    JSContext* ctx = _replContext;
    std::string actionz = customAction.GetId();
    auto kvp = _customActions.find(actionz);
    if (kvp != _customActions.end())
    {
        const auto& customActionInfo = kvp->second;

        // Deserialise the JSON args
        const std::string& argsz = customAction.GetJson();

        auto jsArgs = JS_ParseJSON(ctx, argsz.c_str(), argsz.size(), customActionInfo.Name.c_str());
        if (JS_IsException(jsArgs))
        {
            auto res = GameActions::Result();
            res.error = GameActions::Status::invalidParameters;
            res.errorTitle = "Invalid JSON";
            return res;
        }

        std::vector<JSValue> pluginCallArgs;
        if (customActionInfo.Owner->GetTargetAPIVersion() <= kApiVersionCustomActionArgs)
        {
            pluginCallArgs = { jsArgs };
        }
        else
        {
            JSValue obj = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, obj, "action", JSFromStdString(ctx, actionz));
            JS_SetPropertyStr(ctx, obj, "args", jsArgs);
            JS_SetPropertyStr(ctx, obj, "player", JS_NewInt32(ctx, customAction.GetPlayer()));
            JS_SetPropertyStr(ctx, obj, "type", JS_NewInt32(ctx, EnumValue(customAction.GetType())));

            auto flags = customAction.GetActionFlags();
            JS_SetPropertyStr(ctx, obj, "isClientOnly", JS_NewBool(ctx, (flags & GameActions::Flags::ClientOnly) != 0));
            pluginCallArgs = { obj };
        }

        // Ready to call plugin handler
        JSValue jsResult;
        if (!isExecute)
        {
            jsResult = ExecutePluginCall(
                customActionInfo.Owner, customActionInfo.Query.callback, JS_UNDEFINED, pluginCallArgs, false, false, true);
        }
        else
        {
            jsResult = ExecutePluginCall(
                customActionInfo.Owner, customActionInfo.Execute.callback, JS_UNDEFINED, pluginCallArgs, true, false, true);
        }

        GameActions::Result res = JSToGameActionResult(ctx, jsResult);
        JS_FreeValue(ctx, jsResult);
        return res;
    }

    auto res = GameActions::Result();
    res.error = GameActions::Status::unknown;
    res.errorTitle = "Unknown custom action";
    res.errorMessage = customAction.GetPluginName() + ": " + actionz;
    return res;
}

GameActions::Result ScriptEngine::JSToGameActionResult(JSContext* ctx, JSValue d)
{
    auto result = GameActions::Result();
    if (JS_IsObject(d))
    {
        result.error = static_cast<GameActions::Status>(AsOrDefault(ctx, d, "error", int32_t()));
        result.errorTitle = AsOrDefault(ctx, d, "errorTitle", "");
        result.errorMessage = AsOrDefault(ctx, d, "errorMessage", "");
        result.cost = AsOrDefault(ctx, d, "cost", int64_t());
        auto expenditureType = AsOrDefault(ctx, d, "expenditureType", "");
        if (!expenditureType.empty())
        {
            auto expenditure = StringToExpenditureType(expenditureType);
            if (expenditure != ExpenditureType::count)
            {
                result.expenditure = expenditure;
            }
        }
    }
    else
    {
        result.error = GameActions::Status::unknown;
        result.errorTitle = "Unknown";
        result.errorMessage = "Unknown";
    }
    return result;
}

constexpr static const char* ExpenditureTypes[] = {
    "ride_construction",
    "ride_runningcosts",
    "land_purchase",
    "landscaping",
    "park_entrance_tickets",
    "park_ride_tickets",
    "shop_sales",
    "shop_stock",
    "food_drink_sales",
    "food_drink_stock",
    "wages",
    "marketing",
    "research",
    "interest",
};

std::string_view ScriptEngine::ExpenditureTypeToString(ExpenditureType expenditureType)
{
    auto index = static_cast<size_t>(expenditureType);
    if (index < std::size(ExpenditureTypes))
    {
        return ExpenditureTypes[index];
    }
    return {};
}

ExpenditureType ScriptEngine::StringToExpenditureType(std::string_view expenditureType)
{
    auto it = std::find(std::begin(ExpenditureTypes), std::end(ExpenditureTypes), expenditureType);
    if (it != std::end(ExpenditureTypes))
    {
        return static_cast<ExpenditureType>(std::distance(std::begin(ExpenditureTypes), it));
    }
    return ExpenditureType::count;
}

JSValue ScriptEngine::GameActionResultToJS(
    JSContext* ctx, const GameActions::GameAction& action, const GameActions::Result& result)
{
    JSValue obj = JS_NewObject(ctx);

    JS_SetPropertyStr(
        ctx, obj, "error", JS_NewInt32(ctx, static_cast<std::underlying_type_t<GameActions::Status>>(result.error)));
    if (result.error != GameActions::Status::ok)
    {
        JS_SetPropertyStr(ctx, obj, "errorTitle", JSFromStdString(ctx, result.getErrorTitle()));
        JS_SetPropertyStr(ctx, obj, "errorMessage", JSFromStdString(ctx, result.getErrorMessage()));
    }

    if (result.cost != kMoney64Undefined)
    {
        JS_SetPropertyStr(ctx, obj, "cost", JS_NewInt64(ctx, result.cost));
    }
    if (!result.position.isNull())
    {
        JS_SetPropertyStr(ctx, obj, "position", ToJSValue(ctx, result.position));
    }
    if (result.expenditure != ExpenditureType::count)
    {
        JS_SetPropertyStr(ctx, obj, "expenditureType", JSFromStdString(ctx, ExpenditureTypeToString(result.expenditure)));
    }

    if (result.error == GameActions::Status::ok)
    {
        // RideCreateAction only
        if (action.GetType() == GameCommand::createRide)
        {
            const auto rideIndex = result.getData<RideId>();
            JS_SetPropertyStr(ctx, obj, "ride", JS_NewInt32(ctx, rideIndex.ToUnderlying()));
        }
        // StaffHireNewAction only
        else if (action.GetType() == GameCommand::hireNewStaffMember)
        {
            const auto actionResult = result.getData<GameActions::StaffHireNewActionResult>();
            if (!actionResult.StaffEntityId.IsNull())
            {
                JS_SetPropertyStr(ctx, obj, "peep", JS_NewInt32(ctx, actionResult.StaffEntityId.ToUnderlying()));
            }
        }
        // BannerPlaceAction, LargeSceneryPlaceAction, WallPlaceAction
        auto bannerId = BannerIndex::GetNull();
        switch (action.GetType())
        {
            case GameCommand::placeBanner:
                bannerId = result.getData<GameActions::BannerPlaceActionResult>().bannerId;
                break;
            case GameCommand::placeLargeScenery:
                bannerId = result.getData<GameActions::LargeSceneryPlaceActionResult>().bannerId;
                break;
            case GameCommand::placeWall:
                bannerId = result.getData<GameActions::WallPlaceActionResult>().BannerId;
                break;
            default:
                break;
        }
        if (!bannerId.IsNull())
        {
            JS_SetPropertyStr(ctx, obj, "bannerIndex", JS_NewInt32(ctx, bannerId.ToUnderlying()));
        }
    }

    return obj;
}

bool ScriptEngine::RegisterCustomAction(
    const std::shared_ptr<Plugin>& plugin, std::string_view action, const JSCallback& query, const JSCallback& execute)
{
    std::string actionz = std::string(action);
    if (_customActions.find(actionz) != _customActions.end())
    {
        return false;
    }

    CustomActionInfo customAction;
    customAction.Owner = plugin;
    customAction.Name = std::move(actionz);
    customAction.Query = query;
    customAction.Execute = execute;
    _customActions[customAction.Name] = std::move(customAction);
    return true;
}

void ScriptEngine::RemoveCustomGameActions(const std::shared_ptr<Plugin>& plugin)
{
    for (auto it = _customActions.begin(); it != _customActions.end();)
    {
        if (it->second.Owner == plugin)
        {
            it = _customActions.erase(it);
        }
        else
        {
            it++;
        }
    }
}

class JSToGameActionParameterVisitor : public GameActions::GameActionParameterVisitor
{
private:
    JSValue _jsValue;
    JSContext* _ctx;
    bool _error = false;

public:
    JSToGameActionParameterVisitor(JSContext* ctx, JSValue jsValue)
        : _jsValue(jsValue)
        , _ctx(ctx)
    {
    }

    void Visit(std::string_view name, bool& param) override
    {
        auto val = JSToOptionalBool(_ctx, _jsValue, std::string(name).c_str());
        if (val.has_value())
            param = val.value();
        else
            _error = true;
    }

    void Visit(std::string_view name, int32_t& param) override
    {
        auto val = JSToOptionalInt(_ctx, _jsValue, std::string(name).c_str());
        if (val.has_value())
            param = val.value();
        else
            _error = true;
    }

    void Visit(std::string_view name, std::string& param) override
    {
        auto val = JSToOptionalStdString(_ctx, _jsValue, std::string(name).c_str());
        if (val.has_value())
            param = val.value();
        else
            _error = true;
    }

    bool GetErrorFlag() const
    {
        return _error;
    }
};

class JSFromGameActionParameterVisitor : public GameActions::GameActionParameterVisitor
{
private:
    JSValue _jsObject;
    JSContext* _ctx;

public:
    JSFromGameActionParameterVisitor(JSContext* ctx, JSValue jsObject)
        : _jsObject(jsObject)
        , _ctx(ctx)
    {
    }

    void Visit(std::string_view name, bool& param) override
    {
        std::string szName(name);
        JS_SetPropertyStr(_ctx, _jsObject, szName.c_str(), JS_NewBool(_ctx, param));
    }

    void Visit(std::string_view name, int32_t& param) override
    {
        std::string szName(name);
        JS_SetPropertyStr(_ctx, _jsObject, szName.c_str(), JS_NewInt32(_ctx, param));
    }

    void Visit(std::string_view name, std::string& param) override
    {
        std::string szName(name);
        JS_SetPropertyStr(_ctx, _jsObject, szName.c_str(), JSFromStdString(_ctx, param));
    }
};

// clang-format off
const static EnumMap<GameCommand> ActionNameToType = {
    { "balloonpress", GameCommand::balloonPress },
    { "bannerplace", GameCommand::placeBanner },
    { "bannerremove", GameCommand::removeBanner },
    { "bannersetcolour", GameCommand::setBannerColour },
    { "bannersetname", GameCommand::setBannerName },
    { "bannersetstyle", GameCommand::setBannerStyle },
    { "clearscenery", GameCommand::clearScenery },
    { "footpathplace", GameCommand::placePath },
    { "footpathlayoutplace", GameCommand::placePathLayout },
    { "footpathremove", GameCommand::removePath },
    { "footpathadditionplace", GameCommand::placeFootpathAddition },
    { "footpathadditionremove", GameCommand::removeFootpathAddition },
    { "gamesetspeed", GameCommand::setGameSpeed },
    { "guestsetflags", GameCommand::guestSetFlags },
    { "guestsetname", GameCommand::setGuestName },
    { "landbuyrights", GameCommand::buyLandRights },
    { "landlower", GameCommand::lowerLand },
    { "landraise", GameCommand::raiseLand },
    { "landsetheight", GameCommand::setLandHeight },
    { "landsetrights", GameCommand::setLandOwnership },
    { "landsmooth", GameCommand::editLandSmooth },
    { "largesceneryplace", GameCommand::placeLargeScenery },
    { "largesceneryremove", GameCommand::removeLargeScenery },
    { "largescenerysetcolour", GameCommand::setLargeSceneryColour },
    { "loadorquit", GameCommand::loadOrQuit },
    { "mapchangesize", GameCommand::changeMapSize },
    { "mazeplacetrack", GameCommand::placeMazeDesign },
    { "mazesettrack", GameCommand::setMazeTrack },
    { "networkmodifygroup", GameCommand::modifyGroups },
    { "parkentranceplace", GameCommand::placeParkEntrance },
    { "parkentranceremove", GameCommand::removeParkEntrance },
    { "parkmarketing", GameCommand::startMarketingCampaign },
    { "parksetdate", GameCommand::setDate },
    { "parksetentrancefee", GameCommand::setParkEntranceFee },
    { "parksetloan", GameCommand::setCurrentLoan },
    { "parksetname", GameCommand::setParkName },
    { "parksetparameter", GameCommand::setParkOpen },
    { "parksetresearchfunding", GameCommand::setResearchFunding },
    { "pausetoggle", GameCommand::togglePause },
    { "peeppickup", GameCommand::pickupGuest },
    { "peepspawnplace", GameCommand::placePeepSpawn },
    { "playerkick", GameCommand::kickPlayer },
    { "playersetgroup", GameCommand::setPlayerGroup },
    { "ridecreate", GameCommand::createRide },
    { "ridedemolish", GameCommand::demolishRide },
    { "rideentranceexitplace", GameCommand::placeRideEntranceOrExit },
    { "rideentranceexitremove", GameCommand::removeRideEntranceOrExit },
    { "ridefreezerating", GameCommand::freezeRideRating },
    { "ridesetappearance", GameCommand::setRideAppearance },
    { "ridesetcolourscheme", GameCommand::setColourScheme },
    { "ridesetname", GameCommand::setRideName },
    { "ridesetprice", GameCommand::setRidePrice },
    { "ridesetsetting", GameCommand::setRideSetting },
    { "ridesetstatus", GameCommand::setRideStatus },
    { "ridesetvehicle", GameCommand::setRideVehicles },
    { "ridesetvisibility", GameCommand::setRideVisibility },
    { "scenariosetsetting", GameCommand::editScenarioOptions },
    { "cheatset", GameCommand::cheat },
    { "scenerysetrestricted", GameCommand::setRestrictedScenery },
    { "signsetname", GameCommand::setSignName },
    { "signsetstyle", GameCommand::setSignStyle },
    { "smallsceneryplace", GameCommand::placeScenery },
    { "smallsceneryremove", GameCommand::removeScenery },
    { "smallscenerysetcolour", GameCommand::setSceneryColour},
    { "stafffire", GameCommand::fireStaffMember },
    { "staffhire", GameCommand::hireNewStaffMember },
    { "staffsetcolour", GameCommand::setStaffColour },
    { "staffsetcostume", GameCommand::setStaffCostume },
    { "staffsetname", GameCommand::setStaffName },
    { "staffsetorders", GameCommand::setStaffOrders },
    { "staffsetpatrolarea", GameCommand::setStaffPatrol },
    { "surfacesetstyle", GameCommand::changeSurfaceStyle },
    { "tilemodify", GameCommand::modifyTile },
    { "trackdesign", GameCommand::placeTrackDesign },
    { "trackplace", GameCommand::placeTrack },
    { "trackremove", GameCommand::removeTrack },
    { "tracksetbrakespeed", GameCommand::setBrakesSpeed },
    { "wallplace", GameCommand::placeWall },
    { "wallremove", GameCommand::removeWall },
    { "wallsetcolour", GameCommand::setWallColour },
    { "waterlower", GameCommand::lowerWater },
    { "waterraise", GameCommand::raiseWater },
    { "watersetheight", GameCommand::setWaterHeight }
};
// clang-format on

std::string Scripting::getActionName(GameCommand commandId)
{
    auto it = ActionNameToType.find(commandId);
    if (it != ActionNameToType.end())
    {
        return std::string{ it->first };
    }
    return {};
}

static std::unique_ptr<GameActions::GameAction> CreateGameActionFromActionId(const std::string& name)
{
    auto result = ActionNameToType.find(name);
    if (result != ActionNameToType.end())
    {
        return GameActions::Create(result->second);
    }
    return nullptr;
}

void ScriptEngine::RunGameActionHooks(const GameActions::GameAction& action, GameActions::Result& result, bool isExecute)
{
    auto hookType = isExecute ? HookType::actionExecute : HookType::actionQuery;
    if (_hookEngine.HasSubscriptions(hookType))
    {
        JSContext* ctx = _replContext;
        JSValue obj = JS_NewObject(ctx);

        auto actionId = action.GetType();
        if (action.GetType() == GameCommand::custom)
        {
            auto customAction = static_cast<const GameActions::CustomAction&>(action);
            JS_SetPropertyStr(ctx, obj, "action", JSFromStdString(ctx, customAction.GetId()));

            JSValue jsArgs = JS_ParseJSON(
                ctx, customAction.GetJson().c_str(), customAction.GetJson().length(), customAction.GetName());
            if (!JS_IsException(jsArgs))
            {
                JS_SetPropertyStr(ctx, obj, "args", jsArgs);
            }
            else
            {
                JS_SetPropertyStr(ctx, obj, "args", JS_NewObject(ctx));
            }
        }
        else
        {
            auto actionName = getActionName(actionId);
            if (!actionName.empty())
            {
                JS_SetPropertyStr(ctx, obj, "action", JSFromStdString(ctx, actionName));
            }

            JSValue args = JS_NewObject(ctx);
            JSFromGameActionParameterVisitor visitor(ctx, args);
            const_cast<GameActions::GameAction&>(action).AcceptParameters(visitor);
            const_cast<GameActions::GameAction&>(action).AcceptFlags(visitor);
            JS_SetPropertyStr(ctx, obj, "args", args);
        }

        JS_SetPropertyStr(ctx, obj, "player", JS_NewInt32(ctx, action.GetPlayer()));
        JS_SetPropertyStr(ctx, obj, "type", JS_NewInt32(ctx, EnumValue(actionId)));

        auto flags = action.GetActionFlags();
        JS_SetPropertyStr(ctx, obj, "isClientOnly", JS_NewBool(ctx, (flags & GameActions::Flags::ClientOnly) != 0));

        JS_SetPropertyStr(ctx, obj, "result", GameActionResultToJS(ctx, action, result));

        _hookEngine.Call(hookType, obj, false, true);

        if (!isExecute)
        {
            JSValue jsResult = JS_GetPropertyStr(ctx, obj, "result");
            if (JS_IsObject(jsResult))
            {
                int32_t error = AsOrDefault(ctx, jsResult, "error", int32_t());
                if (error != 0)
                {
                    result.error = static_cast<GameActions::Status>(error);
                    result.errorTitle = AsOrDefault(ctx, jsResult, "errorTitle", "");
                    result.errorMessage = AsOrDefault(ctx, jsResult, "errorMessage", "");
                }
            }
            JS_FreeValue(ctx, jsResult);
        }
        JS_FreeValue(ctx, obj);
    }
}

std::pair<std::unique_ptr<GameActions::GameAction>, bool> ScriptEngine::CreateGameAction(
    JSContext* ctx, const std::string& actionid, JSValue args, const std::string& pluginName)
{
    auto action = CreateGameActionFromActionId(actionid);
    if (action != nullptr)
    {
        JSToGameActionParameterVisitor visitor(ctx, args);
        action->AcceptParameters(visitor);

        JSValue flags = JS_GetPropertyStr(ctx, args, "flags");
        if (JS_IsNumber(flags))
        {
            action->AcceptFlags(visitor);
        }
        JS_FreeValue(ctx, flags);
        return { std::move(action), visitor.GetErrorFlag() };
    }

    // Serialise args to json so that it can be sent
    std::string json;
    if (JS_IsObject(args))
    {
        JSValue jsonVal = JS_JSONStringify(ctx, args, JS_UNDEFINED, JS_UNDEFINED);
        if (JS_IsString(jsonVal))
        {
            json = JSToStdString(ctx, jsonVal);
        }
        JS_FreeValue(ctx, jsonVal);
    }
    if (json.empty())
    {
        JSValue emptyObj = JS_NewObject(ctx);
        JSValue jsonVal = JS_JSONStringify(ctx, emptyObj, JS_UNDEFINED, JS_UNDEFINED);
        json = JSToStdString(ctx, jsonVal);
        JS_FreeValue(ctx, emptyObj);
        JS_FreeValue(ctx, jsonVal);
    }
    auto customAction = std::make_unique<GameActions::CustomAction>(actionid, json, pluginName);

    if (customAction->GetPlayer() == -1 && Network::GetMode() != Network::Mode::none)
    {
        customAction->SetPlayer(Network::GetCurrentPlayerId());
    }
    return { std::move(customAction), false };
}

void ScriptEngine::InitSharedStorage()
{
    if (_replContext)
    {
        JS_FreeValue(_replContext, _sharedStorage);
        _sharedStorage = JS_NewObject(_replContext);
    }
}

void ScriptEngine::LoadSharedStorage()
{
    InitSharedStorage();

    auto path = _env.GetFilePath(PathId::pluginStore);
    try
    {
        if (File::Exists(path))
        {
            auto data = File::ReadAllBytes(path);
            // quickjs wants a null terminator not counted in the buf_len
            data.push_back(0);
            JSValue result = JS_ParseJSON(
                _replContext, reinterpret_cast<const char*>(data.data()), data.size() - 1, path.c_str());
            if (JS_IsObject(result))
            {
                JS_FreeValue(_replContext, _sharedStorage);
                _sharedStorage = result;
            }
            else
            {
                Console::Error::WriteLine("Unable to load plugin shared storage");
            }
        }
    }
    catch (const std::exception&)
    {
        Console::Error::WriteLine("Unable to read '%s'", path.c_str());
    }
}

void ScriptEngine::SaveSharedStorage()
{
    auto path = _env.GetFilePath(PathId::pluginStore);
    try
    {
        JSValue jsonVal = JS_JSONStringify(_replContext, _sharedStorage, JS_UNDEFINED, JS_UNDEFINED);
        if (JS_IsString(jsonVal))
        {
            // inefficient to copy the whole string out first, but we have to do this to avoid breaking the exception flow
            std::string json = JSToStdString(_replContext, jsonVal);
            JS_FreeValue(_replContext, jsonVal);
            File::WriteAllBytes(path, json.c_str(), json.size());
            return;
        }
        JS_FreeValue(_replContext, jsonVal);
        Console::Error::WriteLine("Unable to stringify shared storage JSON");
    }
    catch (const std::exception&)
    {
        Console::Error::WriteLine("Unable to write to '%s'", path.c_str());
    }
}

void ScriptEngine::ClearParkStorage()
{
    if (_replContext)
    {
        JS_FreeValue(_replContext, _parkStorage);
        _parkStorage = JS_NewObject(_replContext);
    }
}

std::string ScriptEngine::GetParkStorageAsJSON()
{
    std::string retStr{};
    JSValue jsonVal = JS_JSONStringify(_replContext, _parkStorage, JS_UNDEFINED, JS_UNDEFINED);
    if (JS_IsString(jsonVal))
    {
        retStr = JSToStdString(_replContext, jsonVal);
    }
    else
    {
        Console::Error::WriteLine("Could not stringify park storage");
    }
    JS_FreeValue(_replContext, jsonVal);
    return retStr;
}

void ScriptEngine::SetParkStorageFromJSON(const std::string& value, const std::string& filename)
{
    if (value.empty())
    {
        ClearParkStorage();
        return;
    }
    JSValue result = JS_ParseJSON(_replContext, value.c_str(), value.size(), filename.c_str());
    if (JS_IsObject(result))
    {
        JS_FreeValue(_replContext, _parkStorage);
        _parkStorage = result;
    }
    else
    {
        ClearParkStorage();
        Console::Error::WriteLine("Could not load park storage");
    }
}

static JSValue MakeSimulationTicks(JSContext* ctx, JSValue, int argc, JSValue* argv)
{
    int32_t count = 0;
    if (argc > 0 && JS_ToInt32(ctx, &count, argv[0]) < 0)
    {
        return JS_EXCEPTION;
    }
    if (count < 0)
    {
        return JS_ThrowRangeError(ctx, "Tick count must be at least 0 (got %d)", count);
    }

    JSValue obj = JS_NewObject(ctx);
    JS_SetPropertyStr(
        ctx, obj, "kind",
        JS_NewString(ctx, std::string(kScriptedSessionYieldKindNames[ScriptedSessionTickKind::simulation]).c_str()));
    JS_SetPropertyStr(ctx, obj, "count", JS_NewUint32(ctx, static_cast<uint32_t>(count)));
    return obj;
}

void ScriptEngine::SetScriptedSession(const std::string& filename)
{
    if (_scriptedSessionContext != nullptr)
        throw std::runtime_error("Scripted session can only be set once");

    std::string code = File::ReadAllText(filename);

    _scriptedSessionContext = this->CreateContext();

    // Register helpers the script may want to use
    JSValue glb = JS_GetGlobalObject(_scriptedSessionContext);
    JS_SetPropertyStr(
        _scriptedSessionContext, glb, "SimulationTicks",
        JS_NewCFunction(_scriptedSessionContext, MakeSimulationTicks, "SimulationTicks", 1));
    JS_FreeValue(_scriptedSessionContext, glb);

    try
    {
        _scriptedSessionGenerator = JS_Eval(
            _scriptedSessionContext, code.c_str(), code.length(), filename.c_str(), JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(_scriptedSessionGenerator))
        {
            JSValue exceptionVal = JS_GetException(_scriptedSessionContext);
            std::string details = Stringify(_scriptedSessionContext, exceptionVal);
            JS_FreeValue(_scriptedSessionContext, exceptionVal);
            throw std::runtime_error("Failed to load session script: " + filename + "\n" + details);
        }

        if (!JS_IsObject(_scriptedSessionGenerator))
        {
            throw std::runtime_error("Session script must return a Generator object");
        }

        _scriptedSessionNext = JSToCallback(_scriptedSessionContext, _scriptedSessionGenerator, "next");
        if (!_scriptedSessionNext.IsValid())
        {
            throw std::runtime_error("Session script returned an object, but it has no next() function");
        }
    }
    catch (const std::exception&)
    {
        CleanupScriptedSession();
        throw;
    }
}

void ScriptEngine::CleanupScriptedSession()
{
    if (_scriptedSessionContext != nullptr)
    {
        _scriptedSessionNext = {};
        JS_FreeValue(_scriptedSessionContext, _scriptedSessionGenerator);
        _scriptedSessionGenerator = JS_UNDEFINED;
        JS_FreeContext(_scriptedSessionContext);
        _scriptedSessionContext = nullptr;
    }
}

IntervalHandle ScriptEngine::AllocateHandle()
{
    const auto nextHandle = _nextIntervalHandle;

    // In case of overflow start from 1 again
    _nextIntervalHandle = std::max(_nextIntervalHandle + 1u, 1u);

    return nextHandle;
}

IntervalHandle ScriptEngine::AddInterval(
    const std::shared_ptr<Plugin>& plugin, int32_t delay, bool repeat, const JSCallback& callback)
{
    auto handle = AllocateHandle();
    assert(handle != 0);

    auto& interval = _intervals[handle];
    interval.Owner = plugin;
    interval.Delay = delay;
    interval.LastTimestamp = _lastIntervalTimestamp;
    interval.Callback = callback;
    interval.Repeat = repeat;

    return handle;
}

void ScriptEngine::RemoveInterval(const std::shared_ptr<Plugin>& plugin, IntervalHandle handle)
{
    if (handle == 0)
        return;

    auto it = _intervals.find(handle);
    if (it == _intervals.end())
        return;

    auto& interval = it->second;

    // Only allow owner or REPL (nullptr) to remove intervals
    if (plugin == nullptr || interval.Owner == plugin)
    {
        interval.Deleted = true;
    }
}

void ScriptEngine::UpdateIntervals()
{
    uint32_t timestamp = Platform::GetTicks();
    if (timestamp < _lastIntervalTimestamp)
    {
        // timestamp has wrapped, subtract all intervals by the remaining amount before wrap
        auto delta = static_cast<int64_t>(std::numeric_limits<uint32_t>::max() - _lastIntervalTimestamp);
        for (auto& entry : _intervals)
        {
            auto& interval = entry.second;
            interval.LastTimestamp = -delta;
        }
    }
    _lastIntervalTimestamp = timestamp;

    // Erase all intervals marked as deleted.
    for (auto it = _intervals.begin(); it != _intervals.end();)
    {
        auto& interval = it->second;

        if (interval.Deleted)
        {
            it = _intervals.erase(it);
        }
        else
        {
            it++;
        }
    }

    // Execute all intervals that are due.
    for (auto it = _intervals.begin(); it != _intervals.end(); it++)
    {
        auto& interval = it->second;

        if (timestamp < interval.LastTimestamp + interval.Delay)
        {
            continue;
        }

        if (interval.Deleted)
        {
            // There is a chance that in one of the callbacks it deletes another interval.
            continue;
        }

        ExecutePluginCall(interval.Owner, interval.Callback.callback, {}, false);

        interval.LastTimestamp = timestamp;
        if (!interval.Repeat)
        {
            interval.Deleted = true;
        }
    }
}

void ScriptEngine::RemoveIntervals(const std::shared_ptr<Plugin>& plugin)
{
    for (auto it = _intervals.begin(); it != _intervals.end();)
    {
        auto& interval = it->second;

        if (interval.Owner == plugin)
        {
            it = _intervals.erase(it);
        }
        else
        {
            it++;
        }
    }
}

    #ifndef DISABLE_NETWORK
void ScriptEngine::AddSocket(const std::shared_ptr<SocketDataBase>& data)
{
    _sockets.push_back(data);
}
    #endif

void ScriptEngine::UpdateSockets()
{
    #ifndef DISABLE_NETWORK
    // AddSocket and RemoveSocket can be called as a result of the Update.
    // Therefore we add to the end in AddSocket and use [] here, and we also remember
    // the original sockets vector size so that we process new ones in the next tick.
    const size_t sz = _sockets.size();
    for (size_t i = 0; i < sz; i++)
    {
        if (_sockets[i] != nullptr)
            _sockets[i]->Update();
    }
    std::erase_if(_sockets, [](const std::shared_ptr<SocketDataBase>& data) { return data == nullptr || data->_disposed; });
    #endif
}

void ScriptEngine::RemoveSockets(const std::shared_ptr<Plugin>& plugin)
{
    #ifndef DISABLE_NETWORK
    // Remove sockets from the _plugins vector by first moving them, then clearing the vector
    std::vector<std::shared_ptr<SocketDataBase>> removed;
    for (auto& data : _sockets)
    {
        if (data != nullptr && data->_plugin == plugin)
            removed.push_back(std::move(data));
    }
    std::erase_if(_sockets, [](const std::shared_ptr<SocketDataBase>& data) { return data == nullptr; });
    // Dispose of the moved sockets safely
    for (const auto& data : removed)
        data->Dispose();
    #endif
}

std::string Scripting::Stringify(JSContext* ctx, const JSValue val)
{
    return ExpressionStringifier::StringifyExpression(ctx, val);
}

bool Scripting::IsGameStateMutable()
{
    // Allow single player to alter game state anywhere
    if (Network::GetMode() == Network::Mode::none)
    {
        return true;
    }

    auto& scriptEngine = GetContext()->GetScriptEngine();
    auto& execInfo = scriptEngine.GetExecInfo();
    return execInfo.IsGameStateMutable();
}

int32_t Scripting::GetTargetAPIVersion()
{
    auto& scriptEngine = GetContext()->GetScriptEngine();
    auto& execInfo = scriptEngine.GetExecInfo();

    // Commands from the in-game console do not have a plug-in set
    auto plugin = execInfo.GetCurrentPlugin();
    if (plugin == nullptr)
    {
        // For in-game console, default to the current API version
        return kPluginApiVersion;
    }

    return plugin->GetTargetAPIVersion();
}

#endif

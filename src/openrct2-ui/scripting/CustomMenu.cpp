/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "CustomMenu.h"

    #include <openrct2-ui/UiContext.h>
    #include <openrct2-ui/input/ShortcutManager.h>
    #include <openrct2/core/EnumMap.hpp>
    #include <openrct2/interface/Viewport.h>
    #include <openrct2/scripting/ScriptUtil.hpp>
    #include <openrct2/ui/WindowManager.h>
    #include <openrct2/world/Map.h>
    #include <openrct2/world/TileElementsView.h>

using namespace OpenRCT2;
using namespace OpenRCT2::Ui;

namespace OpenRCT2::Scripting
{
    std::optional<CustomTool> ActiveCustomTool;
    std::vector<CustomToolbarMenuItem> CustomMenuItems;
    std::vector<std::unique_ptr<CustomShortcut>> CustomShortcuts;

    CustomShortcut::CustomShortcut(
        std::shared_ptr<Plugin> owner, std::string_view id, std::string_view text, const std::vector<std::string>& bindings,
        JS::Callback callback)
        : Owner(owner)
        , Id(id)
        , Text(text)
        , Bindings(bindings)
        , Callback(callback)
    {
        auto& shortcutManager = GetShortcutManager();

        RegisteredShortcut registeredShortcut(Id, Text, [this]() { Invoke(); });
        for (const auto& binding : bindings)
        {
            registeredShortcut.standard.emplace_back(binding);
        }
        registeredShortcut.current = registeredShortcut.standard;
        shortcutManager.registerShortcut(std::move(registeredShortcut));
        shortcutManager.loadUserBindings();
    }

    CustomShortcut::~CustomShortcut()
    {
        auto& shortcutManager = GetShortcutManager();
        shortcutManager.removeShortcut(Id);
    }

    void CustomShortcut::Invoke() const
    {
        auto& scriptEngine = GetContext()->GetScriptEngine();
        scriptEngine.ExecutePluginCall(Owner, Callback.callback, {}, false);
    }

    static constexpr std::array<std::string_view, EnumValue(CursorID::count)> kCursorNames = {
        "arrow",         "blank",      "up_arrow",      "up_down_arrow", "hand_point", "zzz",         "diagonal_arrows",
        "picker",        "tree_down",  "fountain_down", "statue_down",   "bench_down", "cross_hair",  "bin_down",
        "lamppost_down", "fence_down", "flower_down",   "path_down",     "dig_down",   "water_down",  "house_down",
        "volcano_down",  "walk_down",  "paint_down",    "entrance_down", "hand_open",  "hand_closed",
    };

    JSValue CursorIDToJSValue(JSContext* ctx, CursorID id)
    {
        auto idVal = EnumValue(id);
        if (idVal < kCursorNames.size())
        {
            return JS::NewString(ctx, kCursorNames[idVal]).release();
        }
        return JS_UNDEFINED;
    }

    static CursorID CursorJSValToID(JSContext* ctx, JSValue value)
    {
        if (JS_IsString(value))
        {
            std::string valueStr = JS::ToStdString(ctx, value);
            for (uint8_t i = 0; i < EnumValue(CursorID::count); i++)
            {
                if (kCursorNames[i] == valueStr)
                {
                    return static_cast<CursorID>(i);
                }
            }
        }
        return CursorID::arrow;
    }

    static const EnumMap<ViewportInteractionItem> ToolFilterMap{
        { "terrain", ViewportInteractionItem::terrain },
        { "entity", ViewportInteractionItem::entity },
        { "ride", ViewportInteractionItem::ride },
        { "water", ViewportInteractionItem::water },
        { "scenery", ViewportInteractionItem::scenery },
        { "footpath", ViewportInteractionItem::footpath },
        { "footpath_item", ViewportInteractionItem::pathAddition },
        { "park_entrance", ViewportInteractionItem::parkEntrance },
        { "wall", ViewportInteractionItem::wall },
        { "large_scenery", ViewportInteractionItem::largeScenery },
        { "label", ViewportInteractionItem::label },
        { "banner", ViewportInteractionItem::banner },
    };

    static ViewportInteractionItem FilterJSValToEnum(JSContext* ctx, JSValue value)
    {
        if (JS_IsString(value))
        {
            if (auto val = ToolFilterMap.TryGet(JS::ToStdString(ctx, value)); val.has_value())
            {
                return val.value();
            }
        }
        return ViewportInteractionItem::none;
    }

    static void RemoveMenuItemsAndTool(std::shared_ptr<Plugin> owner)
    {
        if (ActiveCustomTool)
        {
            if (ActiveCustomTool->Owner == owner)
            {
                ToolCancel();
            }
        }

        auto& menuItems = CustomMenuItems;
        for (auto it = menuItems.begin(); it != menuItems.end();)
        {
            if (it->Owner == owner)
            {
                it = menuItems.erase(it);
            }
            else
            {
                it++;
            }
        }

        auto& shortcuts = CustomShortcuts;
        for (auto it = shortcuts.begin(); it != shortcuts.end();)
        {
            if ((*it)->Owner == owner)
            {
                it = shortcuts.erase(it);
            }
            else
            {
                it++;
            }
        }
    }

    void InitialiseCustomMenuItems(ScriptEngine& scriptEngine)
    {
        scriptEngine.SubscribeToPluginStoppedEvent(
            [](std::shared_ptr<Plugin> plugin) -> void { RemoveMenuItemsAndTool(plugin); });
    }

    void CustomTool::OnUpdate(const ScreenCoordsXY& screenCoords)
    {
        InvokeEventHandler(onMove.callback, screenCoords);
    }

    void CustomTool::OnDown(const ScreenCoordsXY& screenCoords)
    {
        MouseDown = true;
        InvokeEventHandler(onDown.callback, screenCoords);
    }

    void CustomTool::OnDrag(const ScreenCoordsXY& screenCoords)
    {
    }

    void CustomTool::Start()
    {
        auto& scriptEngine = GetContext()->GetScriptEngine();
        scriptEngine.ExecutePluginCall(Owner, onStart.callback, {}, false);
    }

    void CustomTool::OnUp(const ScreenCoordsXY& screenCoords)
    {
        MouseDown = false;
        InvokeEventHandler(onUp.callback, screenCoords);
    }

    void CustomTool::OnAbort()
    {
        auto& scriptEngine = GetContext()->GetScriptEngine();
        scriptEngine.ExecutePluginCall(Owner, onFinish.callback, {}, false);
    }

    void CustomTool::InvokeEventHandler(JSValue handler, const ScreenCoordsXY& screenCoords)
    {
        JSContext* ctx = Owner->GetContext();
        if (JS_IsFunction(ctx, handler))
        {
            using namespace JS;

            auto info = GetMapCoordinatesFromPos(screenCoords, Filter);

            ScopedValue obj = NewObject(ctx);
            SetPropertyStr(ctx, obj.get(), "isDown", NewBool(ctx, MouseDown));
            SetPropertyStr(ctx, obj.get(), "screenCoords", ToJSValue(ctx, screenCoords));
            SetPropertyStr(ctx, obj.get(), "mapCoords", ToJSValue(ctx, info.Loc));

            if (info.interactionType == ViewportInteractionItem::entity && info.Entity != nullptr)
            {
                SetPropertyStr(ctx, obj.get(), "entityId", NewInt32(ctx, info.Entity->id.ToUnderlying()));
            }
            else if (info.Element != nullptr)
            {
                int32_t index = 0;
                for (auto* el : TileElementsView(info.Loc))
                {
                    if (el == info.Element)
                    {
                        SetPropertyStr(ctx, obj.get(), "tileElementIndex", NewInt32(ctx, index));
                        break;
                    }
                    index++;
                }
            }

            auto& scriptEngine = GetContext()->GetScriptEngine();
            scriptEngine.ExecutePluginCall(Owner, handler, { obj.get() }, false, true);
        }
    }

    [[nodiscard]] JSValue InitialiseCustomTool(ScriptEngine& scriptEngine, JSContext* ctx, JSValue value)
    {
        std::shared_ptr<Plugin> currentPlugin = scriptEngine.GetExecInfo().GetCurrentPlugin();
        JS_VOID_DURING_METADATA_DISCOVERY(currentPlugin);

        if (JS_IsObject(value))
        {
            JSValue idVal = JS_GetPropertyStr(ctx, value, "id");
            if (!JS_IsString(idVal))
            {
                JS_FreeValue(ctx, idVal);
                return JS_ThrowTypeError(ctx, "Invalid id. Expected string");
            }

            CustomTool customTool;
            customTool.Owner = currentPlugin;

            customTool.Id = JS::ToStdString(ctx, idVal);
            JS_FreeValue(ctx, idVal);

            JSValue cursorVal = JS_GetPropertyStr(ctx, value, "cursor");
            customTool.Cursor = CursorJSValToID(ctx, cursorVal);
            JS_FreeValue(ctx, cursorVal);

            JSValue filter = JS_GetPropertyStr(ctx, value, "filter");
            if (JS_IsArray(filter))
            {
                customTool.Filter.clearAll();
                int64_t len = -1;
                JS_GetLength(ctx, filter, &len);
                for (int64_t i = 0; i < len; i++)
                {
                    JSValue curFilter = JS_GetPropertyInt64(ctx, filter, i);
                    auto elem = FilterJSValToEnum(ctx, curFilter);
                    customTool.Filter.set(elem);
                    JS_FreeValue(ctx, curFilter);
                }
            }
            else
            {
                customTool.Filter = kViewportInteractionItemAll;
            }
            JS_FreeValue(ctx, filter);

            customTool.onStart = JS::ToCallback(ctx, value, "onStart");
            customTool.onDown = JS::ToCallback(ctx, value, "onDown");
            customTool.onMove = JS::ToCallback(ctx, value, "onMove");
            customTool.onUp = JS::ToCallback(ctx, value, "onUp");
            customTool.onFinish = JS::ToCallback(ctx, value, "onFinish");

            auto* windowMgr = GetWindowManager();
            auto toolbarWindow = windowMgr->FindByClass(WindowClass::topToolbar);
            if (toolbarWindow != nullptr)
            {
                // Use a widget that does not exist on top toolbar but also make sure it isn't
                // kWidgetIndexNull, as that prevents abort from being called.
                // TODO: refactor this to not leech on the top toolbar.
                WidgetIndex widgetIndex = 0xFFFE;
                ToolCancel();
                ToolSet(*toolbarWindow, widgetIndex, static_cast<Tool>(customTool.Cursor));
                ActiveCustomTool = std::move(customTool);
                ActiveCustomTool->Start();
            }
        }
        return JS_UNDEFINED;
    }
} // namespace OpenRCT2::Scripting

#endif

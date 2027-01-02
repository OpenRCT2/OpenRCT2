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

    #include "../windows/Windows.h"
    #include "CustomMenu.h"
    #include "CustomWindow.h"
    #include "ScImageManager.hpp"
    #include "ScTileSelection.hpp"
    #include "ScViewport.hpp"
    #include "ScWindow.h"

    #include <algorithm>
    #include <memory>
    #include <openrct2/Context.h>
    #include <openrct2/Input.h>
    #include <openrct2/interface/WindowTypes.h>
    #include <openrct2/scenario/ScenarioCategory.h>
    #include <openrct2/scenario/ScenarioRepository.h>
    #include <openrct2/scripting/ScriptEngine.h>
    #include <string>

namespace OpenRCT2::Scripting
{
    class Plugin;
    class ScUi;
    extern ScUi gScUi;
    class ScTool;
    extern ScTool gScTool;

    static const EnumMap<Scenario::Category> ScenarioCategoryMap{ {
        { "beginner", Scenario::Category::beginner },
        { "challenging", Scenario::Category::challenging },
        { "expert", Scenario::Category::expert },
        { "real", Scenario::Category::real },
        { "other", Scenario::Category::other },
        { "dlc", Scenario::Category::dlc },
        { "build_your_own", Scenario::Category::buildYourOwn },
        { "competitions", Scenario::Category::competitions },
    } };

    static const EnumMap<ScenarioSource> ScenarioSourceMap{
        { "rct1", ScenarioSource::rct1 }, { "rct1_aa", ScenarioSource::rct1AA }, { "rct1_ll", ScenarioSource::rct1LL },
        { "rct2", ScenarioSource::rct2 }, { "rct2_ww", ScenarioSource::rct2WW }, { "rct2_tt", ScenarioSource::rct2TT },
        { "real", ScenarioSource::real }, { "extras", ScenarioSource::extras },  { "other", ScenarioSource::other },
    };

    static std::unordered_set<std::shared_ptr<Plugin>> _pluginsShowingGridlines;

    inline JS::ScopedValue ScenarioCategoryToJS(JSContext* ctx, Scenario::Category value)
    {
        const auto& entry = ScenarioCategoryMap.find(value);
        if (entry != ScenarioCategoryMap.end())
            return JS::NewString(ctx, entry->first);
        return JS::NewString(ctx, ScenarioCategoryMap[Scenario::Category::other]);
    }

    inline JS::ScopedValue ScenarioSourceToJS(JSContext* ctx, ScenarioSource value)
    {
        const auto& entry = ScenarioSourceMap.find(value);
        if (entry != ScenarioSourceMap.end())
            return JS::NewString(ctx, entry->first);
        return JS::NewString(ctx, ScenarioSourceMap[ScenarioSource::other]);
    }

    class ScTool final : public ScBase
    {
    private:
        static JSValue id_get(JSContext* ctx, JSValue thisVal)
        {
            return JS::NewString(ctx, ActiveCustomTool ? ActiveCustomTool->Id : "").release();
        }

        static JSValue cursor_get(JSContext* ctx, JSValue thisVal)
        {
            return CursorIDToJSValue(ctx, static_cast<CursorID>(gCurrentToolId));
        }

        static JSValue cancel(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            ToolCancel();
            return JS_UNDEFINED;
        }

    public:
        JSValue New(JSContext* ctx)
        {
            return MakeWithOpaque(ctx, nullptr);
        }

        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry funcs[] = {
                JS_CGETSET_DEF("id", ScTool::id_get, nullptr),
                JS_CGETSET_DEF("cursor", ScTool::cursor_get, nullptr),
                JS_CFUNC_DEF("cancel", 0, ScTool::cancel),
            };
            RegisterBase(ctx, "Tool", nullptr, funcs);
        }
    };

    class ScUi final : public ScBase
    {
    private:
        static JSValue width_get(JSContext* ctx, JSValue thisVal)
        {
            return JS_NewInt32(ctx, ContextGetWidth());
        }
        static JSValue height_get(JSContext* ctx, JSValue thisVal)
        {
            return JS_NewInt32(ctx, ContextGetHeight());
        }
        static JSValue windows_get(JSContext* ctx, JSValue thisVal)
        {
            return JS_NewInt32(ctx, static_cast<int32_t>(gWindowList.size()));
        }

        static JSValue mainViewport_get(JSContext* ctx, JSValue thisVal)
        {
            return gScViewport.New(ctx, WindowClass::mainWindow);
        }

        static JSValue tileSelection_get(JSContext* ctx, JSValue thisVal)
        {
            return gScTileSelection.New(ctx);
        }

        static JSValue tool_get(JSContext* ctx, JSValue thisVal)
        {
            if (gInputFlags.has(InputFlag::toolActive))
            {
                return gScTool.New(ctx);
            }
            return JS_NULL;
        }

        static JSValue imageManager_get(JSContext* ctx, JSValue thisVal)
        {
            return gScImageManager.New(ctx);
        }

        static JSValue openWindow(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            using namespace OpenRCT2::Ui::Windows;

            JS_UNPACK_OBJECT(desc, ctx, argv[0]);

            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }

            auto& execInfo = scriptEngine->GetExecInfo();
            auto owner = execInfo.GetCurrentPlugin();

            JS_NULL_DURING_METADATA_DISCOVERY(owner);

            auto w = WindowCustomOpen(ctx, owner, desc);
            if (w != nullptr)
            {
                return gScWindow.New(ctx, w);
            }
            return JS_NULL;
        }

        static JSValue closeWindows(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_STR(classification, ctx, argv[0]);
            JSValue id = argv[1];

            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }

            auto& execInfo = scriptEngine->GetExecInfo();
            auto owner = execInfo.GetCurrentPlugin();

            JS_VOID_DURING_METADATA_DISCOVERY(owner);

            auto* windowMgr = Ui::GetWindowManager();
            auto cls = GetClassification(classification);
            if (cls != WindowClass::null)
            {
                if (JS_IsNumber(id))
                {
                    windowMgr->CloseByNumber(cls, static_cast<WindowNumber>(JS::ToInt(ctx, id)));
                }
                else
                {
                    windowMgr->CloseByClass(cls);
                }
            }
            return JS_UNDEFINED;
        }

        static JSValue closeAllWindows(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }

            auto& execInfo = scriptEngine->GetExecInfo();
            auto owner = execInfo.GetCurrentPlugin();

            JS_VOID_DURING_METADATA_DISCOVERY(owner);

            auto* windowMgr = Ui::GetWindowManager();
            windowMgr->CloseAll();
            return JS_UNDEFINED;
        }

        static JSValue getWindow(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            if (JS_IsNumber(argv[0]))
            {
                int32_t index = -1;
                JS_ToInt32(ctx, &index, argv[0]);
                int32_t i = 0;
                for (const auto& w : gWindowList)
                {
                    if (i == index)
                    {
                        return gScWindow.New(ctx, w.get());
                    }
                    i++;
                }
            }
            else if (JS_IsString(argv[0]))
            {
                std::string classification = JS::ToStdString(ctx, argv[0]);
                auto w = Ui::Windows::FindCustomWindowByClassification(classification);
                if (w != nullptr)
                {
                    return gScWindow.New(ctx, w);
                }
            }
            return JS_NULL;
        }

        static JSValue showError(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_STR(title, ctx, argv[0]);
            JS_UNPACK_STR(message, ctx, argv[1]);

            Ui::Windows::ErrorOpen(title, message);
            return JS_UNDEFINED;
        }

        static JSValue showTextInput(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_OBJECT(desc, ctx, argv[0]);

            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }
            constexpr int32_t kMaxLengthAllowed = 4096;
            auto plugin = scriptEngine->GetExecInfo().GetCurrentPlugin();
            JS_VOID_DURING_METADATA_DISCOVERY(plugin);

            auto title = JS::ToStdString(ctx, desc, "title");
            auto description = JS::ToStdString(ctx, desc, "description");
            auto initialValue = JS::ToOptionalStdString(ctx, desc, "initialValue").value_or("");
            auto maxLength = JS::ToOptionalInt(ctx, desc, "maxLength").value_or(kMaxLengthAllowed);
            auto callback = JS::ToCallback(ctx, desc, "callback");
            Ui::Windows::WindowTextInputOpen(
                title, description, initialValue, std::clamp(maxLength, 0, kMaxLengthAllowed),
                [scriptEngine, ctx, plugin, callback](std::string_view value) {
                    auto arg = JS::NewString(ctx, value);
                    scriptEngine->ExecutePluginCall(plugin, callback.callback, { arg.get() }, false, true);
                },
                {});
            return JS_UNDEFINED;
        }

        static JSValue showFileBrowse(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_OBJECT(desc, ctx, argv[0]);

            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }
            auto plugin = scriptEngine->GetExecInfo().GetCurrentPlugin();
            JS_VOID_DURING_METADATA_DISCOVERY(plugin);

            auto type = JS::ToStdString(ctx, desc, "type");
            auto fileType = JS::ToStdString(ctx, desc, "fileType");
            auto defaultPath = JS::ToOptionalStdString(ctx, desc, "defaultPath").value_or("");
            auto callback = JS::ToCallback(ctx, desc, "callback");

            auto loadSaveAction = LoadSaveAction::load;
            if (type == "load")
                loadSaveAction = LoadSaveAction::load;
            else
            {
                return JS_ThrowRangeError(ctx, "Invalid type parameter");
            }

            LoadSaveType loadSaveType;
            if (fileType == "game")
                loadSaveType = LoadSaveType::park;
            else if (fileType == "heightmap")
                loadSaveType = LoadSaveType::heightmap;
            else
            {
                return JS_ThrowRangeError(ctx, "Invalid fileType parameter");
            }

            Ui::Windows::LoadsaveOpen(
                loadSaveAction, loadSaveType, defaultPath,
                [scriptEngine, ctx, plugin, callback](ModalResult result, std::string_view path) {
                    if (result == ModalResult::ok)
                    {
                        auto arg = JS::NewString(ctx, path);
                        scriptEngine->ExecutePluginCall(plugin, callback.callback, { arg.get() }, false, true);
                    }
                },
                true, nullptr);
            return JS_UNDEFINED;
        }

        static JSValue showScenarioSelect(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_OBJECT(desc, ctx, argv[0]);

            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }
            auto plugin = scriptEngine->GetExecInfo().GetCurrentPlugin();
            JS_VOID_DURING_METADATA_DISCOVERY(plugin);

            auto callback = JS::ToCallback(ctx, desc, "callback");

            Ui::Windows::ScenarioselectOpen([scriptEngine, ctx, plugin, callback](std::string_view path) {
                auto arg = GetScenarioFile(ctx, path);
                scriptEngine->ExecutePluginCall(plugin, callback.callback, { arg.get() }, false, true);
            });
            return JS_UNDEFINED;
        }

        static JSValue activateTool(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }
            return InitialiseCustomTool(*scriptEngine, ctx, argv[0]);
        }

        static JSValue registerMenuItem(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_STR(text, ctx, argv[0]);
            JS_UNPACK_CALLBACK(callback, ctx, argv[1]);

            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }
            auto& execInfo = scriptEngine->GetExecInfo();
            auto owner = execInfo.GetCurrentPlugin();
            JS_VOID_DURING_METADATA_DISCOVERY(owner);

            CustomMenuItems.emplace_back(
                std::move(owner), CustomToolbarMenuItemKind::standard, std::move(text), std::move(callback));
            std::ranges::sort(CustomMenuItems, [](auto&& a, auto&& b) { return a.Text < b.Text; });

            return JS_UNDEFINED;
        }

        static JSValue registerToolboxMenuItem(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_STR(text, ctx, argv[0]);
            JS_UNPACK_CALLBACK(callback, ctx, argv[1]);

            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }

            auto& execInfo = scriptEngine->GetExecInfo();
            auto owner = execInfo.GetCurrentPlugin();
            JS_VOID_DURING_METADATA_DISCOVERY(owner);

            if (owner->GetMetadata().Type == PluginType::intransient)
            {
                CustomMenuItems.emplace_back(
                    std::move(owner), CustomToolbarMenuItemKind::toolbox, std::move(text), std::move(callback));
                std::ranges::sort(CustomMenuItems, [](auto&& a, auto&& b) { return a.Text < b.Text; });
            }
            else
            {
                return JS_ThrowPlainError(ctx, "Plugin must be intransient.");
            }
            return JS_UNDEFINED;
        }

        static JSValue registerShortcut(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            JS_UNPACK_OBJECT(desc, ctx, argv[0]);

            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }

            auto owner = scriptEngine->GetExecInfo().GetCurrentPlugin();
            JS_VOID_DURING_METADATA_DISCOVERY(owner);

            auto id = JS::ToStdString(ctx, desc, "id");
            auto text = JS::ToStdString(ctx, desc, "text");

            std::vector<std::string> bindings;
            JS::IterateArray(ctx, desc, "bindings", [&bindings](JSContext* ctx2, JSValue x) {
                bindings.push_back(JS::ToStdString(ctx2, x));
            });

            auto callback = JS::ToCallback(ctx, desc, "callback");
            CustomShortcuts.emplace_back(
                std::make_unique<CustomShortcut>(
                    std::move(owner), std::move(id), std::move(text), std::move(bindings), std::move(callback)));
            return JS_UNDEFINED;
        }

        static JSValue showCurrentPluginGridlines(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }

            auto plugin = scriptEngine->GetExecInfo().GetCurrentPlugin();
            JS_VOID_DURING_METADATA_DISCOVERY(plugin);

            auto result = _pluginsShowingGridlines.insert(plugin);
            if (result.second)
            {
                // Plugin was not yet in the set; increment internal counter
                ShowGridlines();
            }
            return JS_UNDEFINED;
        }

        static JSValue hideCurrentPluginGridlines(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            ScriptEngine* scriptEngine = gScUi.GetOpaque<ScriptEngine*>(thisVal);
            if (!scriptEngine)
            {
                return JS_ThrowInternalError(ctx, "No script engine");
            }

            auto plugin = scriptEngine->GetExecInfo().GetCurrentPlugin();
            JS_VOID_DURING_METADATA_DISCOVERY(plugin);

            hidePluginGridlines(plugin);
            return JS_UNDEFINED;
        }

    public:
        static void hidePluginGridlines(std::shared_ptr<Plugin> plugin)
        {
            auto result = _pluginsShowingGridlines.erase(plugin);
            if (result == 1)
            {
                // Plugin was in the set before removal; decrement internal counter
                HideGridlines();
            }
        }

    private:
        static void Finalize(JSRuntime* rt, JSValue thisVal)
        {
            // Do nothing as we don't need to free the script engine.
        }

    public:
        JSValue New(JSContext* ctx, ScriptEngine* scriptEngine)
        {
            return MakeWithOpaque(ctx, scriptEngine);
        }

        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry funcs[] = {
                JS_CGETSET_DEF("height", ScUi::height_get, nullptr),
                JS_CGETSET_DEF("width", ScUi::width_get, nullptr),
                JS_CGETSET_DEF("windows", ScUi::windows_get, nullptr),
                JS_CGETSET_DEF("mainViewport", ScUi::mainViewport_get, nullptr),
                JS_CGETSET_DEF("tileSelection", ScUi::tileSelection_get, nullptr),
                JS_CGETSET_DEF("tool", ScUi::tool_get, nullptr),
                JS_CGETSET_DEF("imageManager", ScUi::imageManager_get, nullptr),

                JS_CFUNC_DEF("openWindow", 1, ScUi::openWindow),
                JS_CFUNC_DEF("closeWindows", 2, ScUi::closeWindows),
                JS_CFUNC_DEF("closeAllWindows", 0, ScUi::closeAllWindows),
                JS_CFUNC_DEF("getWindow", 1, ScUi::getWindow),
                JS_CFUNC_DEF("showError", 2, ScUi::showError),
                JS_CFUNC_DEF("showTextInput", 1, ScUi::showTextInput),
                JS_CFUNC_DEF("showFileBrowse", 1, ScUi::showFileBrowse),
                JS_CFUNC_DEF("showScenarioSelect", 1, ScUi::showScenarioSelect),
                JS_CFUNC_DEF("activateTool", 1, ScUi::activateTool),
                JS_CFUNC_DEF("registerMenuItem", 2, ScUi::registerMenuItem),
                JS_CFUNC_DEF("registerToolboxMenuItem", 2, ScUi::registerToolboxMenuItem),
                JS_CFUNC_DEF("registerShortcut", 1, ScUi::registerShortcut),
                JS_CFUNC_DEF("showGridlines", 0, ScUi::showCurrentPluginGridlines),
                JS_CFUNC_DEF("hideGridlines", 0, ScUi::hideCurrentPluginGridlines),
            };
            RegisterBase(ctx, "Ui", Finalize, funcs);
        }

    private:
        static WindowClass GetClassification(const std::string& key)
        {
            return WindowClass::null;
        }

        static JS::ScopedValue GetScenarioFile(JSContext* ctx, std::string_view path)
        {
            using namespace JS;

            ScopedValue obj = NewObject(ctx);
            SetPropertyStr(ctx, obj.get(), "path", JS::NewString(ctx, path));

            auto* scenarioRepo = GetScenarioRepository();
            auto entry = scenarioRepo->GetByPath(std::string(path).c_str());
            if (entry != nullptr)
            {
                SetPropertyStr(ctx, obj.get(), "id", NewInt32(ctx, entry->ScenarioId));
                SetPropertyStr(ctx, obj.get(), "category", ScenarioCategoryToJS(ctx, entry->Category));
                SetPropertyStr(ctx, obj.get(), "sourceGame", ScenarioSourceToJS(ctx, entry->SourceGame));
                SetPropertyStr(ctx, obj.get(), "internalName", JS::NewString(ctx, entry->InternalName));
                SetPropertyStr(ctx, obj.get(), "name", JS::NewString(ctx, entry->Name));
                SetPropertyStr(ctx, obj.get(), "details", JS::NewString(ctx, entry->Details));

                auto* highscore = entry->Highscore;
                if (highscore == nullptr)
                {
                    SetPropertyStr(ctx, obj.get(), "highscore", ScopedValue(ctx, JS_NULL));
                }
                else
                {
                    ScopedValue jsHighscore = NewObject(ctx);
                    SetPropertyStr(ctx, jsHighscore.get(), "name", JS::NewString(ctx, highscore->name));
                    SetPropertyStr(ctx, jsHighscore.get(), "companyValue", NewInt64(ctx, highscore->company_value));
                    SetPropertyStr(ctx, obj.get(), "highscore", std::move(jsHighscore));
                }
            }
            return obj;
        }
    };
} // namespace OpenRCT2::Scripting

#endif

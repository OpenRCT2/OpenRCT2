/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifndef DISABLE_NETWORK

    #include "../interface/Theme.h"

    #include <openrct2-ui/interface/Chat.h>
    #include <openrct2-ui/interface/Widget.h>
    #include <openrct2-ui/interface/Window.h>
    #include <openrct2-ui/widget/CheckboxWidget.h>
    #include <openrct2-ui/windows/Windows.h>
    #include <openrct2/Context.h>
    #include <openrct2/Game.h>
    #include <openrct2/config/Config.h>
    #include <openrct2/core/String.hpp>
    #include <openrct2/drawing/ColourMap.h>
    #include <openrct2/drawing/Line.h>
    #include <openrct2/drawing/Text.h>
    #include <openrct2/network/Network.h>
    #include <openrct2/ui/WindowManager.h>
    #include <openrct2/windows/Intent.h>

namespace OpenRCT2::Ui::Windows
{
    enum WindowServerStartWidgetIdx : WidgetIndex
    {
        WIDX_BACKGROUND,
        WIDX_TITLE,
        WIDX_CLOSE,
        WIDX_NAME_LABEL,
        WIDX_NAME_INPUT,
        WIDX_DESCRIPTION_LABEL,
        WIDX_DESCRIPTION_INPUT,
        WIDX_GREETING_LABEL,
        WIDX_GREETING_INPUT,
        WIDX_PASSWORD_LABEL,
        WIDX_PASSWORD_INPUT,
        WIDX_PORT_LABEL,
        WIDX_PORT_INPUT,
        WIDX_MAXPLAYERS_LABEL,
        WIDX_MAXPLAYERS,
        WIDX_MAXPLAYERS_INCREASE,
        WIDX_MAXPLAYERS_DECREASE,
        WIDX_ADVERTISE_CHECKBOX,
        WIDX_NETWORK_VERSION,
        WIDX_START_FROM_SCENARIO,
        WIDX_START_FROM_SAVED_GAME
    };

    static constexpr ScreenSize kMinWindowSize = { 450, 186 };
    static constexpr ScreenSize kMaxWindowSize = { 900, 186 };
    static constexpr ScreenSize kButtonSize = { 150, 14 };

    // clang-format off
    static constexpr auto _windowServerStartWidgets = makeWidgets(
        makeWindowShim(STR_START_SERVER, kMinWindowSize),
        makeWidget({   6,  20 }, { 112, 12 }, WidgetType::label,   WindowColour::secondary, STR_SERVER_NAME       ), // name label
        makeWidget({ 120,  19 }, { 173, 14 }, WidgetType::textBox, WindowColour::secondary                        ), // name text box

        makeWidget({   6,  36 }, { 112, 12 }, WidgetType::label,   WindowColour::secondary, STR_SERVER_DESCRIPTION), // description label
        makeWidget({ 120,  35 }, { 173, 14 }, WidgetType::textBox, WindowColour::secondary                        ), // description text box

        makeWidget({   6,  52 }, { 112, 12 }, WidgetType::label,   WindowColour::secondary, STR_SERVER_GREETING   ), // greeting label
        makeWidget({ 120,  51 }, { 173, 14 }, WidgetType::textBox, WindowColour::secondary                        ), // greeting text box

        makeWidget({   6,  77 }, { 112, 12 }, WidgetType::label,   WindowColour::secondary, STR_PASSWORD          ), // password label
        makeWidget({ 120,  76 }, { 200, 14 }, WidgetType::textBox, WindowColour::secondary                        ), // password text box

        makeWidget({   6,  93 }, { 112, 12 }, WidgetType::label,   WindowColour::secondary, STR_PORT              ), // port label
        makeWidget({ 120,  92 }, { 120, 14 }, WidgetType::textBox, WindowColour::secondary                        ), // port text box

        makeWidget({   6, 109 }, { 112, 12 }, WidgetType::label,   WindowColour::secondary, STR_MAX_PLAYERS       ), // max players label
        makeSpinnerWidgets({ 120, 108 }, { 120, 14 }, WidgetType::spinner, WindowColour::secondary, kStringIdEmpty), // max players (3 widgets)

        Widgets::Checkbox({ 6, 134 }, { 450, 12 }, WindowColour::secondary, STR_ADVERTISE_SERVER, STR_ADVERTISE_SERVER_TIP), // advertise checkbox

        makeWidget({   6, 149 }, { 200, 14 }, WidgetType::placeholder, WindowColour::secondary),

        makeWidget({   6, 163 }, { 150, 14 }, WidgetType::button, WindowColour::secondary, STR_START_FROM_SCENARIO),
        makeWidget({ 158, 163 }, { 150, 14 }, WidgetType::button, WindowColour::secondary, STR_START_FROM_SAVED_GAME)
    );
    // clang-format on

    class ServerStartWindow final : public Window
    {
    private:
        u8string _maxPlayersCaption{};
        u8string _port{};
        u8string _name{};
        u8string _description{};
        u8string _greeting{};
        u8string _password{};

    public:
        void onOpen() override
        {
            setWidgets(_windowServerStartWidgets);
            initScrollWidgets();
            WindowSetResize(*this, kMinWindowSize, kMaxWindowSize);

            currentFrame = 0;
            page = 0;
            listInformationType = 0;

            _port = std::to_string(Config::Get().network.defaultPort);
            _name = Config::Get().network.serverName;
            _description = Config::Get().network.serverDescription;
            _greeting = Config::Get().network.serverGreeting;

            widgets[WIDX_PORT_INPUT].string = _port.c_str();
            widgets[WIDX_NAME_INPUT].string = _name.c_str();
            widgets[WIDX_DESCRIPTION_INPUT].string = _description.c_str();
            widgets[WIDX_GREETING_INPUT].string = _greeting.c_str();
            widgets[WIDX_PASSWORD_INPUT].string = _password.c_str();
        }
        void onMouseUp(WidgetIndex widgetIndex) override
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    break;
                case WIDX_PORT_INPUT:
                    WindowStartTextbox(*this, widgetIndex, _port, 6);
                    break;
                case WIDX_NAME_INPUT:
                    WindowStartTextbox(*this, widgetIndex, _name, 64);
                    break;
                case WIDX_DESCRIPTION_INPUT:
                    WindowStartTextbox(*this, widgetIndex, _description, Network::kMaxServerDescriptionLength);
                    break;
                case WIDX_GREETING_INPUT:
                    WindowStartTextbox(*this, widgetIndex, _greeting, kChatInputSize);
                    break;
                case WIDX_PASSWORD_INPUT:
                    WindowStartTextbox(*this, widgetIndex, _password, 32);
                    break;
                case WIDX_MAXPLAYERS_INCREASE:
                    if (Config::Get().network.maxplayers < 255)
                    {
                        Config::Get().network.maxplayers++;
                    }
                    Config::Save();
                    invalidate();
                    break;
                case WIDX_MAXPLAYERS_DECREASE:
                    if (Config::Get().network.maxplayers > 1)
                    {
                        Config::Get().network.maxplayers--;
                    }
                    Config::Save();
                    invalidate();
                    break;
                case WIDX_ADVERTISE_CHECKBOX:
                    Config::Get().network.advertise = !Config::Get().network.advertise;
                    Config::Save();
                    invalidate();
                    break;
                case WIDX_START_FROM_SCENARIO:
                    Network::SetPassword(_password.c_str());
                    ScenarioselectOpen(ScenarioSelectCallback);
                    break;
                case WIDX_START_FROM_SAVED_GAME:
                    Network::SetPassword(_password.c_str());
                    auto intent = Intent(WindowClass::loadsave);
                    intent.PutEnumExtra<LoadSaveAction>(INTENT_EXTRA_LOADSAVE_ACTION, LoadSaveAction::load);
                    intent.PutEnumExtra<LoadSaveType>(INTENT_EXTRA_LOADSAVE_TYPE, LoadSaveType::park);
                    intent.PutExtra(INTENT_EXTRA_CALLBACK, reinterpret_cast<CloseCallback>(LoadSaveCallback));
                    ContextOpenIntent(&intent);
                    break;
            }
        }

        void onPrepareDraw() override
        {
            ColourSchemeUpdateByClass(this, WindowClass::serverList);

            setCheckboxValue(WIDX_ADVERTISE_CHECKBOX, Config::Get().network.advertise);

            widgets[WIDX_NAME_INPUT].setWidth(width - 120 - 6);
            widgets[WIDX_DESCRIPTION_INPUT].setWidth(width - 120 - 6);
            widgets[WIDX_GREETING_INPUT].setWidth(width - 120 - 6);

            _maxPlayersCaption = std::to_string(Config::Get().network.maxplayers);
            widgets[WIDX_MAXPLAYERS].setString(_maxPlayersCaption.c_str());

            widgets[WIDX_START_FROM_SCENARIO].moveToX(width - 12 - kButtonSize.width * 2 - 6);
            widgets[WIDX_START_FROM_SAVED_GAME].moveToX(width - 12 - kButtonSize.width);
        }

        void onUpdate() override
        {
            if (const auto* textBox = GetCurrentTextBox(); textBox != nullptr)
            {
                if (textBox->window.identifies(*this))
                {
                    WindowUpdateTextboxCaret();
                    invalidateWidget(WIDX_NAME_INPUT);
                    invalidateWidget(WIDX_DESCRIPTION_INPUT);
                    invalidateWidget(WIDX_GREETING_INPUT);
                    invalidateWidget(WIDX_PASSWORD_INPUT);
                }
            }
        }

        void onTextInput(WidgetIndex widgetIndex, std::string_view text) override
        {
            std::string temp = static_cast<std::string>(text);
            int tempPort = 0;

            switch (widgetIndex)
            {
                case WIDX_PORT_INPUT:
                    if (_port == temp)
                        return;

                    _port = text;

                    // Don't allow negative/zero for port number
                    tempPort = atoi(_port.c_str());
                    if (tempPort > 0)
                    {
                        Config::Get().network.defaultPort = tempPort;
                        Config::Save();
                    }

                    invalidateWidget(WIDX_PORT_INPUT);
                    break;
                case WIDX_NAME_INPUT:
                    if (_name == temp)
                        return;

                    _name = temp;

                    // Don't allow empty server names
                    if (!_name.empty())
                    {
                        Config::Get().network.serverName = _name;
                        Config::Save();
                    }

                    invalidateWidget(WIDX_NAME_INPUT);
                    break;
                case WIDX_DESCRIPTION_INPUT:
                    if (_description == temp)
                        return;

                    _description = temp;
                    Config::Get().network.serverDescription = _description;
                    Config::Save();

                    invalidateWidget(WIDX_DESCRIPTION_INPUT);
                    break;
                case WIDX_GREETING_INPUT:
                    if (_greeting == temp)
                        return;

                    _greeting = temp;
                    Config::Get().network.serverGreeting = _greeting;
                    Config::Save();

                    invalidateWidget(WIDX_GREETING_INPUT);
                    break;
                case WIDX_PASSWORD_INPUT:
                    if (_password == temp)
                        return;

                    _password = temp;
                    Config::Get().network.defaultPassword = _password;
                    Config::Save();

                    invalidateWidget(WIDX_PASSWORD_INPUT);
                    break;
            }
        }

        void onDraw(Drawing::RenderTarget& rt) override
        {
            drawWidgets(rt);

            auto drawSeparator = [&rt, this](int32_t yPos) {
                auto topLeft = windowPos + ScreenCoordsXY{ 6, yPos };
                auto bottomRight = windowPos + ScreenCoordsXY{ width - 6, yPos };
                auto offset = ScreenCoordsXY{ 0, 1 };
                GfxDrawLine(rt, { topLeft, bottomRight }, Drawing::getColourMap(colours[1].colour).lighter);
                GfxDrawLine(rt, { topLeft + offset, bottomRight + offset }, Drawing::getColourMap(colours[1].colour).midDark);
            };

            drawSeparator(widgets[WIDX_PASSWORD_INPUT].top - 7);
            drawSeparator(widgets[WIDX_ADVERTISE_CHECKBOX].top - 7);

            // Draw network version number
            std::string version = Network::GetVersion();
            auto ft = Formatter();
            ft.Add<StringId>(STR_NETWORK_VERSION);
            ft.Add<const char*>(version.c_str());
            const auto& widget = widgets[WIDX_NETWORK_VERSION];
            drawText(rt, windowPos + ScreenCoordsXY{ widget.left, widget.top }, STR_WINDOW_COLOUR_2_STRINGID, ft);
        }

    private:
        static void ScenarioSelectCallback(const utf8* path)
        {
            GameNotifyMapChange();
            if (GetContext()->LoadParkFromFile(path, false, true))
            {
                Network::BeginServer(Config::Get().network.defaultPort, Config::Get().network.listenAddress);
            }
        }

        static void LoadSaveCallback(ModalResult result, const utf8* path)
        {
            if (result == ModalResult::ok)
            {
                GameNotifyMapChange();
                GetContext()->LoadParkFromFile(path);
                Network::BeginServer(Config::Get().network.defaultPort, Config::Get().network.listenAddress);
            }
        }
    };

    WindowBase* ServerStartOpen()
    {
        auto* windowMgr = GetWindowManager();
        return windowMgr->FocusOrCreate<ServerStartWindow>(
            WindowClass::serverStart, kMinWindowSize, WindowFlags(WindowFlag::centreScreen, WindowFlag::resizable));
    }
} // namespace OpenRCT2::Ui::Windows

#endif

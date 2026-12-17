/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "StdInOutConsole.h"

#include "../Context.h"
#include "../localisation/FormatCodes.h"
#include "../platform/Platform.h"
#include "../scripting/ScriptEngine.h"

#include <linenoise.hpp>

using namespace OpenRCT2;

// Ignore isatty warning on WIN32
#ifdef _MSC_VER
    #pragma warning(disable : 4996)
#endif

void StdInOutConsole::Start()
{
    // Only start if stdin/stdout is a TTY
    if (!isatty(fileno(stdin)) || !isatty(fileno(stdout)))
    {
        return;
    }

    // Allow user to disable the console REPL. Setting this environment variable to any value will prevent REPL from starting.
    if (getenv("OPENRCT2_NO_REPL"))
    {
        return;
    }

    std::thread replThread([this]() -> void {
        Platform::SetThreadName("Repl Thread");
        linenoise::SetMultiLine(true);
        linenoise::SetHistoryMaxLen(32);

        const char* prompt = "\033[32mopenrct2 $\x1b[0m ";
        bool lastPromptQuit = false;
        while (true)
        {
            std::string line;
            _isPromptShowing = true;
            auto quit = linenoise::Readline(prompt, line);
            _isPromptShowing = false;
            if (quit)
            {
                if (lastPromptQuit)
                {
                    GetContext()->Finish();
                    break;
                }

                lastPromptQuit = true;
                std::puts("(To exit, press ^C again)");
            }
            else
            {
                lastPromptQuit = false;
                linenoise::AddHistory(line.c_str());
                Eval(line).wait();
            }
        }
    });
    replThread.detach();
}

std::future<void> StdInOutConsole::Eval(const std::string& s)
{
#ifdef ENABLE_SCRIPTING
    auto& scriptEngine = GetContext()->GetScriptEngine();
    return scriptEngine.Eval(s);
#else
    // Push on-demand evaluations onto a queue so that it can be processed deterministically
    // on the main thead at the right time.
    std::promise<void> barrier;
    auto future = barrier.get_future();
    _evalQueue.emplace(std::move(barrier), s);
    return future;
#endif
}

void StdInOutConsole::ProcessEvalQueue()
{
#ifndef ENABLE_SCRIPTING
    while (_evalQueue.size() > 0)
    {
        auto item = std::move(_evalQueue.front());
        _evalQueue.pop();
        auto promise = std::move(std::get<0>(item));
        auto command = std::move(std::get<1>(item));

        Execute(command);

        // Signal the promise so caller can continue
        promise.set_value();
    }
#endif
}

void StdInOutConsole::Clear()
{
    linenoise::linenoiseClearScreen();
}

void StdInOutConsole::Close()
{
    GetContext()->Finish();
}

void StdInOutConsole::WriteLine(std::string_view s, FormatToken colourFormat)
{
    if (!Platform::IsColourTerminalSupported())
    {
        std::fwrite(s.data(), 1, s.size(), stdout);
        std::fputc('\n', stdout);
        std::fflush(stdout);
    }
    else
    {
        const char* formatBegin = "";
        switch (colourFormat)
        {
            case FormatToken::colourRed:
                formatBegin = "\033[31m";
                break;
            case FormatToken::colourYellow:
                formatBegin = "\033[33m";
                break;
            default:
                break;
        }

        if (_isPromptShowing)
        {
            std::string_view mainString(s);

            // If string contains \n, we need to replace with \r\n
            std::string newString;
            if (s.find('\n') != std::string::npos)
            {
                newString.reserve(s.length() + 4); // Added arbitrary extra capactity for a few newlines
                for (auto ch : s)
                {
                    if (ch == '\n')
                        newString += '\r';
                    newString += ch;
                }
                mainString = newString;
            }

            std::printf("\r%s%.*s\x1b[0m\x1b[0K\r\n", formatBegin, static_cast<int>(mainString.length()), mainString.data());
            std::fflush(stdout);
            linenoise::linenoiseEditRefreshLine();
        }
        else
        {
            std::printf("%s%.*s\x1b[0m\n", formatBegin, static_cast<int>(s.length()), s.data());
            std::fflush(stdout);
        }
    }
}

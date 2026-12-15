/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "Version.h"

#include "config/Config.h"
#include "core/Console.hpp"
#include "core/Http.h"
#include "core/Json.hpp"

#include <chrono>

using namespace OpenRCT2;

#ifdef OPENRCT2_BUILD_INFO_HEADER
    #include OPENRCT2_BUILD_INFO_HEADER
#endif

const char gVersionInfoTag[] =
#ifdef OPENRCT2_VERSION_TAG
    OPENRCT2_VERSION_TAG
#else
    "v" kOpenRCT2Version
#endif
    ;

const char gVersionInfoFull[] = OPENRCT2_NAME ", "
#ifdef OPENRCT2_VERSION_TAG
    OPENRCT2_VERSION_TAG
#else
                                              "v" kOpenRCT2Version
#endif
#if defined(OPENRCT2_BRANCH) || defined(OPENRCT2_COMMIT_SHA1_SHORT) || !defined(NDEBUG)
                                              " ("
    #if defined(OPENRCT2_BRANCH) && defined(OPENRCT2_COMMIT_SHA1_SHORT)
    OPENRCT2_COMMIT_SHA1_SHORT " on " OPENRCT2_BRANCH
    #elif defined(OPENRCT2_COMMIT_SHA1_SHORT)
    OPENRCT2_COMMIT_SHA1_SHORT
    #elif defined(OPENRCT2_BRANCH)
    OPENRCT2_BRANCH
    #endif
    #ifndef NDEBUG
                                              ", DEBUG"
    #endif
                                              ")"
#endif
#ifdef OPENRCT2_BUILD_SERVER
                                              " provided by " OPENRCT2_BUILD_SERVER
#endif
    ;

#ifdef __EMSCRIPTEN__
    // This must be wrapped in extern "C", according to the emscripten docs, "to prevent C++ name mangling"
    // Ignore -Wmissing-prototypes here, see https://github.com/llvm/llvm-project/issues/94138
    #pragma clang diagnostic push
    #pragma clang diagnostic ignored "-Wmissing-prototypes"

extern "C" {
const char* GetVersion()
{
    return gVersionInfoFull;
}
}

    #pragma clang diagnostic pop
#endif

NewVersionInfo GetLatestVersion()
{
    // If the check doesn't succeed, provide current version so we don't bother user
    // with invalid data.
    NewVersionInfo verinfo{ gVersionInfoTag, "", "" };
#if !defined(DISABLE_HTTP) && !defined(DISABLE_VERSION_CHECKER)
    using namespace std::chrono_literals;

    const auto now = std::chrono::system_clock::now();
    const auto then = std::chrono::sys_seconds(std::chrono::seconds(Config::Get().general.lastVersionCheckTime));
    if (then < now - 24h)
    {
        Http::Request request;
        request.url = "https://api.github.com/repos/OpenRCT2/OpenRCT2/releases/latest";
        request.method = Http::Method::get;

        Http::Response res;
        try
        {
            res = Do(request);
            if (res.status != Http::Status::ok)
                throw std::runtime_error("bad http status");
        }
        catch (std::exception& e)
        {
            Console::Error::WriteLine("Failed to download '%s', cause %s", request.url.c_str(), e.what());
            return {};
        }

        json_t root = Json::FromString(res.body);

        verinfo.tag = Json::GetString(root["tag_name"]);
        verinfo.name = Json::GetString(root["name"]);
        verinfo.changelog = Json::GetString(root["body"]);

        Config::Get().general.lastVersionCheckTime = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch())
                                                         .count();
        ;
        Config::Save();
    }
#endif
    return verinfo;
}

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

    #include "QuickJS.hpp"
    #include "ScriptUtil.hpp"

    #include <optional>
    #include <string>
    #include <string_view>
    #include <vector>

namespace OpenRCT2::Scripting
{
    enum class PluginType
    {
        /**
         * Scripts that can run on servers or clients with no impact on the game state and will not
         * be uploaded to clients.
         */
        local,

        /**
         * Scripts that can run on servers and will be uploaded to clients with ability to
         * modify game state in certain contexts.
         */
        remote,

        /**
         * Scripts that run when the game starts and only unload explicitly rather than when the
         * park changes.
         */
        intransient,
    };

    struct PluginMetadata
    {
        std::string Name;
        std::string Version;
        std::vector<std::string> Authors;
        PluginType Type{};
        int32_t MinApiVersion{};
        std::optional<int32_t> TargetApiVersion{};
        JS::Callback Main;
    };

    class Plugin
    {
    private:
        JSContext* _context = nullptr;
        std::string _path;
        PluginMetadata _metadata{};
        std::string _code;
        bool _hasLoaded{};
        bool _hasStarted{};
        bool _isStopping{};
        bool _metadataOnly{};

        std::string TryGetString(JSValue value, const char* property, const std::string& message) const;

    public:
        std::string_view GetPath() const
        {
            return _path;
        }

        JSContext* GetContext() const
        {
            return _context;
        }

        bool HasPath() const
        {
            return !_path.empty();
        }

        const PluginMetadata& GetMetadata() const
        {
            return _metadata;
        }

        JSValue SetMetadata(JSContext* ctx, JSValue* argv);

        const std::string& GetCode() const
        {
            return _code;
        }

        bool HasStarted() const
        {
            return _hasStarted;
        }

        bool IsStopping() const
        {
            return _isStopping;
        }

        bool IsLoaded() const
        {
            return _hasLoaded;
        }

        bool IsMetadataDiscovery() const
        {
            return _metadataOnly;
        }

        int32_t GetTargetAPIVersion() const;

        Plugin() = default;
        explicit Plugin(std::string_view path);
        Plugin(const Plugin&) = delete;
        Plugin(Plugin&&) = delete;

        void SetCode(std::string_view code);
        void Load();
        void LoadMetaData();
        void Start();
        void StopBegin();
        void StopEnd();

        void Unload();

        bool IsTransient() const;

    private:
        void LoadInternal(bool metadataOnly);
        void LoadCodeFromFile();

        static PluginType ParsePluginType(std::string_view type);
    };
} // namespace OpenRCT2::Scripting

#endif

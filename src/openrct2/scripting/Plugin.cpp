/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "Plugin.h"

    #include "../Context.h"
    #include "../Diagnostic.h"
    #include "../core/File.h"
    #include "ScriptEngine.h"

using namespace OpenRCT2::Scripting;

Plugin::Plugin(std::string_view path)
    : _path(path)
{
}

void Plugin::SetCode(std::string_view code)
{
    _code = code;
}

static JSValue registerPlugin(JSContext* ctx, JSValueConst thisVal, int argc, JSValueConst* argv)
{
    Plugin* plugin = static_cast<Plugin*>(JS_GetContextOpaque(ctx));
    return plugin->SetMetadata(ctx, argv);
}

void Plugin::Load()
{
    LoadInternal(false);
}

void Plugin::LoadMetaData()
{
    LoadInternal(true);
    // Unload the plugin now, metadata is kept
    Unload();
}

void Plugin::LoadInternal(bool metadataOnly)
{
    if (!_path.empty())
    {
        LoadCodeFromFile();
    }

    _metadataOnly = metadataOnly;

    auto& scriptEngine = OpenRCT2::GetContext()->GetScriptEngine();
    _context = scriptEngine.CreateContext();
    JS_SetContextOpaque(_context, this);

    JSValue registerFunc = JS_NewCFunction(_context, JS::CFuncExceptionWrapper<registerPlugin>, "registerPlugin", 1);
    JSValue glb = JS_GetGlobalObject(_context);
    JS_SetPropertyStr(_context, glb, "registerPlugin", registerFunc);
    JS_FreeValue(_context, glb);

    JSValue res = JS_Eval(_context, _code.c_str(), _code.length(), _path.c_str(), JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(res))
    {
        JSValue exceptionVal = JS_GetException(_context);
        std::string details = Stringify(_context, exceptionVal);
        JS_FreeValue(_context, exceptionVal);
        JS_FreeValue(_context, res);
        JS_FreeContext(_context);
        _context = nullptr;
        throw std::runtime_error("Failed to load plug-in script: " + _path + "\n" + details);
    }
    JS_FreeValue(_context, res);

    _hasLoaded = true;
}

void Plugin::Start()
{
    if (!_hasLoaded)
    {
        throw std::runtime_error("Plugin has not been loaded.");
    }

    const JSValue mainFunc = _metadata.Main.callback;
    if (!JS_IsFunction(_context, mainFunc))
    {
        throw std::runtime_error("No main function specified.");
    }

    _hasStarted = true;

    const JSValue res = JS_Call(_context, mainFunc, JS_UNDEFINED, 0, nullptr);
    if (JS_IsException(res))
    {
        JSValue exceptionVal = JS_GetException(_context);
        std::string details = Stringify(_context, exceptionVal);
        JS_FreeValue(_context, exceptionVal);
        JS_FreeValue(_context, res);
        throw std::runtime_error("[" + _metadata.Name + "]\n" + details);
    }
    JS_FreeValue(_context, res);
}

void Plugin::StopBegin()
{
    _isStopping = true;
}

void Plugin::StopEnd()
{
    _isStopping = false;
    _hasStarted = false;
}

void Plugin::Unload()
{
    if (_context != nullptr)
    {
        JS_FreeContext(_context);
        _context = nullptr;
    }

    // https://gcc.gnu.org/bugzilla/show_bug.cgi?id=105937, fixed in GCC13
    #if defined(__GNUC__) && !defined(__clang__)
        #pragma GCC diagnostic push
        #pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
    #endif
    _metadata.Main = {};
    #if defined(__GNUC__) && !defined(__clang__)
        #pragma GCC diagnostic pop
    #endif
    _hasLoaded = false;
}

void Plugin::LoadCodeFromFile()
{
    _code = File::ReadAllText(_path);
}

static PluginType parsePluginType(JSContext* ctx, std::string_view type)
{
    if (type == "local")
        return PluginType::local;
    if (type == "remote")
        return PluginType::remote;
    if (type == "intransient")
        return PluginType::intransient;
    throw JS::RangeException(ctx, "Unknown plugin type.");
}

JSValue Plugin::SetMetadata(JSContext* ctx, JSValueConst* argv)
{
    JS_UNPACK_OBJECT(obj, ctx, argv[0]);

    using namespace JS;

    PluginMetadata metadata{};

    metadata.Name = ToStdString(ctx, obj, "name");
    metadata.Version = ToStdString(ctx, obj, "version");
    metadata.Type = parsePluginType(ctx, ToStdString(ctx, obj, "type"));

    ScopedValue licence = GetPropertyStr(ctx, obj, "licence");
    int64_t licenceLen;
    if (!JS_IsString(licence.get()) || JS_GetLength(ctx, licence.get(), &licenceLen) < 0 || licenceLen == 0)
    {
        LOG_ERROR("Plugin %s does not specify a licence", _metadata.Name.c_str());
    }

    metadata.MinApiVersion = ToOptionalInt(ctx, obj, "minApiVersion").value_or(0);
    if (const auto targetApiVersion = ToOptionalInt(ctx, obj, "targetApiVersion"); targetApiVersion.has_value())
    {
        metadata.TargetApiVersion = targetApiVersion.value();
    }
    else
    {
        LOG_ERROR(
            u8"Plug-in “%s” does not specify a target API version or specifies it incorrectly. Emulating deprecated APIs.",
            metadata.Name.c_str());

        // If not specified, default to 33 since that is the API version from before 'targetAPIVersion' was introduced.
        metadata.TargetApiVersion = 33;
    }

    ScopedValue authors = GetPropertyStr(ctx, obj, "authors");
    if (JS_IsArray(authors.get()))
    {
        IterateArray(ctx, authors.get(), [&metadata](JSContext* ctx2, JSValueConst val) {
            metadata.Authors.emplace_back(JS::ToStdString(ctx2, val));
        });
    }
    else if (JS_IsString(authors.get()))
    {
        metadata.Authors = { ToStdString(ctx, authors.get()) };
    }

    metadata.Main = JS::ToCallback(ctx, obj, "main");
    _metadata = std::move(metadata);

    return JS_UNDEFINED;
}

int32_t Plugin::GetTargetAPIVersion() const
{
    return _metadata.TargetApiVersion;
}

bool Plugin::IsTransient() const
{
    return _metadata.Type != PluginType::intransient;
}

#endif

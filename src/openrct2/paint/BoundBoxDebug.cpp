/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "BoundBoxDebug.h"

#include "../interface/Viewport.h"
#include "Paint.h"

#include <algorithm>
#include <mutex>
#include <shared_mutex>
#include <string_view>

namespace OpenRCT2::BoundBoxDebug
{
    std::atomic<bool> gActive = false;

    // Viewport columns can be painted by several threads at once, while only the main thread changes the overrides.
    static std::shared_mutex _mutex;
    static std::vector<Override> _overrides;
    static std::optional<Key> _highlight;
    static std::atomic<int32_t> _numRecorders = 0;

    static thread_local Recorder* _recorder = nullptr;
    static thread_local uint8_t _direction = kNoDirection;

    static void updateActive()
    {
        std::shared_lock lock(_mutex);
        gActive = !_overrides.empty() || _highlight.has_value() || _numRecorders > 0;
    }

    static bool boxesEqual(const BoundBoxXYZ& a, const BoundBoxXYZ& b)
    {
        return a.offset == b.offset && a.length == b.length;
    }

    // The *Rotated functions swap X and Y for odd directions. Doing it again gives the original.
    static BoundBoxXYZ swapAxes(const BoundBoxXYZ& box, uint8_t direction)
    {
        if (direction == kNoDirection || !(direction & 1))
            return box;
        return { { box.offset.y, box.offset.x, box.offset.z }, { box.length.y, box.length.x, box.length.z } };
    }

    bool Key::operator==(const Key& rhs) const
    {
        return image == rhs.image && direction == rhs.direction && offset == rhs.offset && boxesEqual(box, rhs.box);
    }

    Recorder::Recorder()
        : _previous(_recorder)
    {
        _recorder = this;
        _numRecorders++;
        updateActive();
    }

    Recorder::~Recorder()
    {
        _recorder = _previous;
        _numRecorders--;
        updateActive();
    }

    const Record* Recorder::find(const PaintStruct* ps) const
    {
        auto it = std::find_if(records.begin(), records.end(), [ps](const Record& r) { return r.ps == ps; });
        return it == records.end() ? nullptr : &*it;
    }

    DirectionScope::DirectionScope(uint8_t direction)
        : _previous(_direction)
    {
        _direction = direction & 3;
    }

    DirectionScope::~DirectionScope()
    {
        _direction = _previous;
    }

    void setOverride(const Key& key, const BoundBoxXYZ& box, const std::source_location& source)
    {
        {
            std::unique_lock lock(_mutex);
            std::erase_if(_overrides, [&key](const Override& o) { return o.key == key; });
            if (!boxesEqual(key.box, box))
                _overrides.push_back({ key, box, source });
        }
        updateActive();
    }

    void removeOverride(const Key& key)
    {
        {
            std::unique_lock lock(_mutex);
            std::erase_if(_overrides, [&key](const Override& o) { return o.key == key; });
        }
        updateActive();
    }

    void clearOverrides()
    {
        {
            std::unique_lock lock(_mutex);
            _overrides.clear();
        }
        updateActive();
    }

    std::vector<Override> getOverrides()
    {
        std::shared_lock lock(_mutex);
        return _overrides;
    }

    void setHighlight(const std::optional<Key>& key)
    {
        {
            std::unique_lock lock(_mutex);
            _highlight = key;
        }
        updateActive();
    }

    bool isHighlighted(const PaintStruct& ps)
    {
        std::shared_lock lock(_mutex);
        return _highlight.has_value() && ps.image_id.GetIndex() == _highlight->image;
    }

    std::string toSourceCode(const BoundBoxXYZ& box)
    {
        const auto z = box.offset.z < 0 ? "height - " + std::to_string(-box.offset.z)
                                        : "height + " + std::to_string(box.offset.z);
        return "{ { " + std::to_string(box.offset.x) + ", " + std::to_string(box.offset.y) + ", " + z + " }, { "
            + std::to_string(box.length.x) + ", " + std::to_string(box.length.y) + ", " + std::to_string(box.length.z) + " } }";
    }

    std::string sourceName(const std::source_location& source)
    {
        std::string_view file = source.file_name();
        if (const auto slash = file.find_last_of("/\\"); slash != std::string_view::npos)
            file.remove_prefix(slash + 1);
        return std::string(file) + ":" + std::to_string(source.line());
    }

    std::string functionName(const std::source_location& source)
    {
        // What this contains depends on the compiler.
        std::string_view name = source.function_name();
        if (const auto bracket = name.find('('); bracket != std::string_view::npos)
            name = name.substr(0, bracket);
        if (const auto start = name.find_last_of(" :"); start != std::string_view::npos)
            name.remove_prefix(start + 1);
        return std::string(name);
    }

    std::string toSourceCode(const Override& entry)
    {
        std::string result = "// " + sourceName(entry.source);
        if (entry.key.direction != kNoDirection)
            result += ", direction " + std::to_string(entry.key.direction);
        result += "\n// was: " + toSourceCode(entry.key.box) + "\n" + toSourceCode(entry.box) + "\n";
        return result;
    }

    HookState beforeAdd(
        const PaintSession& session, ImageId image, const CoordsXYZ& offset, const BoundBoxXYZ& box,
        const std::source_location& source)
    {
        HookState state{ image, box, {} };
        const bool isEntity = session.InteractionType == ViewportInteractionItem::entity;

        auto& record = state.record;
        record.baseZ = offset.z;
        record.item = session.InteractionType;
        record.source = source;
        record.key.image = image.GetIndex();
        record.key.direction = _direction;
        record.key.box = swapAxes(box, _direction);
        record.key.box.offset.z -= offset.z;
        record.key.offset = (_direction != kNoDirection && (_direction & 1)) ? CoordsXY{ offset.y, offset.x }
                                                                             : CoordsXY{ offset };
        record.box = record.key.box;

        if (isEntity)
        {
            // The boxes of vehicles are shared by all rides, so these are never overridden.
            if (_recorder != nullptr && _recorder->entityImage.has_value())
                state.image = *_recorder->entityImage;
            return state;
        }

        std::shared_lock lock(_mutex);
        for (const auto& entry : _overrides)
        {
            if (entry.key == record.key)
            {
                record.box = entry.box;
                state.box = swapAxes(entry.box, _direction);
                state.box.offset.z += offset.z;
                break;
            }
        }
        return state;
    }

    void afterAdd(HookState& state, const PaintStruct* ps)
    {
        if (_recorder == nullptr || ps == nullptr)
            return;
        state.record.ps = ps;
        _recorder->records.push_back(state.record);
    }
} // namespace OpenRCT2::BoundBoxDebug

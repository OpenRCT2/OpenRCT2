/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "SupportDebug.h"

#include "../core/EnumUtils.hpp"
#include "../interface/Viewport.h"
#include "../world/tile_element/TileElement.h"
#include "../world/tile_element/TrackElement.h"
#include "BoundBoxDebug.h"
#include "Paint.h"
#include "support/MetalSupports.h"
#include "support/WoodenSupports.h"
#include "tile_element/Paint.TileElement.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <shared_mutex>

namespace OpenRCT2::SupportDebug
{
    static constexpr const char* kMetalTypeNames[] = {
        "tubes", "fork", "boxed", "stick", "thick", "truss", "tubesInverted", "boxedCoated",
    };
    static_assert(std::size(kMetalTypeNames) == kMetalSupportTypeCount);

    static constexpr const char* kMetalPlaceNames[] = {
        "topCorner",   "leftCorner",   "rightCorner",    "bottomCorner",    "centre",
        "topLeftSide", "topRightSide", "bottomLeftSide", "bottomRightSide",
    };

    static constexpr const char* kWoodenTypeNames[] = { "truss", "mine" };

    static constexpr const char* kWoodenSubTypeNames[] = {
        "neSw", "nwSe", "corner0", "corner1", "corner2", "corner3",
    };

    static constexpr const char* kTransitionNames[] = {
        "none",
        "flatToUp25Deg",
        "up25DegToFlat",
        "up25Deg",
        "up25DegToUp60Deg",
        "up60DegToUp25Deg",
        "up60Deg",
        "up25even",
        "flatToUp60Deg",
        "up60DegToFlat",
        "flatToUp25DegRailway",
        "up25DegToFlatRailway",
        "up25DegRailway",
        "scenery",
        "flatToUp60DegLongBaseSeq0",
        "flatToUp60DegLongBaseSeq1",
        "flatToUp60DegLongBaseSeq2",
        "flatToUp60DegLongBaseSeq3",
        "up60DegToFlatLongBaseSeq0",
        "up60DegToFlatLongBaseSeq1",
        "up60DegToFlatLongBaseSeq2",
        "up60DegToFlatLongBaseSeq3",
    };
    static_assert(std::size(kTransitionNames) == kWoodenSupportTransitionTypeCount + 1);

    struct Change
    {
        Key key;
        Support support{};
    };

    struct Addition
    {
        Part part{};
        Change change;
    };

    std::atomic<bool> gIsInUse = false;

    // Viewport columns can be painted by several threads at once, while only the main thread makes changes.
    static std::shared_mutex _mutex;
    static std::vector<Change> _changes;
    static std::vector<Addition> _additions;
    static uint16_t _lastAddition = 0;
    static std::optional<Key> _highlight;

    static thread_local Call* _currentCall = nullptr;

    static void updateInUse()
    {
        gIsInUse = !_changes.empty() || !_additions.empty() || _highlight.has_value();
    }

    bool Source::operator==(const Source& rhs) const
    {
        return addition == rhs.addition && location.line() == rhs.location.line() && location.column() == rhs.location.column()
            && std::strcmp(location.file_name(), rhs.location.file_name()) == 0;
    }

    bool Key::operator==(const Key& rhs) const
    {
        if (source.addition != 0 || rhs.source.addition != 0)
            return source.addition == rhs.source.addition;
        return support == rhs.support && source == rhs.source;
    }

    Call::Call(const PaintSession& session, const Support& original, int32_t originalHeight, const Source& source)
        : _record{ { source, original }, session.MapPosition, false }
        , _previous(_currentCall)
    {
        const auto* element = session.CurrentlyDrawnTileElement;
        const auto baseZ = element != nullptr ? element->getBaseZ() : 0;
        _record.key.support.height = originalHeight - baseZ;
        support = getSupport(_record.key);
        height = baseZ + support.height;
        _currentCall = this;

        std::shared_lock lock(_mutex);
        _isHighlighted = _highlight == _record.key;
    }

    Call::~Call()
    {
        _currentCall = _previous;
        if (auto* recorder = BoundBoxDebug::getRecorder(); recorder != nullptr)
            recorder->supports.push_back(_record);
    }

    ImageId Call::getImageTemplate(ImageId original) const
    {
        return _isHighlighted ? HighlightMarker : original;
    }

    std::optional<Key> Call::getCurrentKey()
    {
        return _currentCall != nullptr ? std::optional(_currentCall->_record.key) : std::nullopt;
    }

    void Call::setCurrentDrawn()
    {
        if (_currentCall != nullptr)
            _currentCall->_record.isDrawn = true;
    }

    static Change* findChange(const Key& key)
    {
        for (auto& addition : _additions)
        {
            if (addition.change.key == key)
                return &addition.change;
        }
        const auto it = std::find_if(_changes.begin(), _changes.end(), [&](const Change& c) { return c.key == key; });
        return it != _changes.end() ? &*it : nullptr;
    }

    Support getSupport(const Key& key)
    {
        std::shared_lock lock(_mutex);
        const auto* change = findChange(key);
        return change != nullptr ? change->support : key.support;
    }

    void setSupport(const Key& key, const Support& support)
    {
        std::unique_lock lock(_mutex);
        if (auto* change = findChange(key); change != nullptr)
            change->support = support;
        else
            _changes.push_back({ key, support });
        std::erase_if(_changes, [](const Change& c) { return c.support == c.key.support; });
        updateInUse();
    }

    void resetSupport(const Key& key)
    {
        std::unique_lock lock(_mutex);
        std::erase_if(_changes, [&](const Change& c) { return c.key == key; });
        std::erase_if(_additions, [&](const Addition& a) { return a.change.key == key; });
        updateInUse();
    }

    void resetAll()
    {
        std::unique_lock lock(_mutex);
        _changes.clear();
        _additions.clear();
        updateInUse();
    }

    void setHighlight(const std::optional<Key>& key)
    {
        std::unique_lock lock(_mutex);
        _highlight = key;
        updateInUse();
    }

    Key addSupport(const Part& part, const Support& support, const std::source_location& location)
    {
        std::unique_lock lock(_mutex);
        const Key key{ { location, false, ++_lastAddition }, support };
        _additions.push_back({ part, { key, support } });
        updateInUse();
        return key;
    }

    void paintAdditions(PaintSession& session, Direction direction, int32_t height, const TrackElement& trackElement)
    {
        const Part part{ trackElement.getRideType(), trackElement.isInverted(), trackElement.getTrackType(),
                         trackElement.getSequenceIndex() };
        std::vector<Key> keys;
        {
            std::shared_lock lock(_mutex);
            for (const auto& addition : _additions)
            {
                if (addition.part == part)
                    keys.push_back(addition.change.key);
            }
        }
        for (const auto& key : keys)
        {
            MetalASupportsPaintSetupRotated(
                session, static_cast<MetalSupportType>(key.support.type), static_cast<MetalSupportPlace>(key.support.place),
                direction, key.support.heightExtra, height + key.support.height, session.SupportColours, key.source);
        }
    }

    std::vector<Record> getSupports(const CoordsXY& tile, uint8_t rotation)
    {
        constexpr int32_t kSize = 8192;
        const auto centre = Translate3DTo2DWithZ(rotation, { tile, 0 });
        Drawing::RenderTarget rt;
        rt.x = centre.x - kSize / 2;
        rt.y = centre.y - kSize / 2;
        rt.width = kSize;
        rt.height = kSize;
        rt.cullingX = rt.x;
        rt.cullingY = rt.y;
        rt.cullingWidth = rt.width;
        rt.cullingHeight = rt.height;

        BoundBoxDebug::Recorder recorder;
        auto* session = PaintSessionAlloc(rt, {}, rotation);
        TileElementPaintSetup(*session, tile);
        PaintSessionFree(session);
        return recorder.supports;
    }

    std::span<const char* const> getTypeNames(Function function)
    {
        return isWooden(function) ? std::span<const char* const>(kWoodenTypeNames) : kMetalTypeNames;
    }

    std::span<const char* const> getPlaceNames(Function function)
    {
        return isWooden(function) ? std::span<const char* const>(kWoodenSubTypeNames) : kMetalPlaceNames;
    }

    std::span<const char* const> getTransitionNames()
    {
        return kTransitionNames;
    }

    static std::string getTypeCode(const Key& key, const Support& support)
    {
        const bool wooden = isWooden(support.function);
        if (support.type == key.support.type)
            return wooden ? "supportType.wooden" : "supportType.metal";
        return (wooden ? "WoodenSupportType::" : "MetalSupportType::")
            + std::string(getTypeNames(support.function)[support.type]);
    }

    std::string toSourceCode(const Key& key, const Support& support)
    {
        if (support.isHidden)
            return "// Remove this support";

        const auto type = getTypeCode(key, support);
        const auto z = support.height == 0 ? "height"
            : support.height < 0           ? "height - " + std::to_string(-support.height)
                                           : "height + " + std::to_string(support.height);
        const auto extra = std::to_string(support.heightExtra);
        const auto rotated = std::string(support.isRotated ? "Rotated" : "");

        if (support.function == Function::metalSideBySide)
        {
            return "DrawSupportsSideBySide(session, direction, " + z + ", session.SupportColours, " + type
                + (support.heightExtra != 0 ? ", " + extra : "") + ");";
        }

        const auto place = support.place < getPlaceNames(support.function).size()
            ? getPlaceNames(support.function)[support.place]
            : "none";
        if (!isWooden(support.function))
        {
            return (support.function == Function::metalA ? "MetalA" : "MetalB") + ("SupportsPaintSetup" + rotated)
                + "(session, " + type + ", MetalSupportPlace::" + place + ", " + (support.isRotated ? "direction, " : "")
                + extra + ", " + z + ", session.SupportColours);";
        }

        const auto direction = support.turn == 0 ? "direction" : "(direction + " + std::to_string(support.turn) + ") & 3";
        const auto transition = support.transition == EnumValue(WoodenSupportTransitionType::none)
            ? std::string()
            : ", WoodenSupportTransitionType::" + std::string(kTransitionNames[support.transition + 1]);
        return (support.function == Function::woodenA ? "WoodenA" : "WoodenB") + ("SupportsPaintSetup" + rotated) + "(session, "
            + type + ", WoodenSupportSubType::" + place + ", " + (support.isRotated ? direction + ", " : "") + z
            + ", session.SupportColours" + transition + (!support.isRotated && !transition.empty() ? ", " + direction : "")
            + ");";
    }

    std::string getChangesAsSourceCode()
    {
        std::shared_lock lock(_mutex);
        std::string result;
        for (const auto& [key, support] : _changes)
        {
            result += "// " + BoundBoxDebug::sourceName(key.source.location) + "\n";
            if (key.source.isTrackData)
                result += "// These values are in woodenSupports in the track element descriptor\n";
            result += "// was: " + toSourceCode(key, key.support) + "\n" + toSourceCode(key, support) + "\n\n";
        }
        for (const auto& [part, change] : _additions)
        {
            result += "// Add to " + BoundBoxDebug::functionName(change.key.source.location) + ", part "
                + std::to_string(part.sequence) + "\n" + toSourceCode(change.key, change.support) + "\n\n";
        }
        return result;
    }
} // namespace OpenRCT2::SupportDebug

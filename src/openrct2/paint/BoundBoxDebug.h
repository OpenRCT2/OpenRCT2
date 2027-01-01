/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../drawing/ImageId.hpp"
#include "../world/Location.hpp"
#include "Boundbox.h"
#include "SupportDebug.h"

#include <atomic>
#include <cstdint>
#include <optional>
#include <source_location>
#include <string>
#include <vector>

struct PaintSession;
struct PaintStruct;
enum class ViewportInteractionItem : uint8_t;

/**
 * Lets developers inspect and change paint bounding boxes while the game is running. Nothing in here does any work, apart
 * from one relaxed atomic load per sprite, until the debugger is activated.
 */
namespace OpenRCT2::BoundBoxDebug
{
    // Used when a sprite is not added through one of the *Rotated functions.
    constexpr uint8_t kNoDirection = 0xFF;

    /**
     * Identifies a sprite as written in the source code: before rotation, and with Z relative to the Z offset of the sprite.
     */
    struct Key
    {
        ImageIndex image{};
        uint8_t direction = kNoDirection;
        CoordsXY offset{};
        BoundBoxXYZ box{};

        bool operator==(const Key& rhs) const;
    };

    struct Record
    {
        const PaintStruct* ps{};
        Key key{};
        // The box in use, in the same space as Key::box. Differs from it if there is an override.
        BoundBoxXYZ box{};
        int32_t baseZ{};
        ViewportInteractionItem item{};
        std::source_location source{};
        std::optional<SupportDebug::Key> support;
    };

    struct Override
    {
        Key key{};
        BoundBoxXYZ box{};
        std::source_location source{};
    };

    /**
     * Collects every sprite that the current thread adds to a paint session for as long as it exists.
     */
    class Recorder
    {
    public:
        Recorder();
        ~Recorder();
        Recorder(const Recorder&) = delete;
        Recorder& operator=(const Recorder&) = delete;

        const Record* find(const PaintStruct* ps) const;

        std::vector<Record> records;
        std::vector<SupportDebug::Record> supports;
        // When set, used instead of the image of any entity. Allows vehicles to be painted without their object.
        std::optional<ImageId> entityImage;

    private:
        Recorder* _previous;
    };

    /** Tells the hooks which direction the *Rotated paint functions were called with. */
    class DirectionScope
    {
    public:
        explicit DirectionScope(uint8_t direction);
        ~DirectionScope();
        DirectionScope(const DirectionScope&) = delete;
        DirectionScope& operator=(const DirectionScope&) = delete;

    private:
        uint8_t _previous;
    };

    void setOverride(const Key& key, const BoundBoxXYZ& box, const std::source_location& source);
    void removeOverride(const Key& key);
    void clearOverrides();
    std::vector<Override> getOverrides();

    /** The recorder of the current thread, if any. */
    Recorder* getRecorder();

    void setHighlight(const std::optional<Key>& key);
    bool isHighlighted(ImageIndex image);

    /** Formats a box the way it is written in the paint functions, e.g. "{ { 0, 6, height + 0 }, { 32, 20, 3 } }". */
    std::string toSourceCode(const BoundBoxXYZ& box);
    std::string toSourceCode(const Override& entry);
    /** The file and line. */
    std::string sourceName(const std::source_location& source);

    /** The name of the function, without its return type, namespaces and parameters. */
    std::string functionName(const std::source_location& source);

    extern std::atomic<bool> gActive;

    [[nodiscard]] inline bool isActive()
    {
        return gActive.load(std::memory_order_relaxed);
    }

    // Hooks for Paint.cpp.
    struct HookState
    {
        ImageId image;
        BoundBoxXYZ box;
        Record record;
    };
    HookState beforeAdd(
        const PaintSession& session, ImageId image, const CoordsXYZ& offset, const BoundBoxXYZ& box,
        const std::source_location& source);
    void afterAdd(HookState& state, const PaintStruct* ps);
} // namespace OpenRCT2::BoundBoxDebug

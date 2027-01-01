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

#include <atomic>
#include <cstdint>
#include <optional>
#include <source_location>
#include <span>
#include <string>
#include <vector>

struct PaintSession;

namespace OpenRCT2
{
    enum class TrackElemType : uint16_t;
    struct TrackElement;
} // namespace OpenRCT2

namespace OpenRCT2::BoundBoxDebug
{
    extern std::atomic<bool> gActive;
}

/**
 * Changes the supports of rides while the game is running, without touching the park.
 */
namespace OpenRCT2::SupportDebug
{
    enum class Function : uint8_t
    {
        metalA,
        metalB,
        metalSideBySide,
        woodenA,
        woodenB,
    };

    constexpr bool isWooden(Function function)
    {
        return function == Function::woodenA || function == Function::woodenB;
    }

    /** The place in the code that a support comes from. */
    struct Source
    {
        std::source_location location;
        // Whether the values are not in the call itself, but in the track element descriptor.
        bool isTrackData = false;
        // Set for supports that were added with addSupport.
        uint16_t addition = 0;

        constexpr Source(const std::source_location& _location, bool _isTrackData = false, uint16_t _addition = 0)
            : location(_location)
            , isTrackData(_isTrackData)
            , addition(_addition)
        {
        }

        bool operator==(const Source& rhs) const;
    };

    /** The values that a support function is called with. */
    struct Support
    {
        Function function{};
        // Whether the function turns the support along with the track.
        bool isRotated{};
        uint8_t type{};
        // MetalSupportPlace or WoodenSupportSubType.
        uint8_t place{};
        // Relative to the height of the track element.
        int32_t height{};
        // For metal supports only.
        int32_t heightExtra{};
        // WoodenSupportTransitionType, and the number of turns to add to the direction. For wooden supports only.
        uint8_t transition = 255;
        uint8_t turn{};
        bool isHidden{};

        bool operator==(const Support& rhs) const = default;
    };

    /** Identifies a support by where it is in the code and the values that it has there. */
    struct Key
    {
        Source source;
        Support support{};

        bool operator==(const Key& rhs) const;
    };

    struct Record
    {
        Key key;
        CoordsXY tile{};
        bool isDrawn{};
    };

    /** A part of a track piece that supports can be added to. */
    struct Part
    {
        uint16_t rideType{};
        bool isInverted{};
        TrackElemType trackType{};
        uint8_t sequence{};

        bool operator==(const Part& rhs) const = default;
    };

    /** Applies the changes to a support for as long as it is being painted. */
    class Call
    {
    public:
        Call(const PaintSession& session, const Support& support, int32_t height, const Source& source);
        ~Call();
        Call(const Call&) = delete;
        Call& operator=(const Call&) = delete;

        Support support;
        int32_t height{};

        /** Gives the support another colour while it is selected in the editor. */
        ImageId getImageTemplate(ImageId original) const;

        static std::optional<Key> getCurrentKey();
        static void setCurrentDrawn();

    private:
        Record _record;
        Call* _previous;
        bool _isHighlighted{};
    };

    // Set while there are changes or a highlighted support.
    extern std::atomic<bool> gIsInUse;

    [[nodiscard]] inline bool isActive()
    {
        return gIsInUse.load(std::memory_order_relaxed) || BoundBoxDebug::gActive.load(std::memory_order_relaxed);
    }

    Support getSupport(const Key& key);
    void setSupport(const Key& key, const Support& support);
    /** Undoes the changes to a support, or removes it if it was added. */
    void resetSupport(const Key& key);
    void resetAll();

    void setHighlight(const std::optional<Key>& key);

    Key addSupport(const Part& part, const Support& support, const std::source_location& location);
    void paintAdditions(PaintSession& session, Direction direction, int32_t height, const TrackElement& trackElement);

    /** Lists the supports on a tile, including the ones that are not drawn. */
    std::vector<Record> getSupports(const CoordsXY& tile, uint8_t rotation);

    std::span<const char* const> getTypeNames(Function function);
    std::span<const char* const> getPlaceNames(Function function);
    /** Starts with 'none', so each name is one further than its value. */
    std::span<const char* const> getTransitionNames();

    std::string toSourceCode(const Key& key, const Support& support);
    /** Every change, with the file and line that it comes from. */
    std::string getChangesAsSourceCode();
} // namespace OpenRCT2::SupportDebug

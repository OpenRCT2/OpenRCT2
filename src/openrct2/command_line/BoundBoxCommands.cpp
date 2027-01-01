/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "../Context.h"
#include "../OpenRCT2.h"
#include "../PlatformEnvironment.h"
#include "../SpriteIds.h"
#include "../core/Console.hpp"
#include "../core/File.h"
#include "../core/Imaging.h"
#include "../core/Path.hpp"
#include "../core/String.hpp"
#include "../drawing/Drawing.Sprite.h"
#include "../paint/BoundBoxScan.h"
#include "../ride/Ride.h"
#include "../ride/RideData.h"
#include "../ride/TrackData.h"
#include "../ride/TrackStyle.h"
#include "../ride/ted/TrackElementDescriptor.h"
#include "CommandLine.hpp"
#include "ExitCode.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <set>
#include <tuple>

using namespace OpenRCT2::CommandLine;

namespace OpenRCT2
{
    static std::string _ride;
    static std::string _baseline;
    static std::string _saveBaseline;
    static std::string _render;
    static int32_t _pieceId = -1;
    static int32_t _drawOrder = -1;
    static bool _suggest = false;
    static bool _allRotations = false;
    static bool _includeBrief = false;

    // clang-format off
    static constexpr CommandLineOptionDefinition kScanOptions[]
    {
        { CMDLINE_TYPE_STRING,  &_ride,         kNAC, "ride",          "only scan this ride type, e.g. single_rail_rc" },
        { CMDLINE_TYPE_INTEGER, &_pieceId,      kNAC, "piece",         "only scan the track piece with this number" },
        { CMDLINE_TYPE_INTEGER, &_drawOrder,    kNAC, "draw-order",    "the drawOrder of the vehicle to test with, instead of the usual one for each ride type" },
        { CMDLINE_TYPE_STRING,  &_baseline,     kNAC, "baseline",      "only scan pieces that are not in this file, or painted differently" },
        { CMDLINE_TYPE_STRING,  &_saveBaseline, kNAC, "save-baseline", "write all sprites and their boxes to this file, without scanning" },
        { CMDLINE_TYPE_STRING,  &_render,       kNAC, "render",        "save a picture of each problem to this folder: right order on the left, order in the game on the right" },
        { CMDLINE_TYPE_SWITCH,  &_suggest,      kNAC, "suggest",       "look for better boxes (slow)" },
        { CMDLINE_TYPE_SWITCH,  &_allRotations, kNAC, "all-rotations", "scan every viewport rotation instead of only the first" },
        { CMDLINE_TYPE_SWITCH,  &_includeBrief, kNAC, "include-brief", "also list sprites that are only wrong for an instant" },
        kOptionTableEnd
    };

    static ExitCode HandleScan(CommandLineArgEnumerator* argEnumerator);

    const CommandLineCommand CommandLine::kBoundBoxCommands[]
    {
        DefineCommand("scan", "", kScanOptions, HandleScan),
        kCommandTableEnd
    };
    // clang-format on

    static std::string describe(const BoundBoxScan::Piece& piece)
    {
        return std::string(GetRideTypeDescriptor(piece.rideType).Name) + (piece.inverted ? " (inverted)" : "") + ", piece "
            + std::to_string(EnumValue(piece.type)) + ", direction " + std::to_string(piece.direction);
    }

    /** One line for each sprite. Leaves out the image number, because adding sprites changes the ones after it. */
    static std::string getFingerprint(
        const BoundBoxScan::Piece& piece, const std::vector<BoundBoxScan::SpriteResult>& sprites, bool perPiece)
    {
        std::vector<std::string> lines;
        for (const auto& sprite : sprites)
        {
            const auto* g1 = GfxGetG1Element(sprite.record.key.image);
            auto line = describe(piece) + ", part " + std::to_string(sprite.sequence) + ", sprite "
                + std::to_string(sprite.index) + ": " + BoundBoxDebug::toSourceCode(sprite.record.key.box);
            if (g1 != nullptr)
            {
                line += " " + std::to_string(g1->width) + "x" + std::to_string(g1->height) + " " + std::to_string(g1->xOffset)
                    + "," + std::to_string(g1->yOffset);
            }
            lines.push_back(std::move(line));
        }
        std::sort(lines.begin(), lines.end());
        std::string result;
        for (const auto& line : lines)
            result += line + (perPiece ? "|" : "\n");
        return result;
    }

    static std::vector<BoundBoxScan::Piece> getPieces()
    {
        std::vector<BoundBoxScan::Piece> result;
        std::set<std::tuple<TrackStyle, uint8_t, bool>> seen;
        for (ride_type_t rideType = 0; rideType < RIDE_TYPE_COUNT; rideType++)
        {
            const auto& rtd = GetRideTypeDescriptor(rideType);
            if (!_ride.empty() && rtd.Name != _ride)
                continue;
            for (const bool inverted : { false, true })
            {
                if (inverted && !rtd.flags.has(RtdFlag::hasInvertedVariant))
                    continue;
                const auto drawer = getTrackDrawerEntry(rtd, inverted);
                if (drawer.trackStyle == TrackStyle::null
                    || !seen.emplace(drawer.trackStyle, drawer.supportType.generic, inverted).second)
                    continue;
                RideTrackGroups groups;
                drawer.GetAvailableTrackGroups(groups);
                for (uint16_t type = 0; type < EnumValue(TrackElemType::count); type++)
                {
                    const auto trackType = static_cast<TrackElemType>(type);
                    if (_pieceId >= 0 && type != _pieceId)
                        continue;
                    const auto group = TrackMetadata::GetTrackElementDescriptor(trackType).definition.group;
                    if (!groups.get(EnumValue(group)))
                        continue;
                    for (uint8_t direction = 0; direction < kNumOrthogonalDirections; direction++)
                    {
                        BoundBoxScan::Piece piece{
                            rideType,
                            trackType,
                            inverted,
                            direction,
                            0,
                            _drawOrder >= 0 ? static_cast<uint8_t>(_drawOrder & 15) : BoundBoxScan::getDefaultDrawOrder(rideType, inverted)
                        };
                        if (BoundBoxScan::canScan(piece))
                            result.push_back(piece);
                    }
                }
            }
        }
        return result;
    }

    static ExitCode HandleScan(CommandLineArgEnumerator* argEnumerator)
    {
        gOpenRCT2Headless = true;
        const auto context = CreateContext();
        const auto& env = context->GetPlatformEnvironment();
        if (File::Exists(env.FindFile(DirBase::rct2, DirId::data, u8"g1.dat")))
            GfxLoadG1(env);
        else
            Console::WriteLine("There is no g1.dat, so original track pieces are skipped.");
        GfxLoadG2PalettesFontsTracks();
        if (GfxGetG1Element(SPR_TRACKS_BEGIN) == nullptr)
        {
            Console::Error::WriteLine("Unable to load tracks.dat. Build the 'graphics' target first.");
            return ExitCode::fail;
        }

        const auto pieces = getPieces();
        if (pieces.empty())
        {
            Console::Error::WriteLine("There are no track pieces to scan.");
            return ExitCode::fail;
        }

        if (!_saveBaseline.empty())
        {
            std::ofstream file(_saveBaseline);
            for (const auto& piece : pieces)
                file << getFingerprint(piece, BoundBoxScan::getSprites(piece), false);
            if (!file)
            {
                Console::Error::WriteLine("Unable to write %s", _saveBaseline.c_str());
                return ExitCode::fail;
            }
            Console::WriteLine("Saved %zu pieces to %s", pieces.size(), _saveBaseline.c_str());
            return ExitCode::ok;
        }

        std::set<std::string> baseline;
        if (!_baseline.empty())
        {
            std::ifstream file(_baseline);
            if (!file)
            {
                Console::Error::WriteLine("Unable to read %s", _baseline.c_str());
                return ExitCode::fail;
            }
            std::string line;
            while (std::getline(file, line))
                baseline.insert(line);
        }

        size_t numScanned = 0;
        size_t numSprites = 0;
        size_t numKnown = 0;
        size_t numBrief = 0;
        size_t numBad = 0;
        std::set<std::string> locations;
        for (auto piece : pieces)
        {
            if (!_baseline.empty())
            {
                const auto fingerprint = getFingerprint(piece, BoundBoxScan::getSprites(piece), true);
                bool isNew = false;
                for (size_t start = 0; start < fingerprint.size();)
                {
                    const auto end = fingerprint.find('|', start);
                    isNew = isNew || !baseline.contains(fingerprint.substr(start, end - start));
                    start = end + 1;
                }
                if (!isNew)
                    continue;
            }

            for (uint8_t rotation = 0; rotation < (_allRotations ? kNumOrthogonalDirections : 1); rotation++)
            {
                piece.rotation = rotation;
                if (!BoundBoxScan::canScan(piece))
                    continue;
                numScanned++;
                for (const auto& sprite : BoundBoxScan::scan(piece))
                {
                    numSprites++;
                    numKnown += sprite.numKnown > 0 ? 1 : 0;
                    if (sprite.numWrong == 0)
                        continue;
                    if (sprite.isBrief())
                    {
                        numBrief++;
                        if (!_includeBrief)
                            continue;
                    }
                    numBad++;
                    const auto& record = sprite.record;
                    const auto location = BoundBoxDebug::sourceName(record.source);
                    locations.insert(location);
                    Console::WriteLine(
                        "%s (%s)\n  %s, part %u, sprite %u, view %u: %s", location.c_str(),
                        BoundBoxDebug::functionName(record.source).c_str(), describe(piece).c_str(), sprite.sequence,
                        sprite.index, rotation, BoundBoxDebug::toSourceCode(record.key.box).c_str());
                    Console::WriteLine(
                        "  train wrongly in front at %d and wrongly behind at %d of %d positions (between %d and %d), %d "
                        "flickers",
                        sprite.numWronglyInFront, sprite.numWronglyBehind, sprite.numKnown, sprite.firstWrongStep,
                        sprite.lastWrongStep, sprite.numFlickers);
                    if (!_render.empty())
                    {
                        const auto name = BoundBoxDebug::functionName(record.source) + "-"
                            + std::to_string(record.source.line()) + "-" + std::to_string(EnumValue(piece.type)) + "-"
                            + std::to_string(piece.direction) + "-" + std::to_string(rotation) + ".png";
                        const auto step = sprite.wrongSteps[sprite.wrongSteps.size() / 2];
                        const auto image = BoundBoxScan::render(piece, record.key, step);
                        Imaging::WriteToFile(Path::Combine(_render, name), ImageView(image));
                    }
                    if (_suggest)
                    {
                        const auto suggestion = BoundBoxScan::suggest(piece, record.key);
                        if (suggestion.has_value())
                        {
                            Console::WriteLine(
                                "  try %s: wrong at %d positions instead of %d",
                                BoundBoxDebug::toSourceCode(suggestion->box).c_str(), suggestion->numWrongAfter,
                                suggestion->numWrongBefore);
                        }
                        else
                        {
                            Console::WriteLine("  no better box found, the sprite may have to be split");
                        }
                    }
                }
            }
        }
        Console::WriteLine(
            "Scanned %zu pieces with %zu sprites, of which %zu can be judged. Found %zu suspicious sprites in %zu places in "
            "the "
            "code, and %zu that are only wrong for an instant.",
            numScanned, numSprites, numKnown, numBad, locations.size(), numBrief);
        return ExitCode::ok;
    }
} // namespace OpenRCT2

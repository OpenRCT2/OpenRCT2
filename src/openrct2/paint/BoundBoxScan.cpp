/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "BoundBoxScan.h"

#include "../SpriteIds.h"
#include "../core/Numerics.hpp"
#include "../drawing/Drawing.Sprite.h"
#include "../drawing/ImageImporter.h"
#include "../drawing/RenderTarget.h"
#include "../interface/Viewport.h"
#include "../ride/CarEntry.h"
#include "../ride/Ride.h"
#include "../ride/RideData.h"
#include "../ride/Track.h"
#include "../ride/TrackData.h"
#include "../ride/TrackStyle.h"
#include "../ride/Vehicle.h"
#include "../ride/VehicleSubpositionData.h"
#include "../ride/ted/TrackElementDescriptor.h"
#include "../world/tile_element/TileElement.h"
#include "../world/tile_element/TrackElement.h"
#include "Paint.h"
#include "tile_element/Paint.TileElement.h"
#include "track/Segment.h"
#include "vehicle/VehiclePaint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <set>
#include <unordered_map>

using namespace OpenRCT2::Drawing;
using namespace OpenRCT2::Numerics;
using namespace OpenRCT2::TrackMetadata;

namespace OpenRCT2::BoundBoxScan
{
    // Far enough from the edges for any piece.
    static constexpr CoordsXYZ kOrigin = { 64 * 32, 64 * 32, 512 };
    // Overlaps smaller than this are not noticeable.
    static constexpr int32_t kMinOverlapPixels = 6;
    // Size of the stand-in car, slightly smaller than a typical one so that it does not touch what a real one would not.
    static constexpr int32_t kCarRadiusX = 11;
    static constexpr int32_t kCarRadiusY = 9;
    // Distance from the track to the middle of the car, along the direction that is up for its riders.
    static constexpr double kCarCentre = 7;
    // Trains that hang from their track are at least this far above the base of a piece, others are close to it.
    static constexpr int32_t kMinHangingHeight = 20;
    // How far along the piece track still counts as what the car is on, and from where it is another part of the piece. Track
    // in between is just ahead of or behind the car, where both orders can look right.
    static constexpr int32_t kOwnTrackSteps = 8;
    static constexpr int32_t kOtherTrackSteps = 40;
    static constexpr ImageIndex kCarImage = SPR_TEMP_PARK_PREVIEW;

    struct Vec3
    {
        double x{}, y{}, z{};

        Vec3 operator+(const Vec3& o) const
        {
            return { x + o.x, y + o.y, z + o.z };
        }
        Vec3 operator*(double f) const
        {
            return { x * f, y * f, z * f };
        }
        double dot(const Vec3& o) const
        {
            return x * o.x + y * o.y + z * o.z;
        }
    };

    struct Step
    {
        CoordsXYZ pos{};
        uint8_t yaw{};
        VehiclePitch pitch{};
        VehicleRoll roll{};
        // Direction from the track to the car. Has no value where the orientation is not known.
        std::optional<Vec3> up;
        ScreenCoordsXY trackOnScreen{};
        ScreenCoordsXY carOnScreen{};
        // Closeness to the viewer.
        int32_t depth{};
    };

    struct Mask
    {
        int32_t left{}, top{}, width{}, height{};
        std::vector<PaletteIndex> pixels;

        bool get(int32_t x, int32_t y) const
        {
            x -= left;
            y -= top;
            return x >= 0 && y >= 0 && x < width && y < height
                && pixels[static_cast<size_t>(y) * width + x] != PaletteIndex::transparent;
        }
    };

    struct PaintedSprite
    {
        BoundBoxDebug::Record record{};
        uint8_t sequence{};
        uint8_t index{};
        ScreenCoordsXY screenPos{};
        const Mask* mask{};
    };

    static const Mask& getMask(ImageIndex image)
    {
        static std::unordered_map<ImageIndex, Mask> cache;
        auto [it, inserted] = cache.try_emplace(image);
        auto& mask = it->second;
        if (!inserted)
            return mask;

        const auto* g1 = GfxGetG1Element(image);
        if (g1 == nullptr || g1->width <= 0 || g1->height <= 0)
            return mask;

        mask.left = g1->xOffset;
        mask.top = g1->yOffset;
        mask.width = g1->width;
        mask.height = g1->height;
        mask.pixels.resize(static_cast<size_t>(mask.width) * mask.height);

        RenderTarget rt;
        rt.bits = mask.pixels.data();
        rt.x = mask.left;
        rt.y = mask.top;
        rt.width = mask.width;
        rt.height = mask.height;
        rt.cullingX = rt.x;
        rt.cullingY = rt.y;
        rt.cullingWidth = rt.width;
        rt.cullingHeight = rt.height;
        GfxDrawSpriteSoftware(rt, ImageId(image), { 0, 0 });
        return mask;
    }

    static std::optional<double> getPitchAngle(VehiclePitch pitch)
    {
        switch (pitch)
        {
            case VehiclePitch::flat:
                return 0;
            case VehiclePitch::up8:
            case VehiclePitch::upHalfHelixLarge:
            case VehiclePitch::upHalfHelixSmall:
            case VehiclePitch::upQuarterHelix:
                return 8;
            case VehiclePitch::down8:
            case VehiclePitch::downHalfHelixLarge:
            case VehiclePitch::downHalfHelixSmall:
            case VehiclePitch::downQuarterHelix:
                return -8;
            case VehiclePitch::up12:
                return 12;
            case VehiclePitch::up16:
                return 16;
            case VehiclePitch::up25:
                return 25;
            case VehiclePitch::up42:
                return 42;
            case VehiclePitch::up50:
                return 50;
            case VehiclePitch::up60:
                return 60;
            case VehiclePitch::up75:
                return 75;
            case VehiclePitch::up90:
                return 90;
            case VehiclePitch::up105:
                return 105;
            case VehiclePitch::up120:
                return 120;
            case VehiclePitch::up135:
                return 135;
            case VehiclePitch::up150:
                return 150;
            case VehiclePitch::up165:
                return 165;
            case VehiclePitch::inverted:
                return 180;
            case VehiclePitch::down12:
                return -12;
            case VehiclePitch::down16:
                return -16;
            case VehiclePitch::down25:
                return -25;
            case VehiclePitch::down42:
                return -42;
            case VehiclePitch::down50:
                return -50;
            case VehiclePitch::down60:
                return -60;
            case VehiclePitch::down75:
                return -75;
            case VehiclePitch::down90:
                return -90;
            case VehiclePitch::down105:
                return -105;
            case VehiclePitch::down120:
                return -120;
            case VehiclePitch::down135:
                return -135;
            case VehiclePitch::down150:
                return -150;
            case VehiclePitch::down165:
                return -165;
            default:
                return std::nullopt;
        }
    }

    // Positive is to the right.
    static std::optional<double> getRollAngle(VehicleRoll roll)
    {
        switch (roll)
        {
            case VehicleRoll::unbanked:
                return 0;
            case VehicleRoll::left22:
                return -22.5;
            case VehicleRoll::left45:
                return -45;
            case VehicleRoll::left67:
                return -67.5;
            case VehicleRoll::left90:
                return -90;
            case VehicleRoll::left112:
                return -112.5;
            case VehicleRoll::left135:
                return -135;
            case VehicleRoll::left157:
                return -157.5;
            case VehicleRoll::right22:
                return 22.5;
            case VehicleRoll::right45:
                return 45;
            case VehicleRoll::right67:
                return 67.5;
            case VehicleRoll::right90:
                return 90;
            case VehicleRoll::right112:
                return 112.5;
            case VehicleRoll::right135:
                return 135;
            case VehicleRoll::right157:
                return 157.5;
            default:
                return std::nullopt;
        }
    }

    static bool isCorkscrew(VehiclePitch pitch)
    {
        return pitch >= VehiclePitch::corkscrewUpRight0 && pitch <= VehiclePitch::corkscrewDownRight4;
    }

    static std::optional<Vec3> getUp(const VehicleInfo* info, int32_t count, int32_t index)
    {
        const auto& move = info[index];
        if (isCorkscrew(move.pitch))
        {
            // The sprites do not say how far the car has rolled, but it always leans towards the inside of the curve.
            constexpr int32_t kSpan = 20;
            if (count <= kSpan * 2)
                return std::nullopt;
            index = std::clamp(index, kSpan, count - kSpan - 1);
            const auto& a = info[index - kSpan];
            const auto& middle = info[index];
            const auto& b = info[index + kSpan];
            // One unit of Z is shorter than one of X or Y.
            Vec3 curve = { static_cast<double>(a.x + b.x - 2 * middle.x), static_cast<double>(a.y + b.y - 2 * middle.y),
                           (a.z + b.z - 2 * middle.z) * 0.816 };
            const auto length = std::sqrt(curve.dot(curve));
            if (length < 6)
                return std::nullopt;
            return curve * (1 / length);
        }

        const auto pitch = getPitchAngle(move.pitch);
        const auto roll = getRollAngle(move.roll);
        if (!pitch.has_value() || !roll.has_value())
            return std::nullopt;

        constexpr auto kDegrees = std::numbers::pi / 180;
        const auto yaw = move.yaw * std::numbers::pi / 16;
        const Vec3 forward = { -std::cos(yaw), std::sin(yaw), 0 };
        const Vec3 right = { std::sin(yaw), std::cos(yaw), 0 };
        const auto pitched = forward * -std::sin(*pitch * kDegrees) + Vec3{ 0, 0, std::cos(*pitch * kDegrees) };
        return pitched * std::cos(*roll * kDegrees) + right * std::sin(*roll * kDegrees);
    }

    static ScreenCoordsXY project(const CoordsXYZ& pos, uint8_t rotation)
    {
        return Translate3DTo2DWithZ(rotation, pos);
    }

    static CoordsXYZ offsetBy(const CoordsXYZ& pos, const Vec3& direction, double distance)
    {
        return { pos.x + static_cast<int32_t>(std::lround(direction.x * distance)),
                 pos.y + static_cast<int32_t>(std::lround(direction.y * distance)),
                 pos.z + static_cast<int32_t>(std::lround(direction.z * distance / 0.816)) };
    }

    // The unit vector that points at the viewer.
    static Vec3 getViewVector(uint8_t rotation)
    {
        const auto v = CoordsXY{ 1000, 1000 }.rotate((4 - rotation) & 3);
        const auto f = std::cos(std::numbers::pi / 6) / std::numbers::sqrt2 / 1000;
        return { v.x * f, v.y * f, 0.5 };
    }

    /**
     * Holds everything about a piece that does not depend on the boxes.
     */
    class Scene
    {
    public:
        explicit Scene(const Piece& piece)
            : _piece(piece)
            , _ted(GetTrackElementDescriptor(piece.type))
            , _rtd(GetRideTypeDescriptor(piece.rideType))
            , _elementDirection((piece.direction - piece.rotation) & 3)
            , _isHanging(piece.inverted || _rtd.Heights.VehicleZOffset >= kMinHangingHeight)
            , _extraHeight(piece.inverted ? 16 : 0)
            , _session(std::make_unique<PaintSession>())
            , _ride(std::make_unique<Ride>())
        {
            std::fill(std::begin(_session->Quadrants), std::end(_session->Quadrants), nullptr);
            _ride->type = piece.rideType;

            for (auto& group : _carEntry.spriteGroups)
                group = { 0, Entity::Yaw::SpritePrecision::sprites32 };
            _carEntry.baseNumFrames = 1;
            _carEntry.drawOrder = piece.drawOrder;
            _carEntry.effectVisual = EffectVisual::unknown1;

            initSequences();
            initSteps();
        }

        const std::vector<Step>& steps() const
        {
            return _steps;
        }

        /** Paints and sorts the piece. Returns the sprites in the order in which they are drawn, or an empty list. */
        struct Frame
        {
            std::vector<PaintedSprite> sprites;
            // Position of the car in the list above.
            std::optional<size_t> car;
            std::optional<PaintStructBoundBox> carBounds;
        };

        Frame paint(const Step* step, const ScreenRect& area)
        {
            BoundBoxDebug::Recorder recorder;
            recorder.entityImage = ImageId(kCarImage);
            beginSession(area);

            std::vector<std::pair<size_t, uint8_t>> firstRecord;
            bool carPainted = step == nullptr;
            for (const auto& sequence : _sequences)
            {
                // Vehicles are painted right after the elements of the tile that they are on.
                firstRecord.emplace_back(recorder.records.size(), sequence.index);
                paintSequence(sequence);
                if (!carPainted && step->pos.toTileStart() == sequence.pos.toTileStart() && isLastOnTile(sequence))
                {
                    firstRecord.emplace_back(recorder.records.size(), uint8_t{ 0 });
                    paintCar(*step);
                    carPainted = true;
                }
            }
            if (!carPainted)
            {
                firstRecord.emplace_back(recorder.records.size(), uint8_t{ 0 });
                paintCar(*step);
            }
            PaintSessionArrange(*_session);

            Frame frame;
            const auto add = [&](const PaintStruct* ps) {
                const auto* record = recorder.find(ps);
                if (record == nullptr)
                    return;
                const auto recordIndex = static_cast<size_t>(record - recorder.records.data());
                auto it = std::upper_bound(
                    firstRecord.begin(), firstRecord.end(), recordIndex,
                    [](size_t value, const auto& entry) { return value < entry.first; });
                --it;
                if (record->item == ViewportInteractionItem::entity)
                {
                    if (!frame.car.has_value())
                    {
                        frame.car = frame.sprites.size();
                        frame.carBounds = ps->Bounds;
                    }
                    return;
                }
                frame.sprites.push_back({ *record, it->second, static_cast<uint8_t>(recordIndex - it->first), ps->ScreenPos,
                                          &getMask(record->key.image) });
            };
            for (const auto* ps = _session->PaintHead; ps != nullptr; ps = ps->NextQuadrantEntry)
            {
                for (const auto* child = ps; child != nullptr; child = child->Children)
                    add(child);
            }
            endSession();
            return frame;
        }

        int32_t countOverlap(const PaintedSprite& sprite, const Step& step) const
        {
            int32_t count = 0;
            for (int32_t y = -kCarRadiusY; y <= kCarRadiusY; y++)
            {
                for (int32_t x = -kCarRadiusX; x <= kCarRadiusX; x++)
                {
                    if (!isInsideCar(x, y))
                        continue;
                    const auto pos = step.carOnScreen + ScreenCoordsXY{ x, y } - sprite.screenPos;
                    if (sprite.mask->get(pos.x, pos.y))
                        count++;
                }
            }
            return count;
        }

        /** Works out on which side of a sprite the car should be. */
        Order getExpectedOrder(const PaintedSprite& sprite, size_t stepIndex)
        {
            const auto& step = _steps[stepIndex];
            // Without the orientation it is not known where the car is relative to the track.
            if (!step.up.has_value())
                return Order::unknown;
            const auto& section = getSection(sprite);

            int32_t votesFront = 0;
            int32_t votesBehind = 0;
            for (const auto other : section)
            {
                const auto& point = _steps[other];
                const auto diff = point.trackOnScreen - step.carOnScreen;
                if (std::abs(diff.x) > kCarRadiusX || std::abs(diff.y) > kCarRadiusY)
                    continue;

                const auto apart = std::abs(static_cast<int32_t>(other) - static_cast<int32_t>(stepIndex));
                if (apart <= kOwnTrackSteps)
                {
                    // The track that the car is on: depends on whether the viewer sees the top or the bottom of the car.
                    const auto facing = step.up->dot(getViewVector(_piece.rotation)) * (_isHanging ? -1 : 1);
                    if (facing > 0.3)
                        votesFront++;
                    else if (facing < -0.3)
                        votesBehind++;
                    else
                        return Order::unknown;
                }
                else if (apart >= kOtherTrackSteps)
                {
                    // Another part of the piece, such as the other side of a loop.
                    const auto depth = point.depth - step.depth;
                    if (depth < -24)
                        votesFront++;
                    else if (depth > 24)
                        votesBehind++;
                    else
                        return Order::unknown;
                }
            }
            if (votesFront > 0 && votesBehind == 0)
                return Order::trainInFront;
            if (votesBehind > 0 && votesFront == 0)
                return Order::trainBehind;
            return Order::unknown;
        }

        /** The area around the car, split the way viewports are, as each column is sorted on its own. */
        static std::vector<ScreenRect> getColumns(const Step& step)
        {
            std::vector<ScreenRect> result;
            for (auto x = floor2(step.carOnScreen.x - kCarRadiusX, 32); x <= step.carOnScreen.x + kCarRadiusX; x += 32)
                result.push_back({ { x, step.carOnScreen.y - 256 }, { x + 32, step.carOnScreen.y + 256 } });
            return result;
        }

        static bool isInsideCar(int32_t x, int32_t y)
        {
            return x * x * kCarRadiusY * kCarRadiusY + y * y * kCarRadiusX * kCarRadiusX
                <= kCarRadiusX * kCarRadiusX * kCarRadiusY * kCarRadiusY;
        }

        ScreenRect getFullArea() const
        {
            const auto centre = project(kOrigin, _piece.rotation);
            return { centre - ScreenCoordsXY{ 512, 512 }, centre + ScreenCoordsXY{ 512, 512 } };
        }

    private:
        struct Sequence
        {
            uint8_t index{};
            CoordsXYZ pos{};
        };

        Piece _piece;
        const TrackElementDescriptor& _ted;
        const RideTypeDescriptor& _rtd;
        uint8_t _elementDirection;
        // Whether the train is below the track instead of on top of it.
        bool _isHanging;
        // Rides with two kinds of track have the inverted one a bit higher.
        int32_t _extraHeight;
        std::unique_ptr<PaintSession> _session;
        std::unique_ptr<Ride> _ride;
        CarEntry _carEntry{};
        std::vector<Sequence> _sequences;
        std::vector<Step> _steps;
        std::vector<std::pair<BoundBoxDebug::Key, std::vector<size_t>>> _sections;

        void initSequences()
        {
            for (uint8_t i = 0; i < _ted.sequenceData.numSequences; i++)
            {
                const auto& clearance = _ted.sequenceData.sequences[i].clearance;
                const auto offset = CoordsXY{ clearance.x, clearance.y }.rotate(_elementDirection);
                _sequences.push_back({ i, kOrigin + CoordsXYZ{ offset, clearance.z } });
            }
            // Viewports go through the tiles from back to front.
            const auto distance = [this](const Sequence& s) {
                const auto rotated = CoordsXY{ s.pos }.rotate(_piece.rotation);
                return std::pair(rotated.x + rotated.y, rotated.y);
            };
            std::stable_sort(_sequences.begin(), _sequences.end(), [&](const Sequence& a, const Sequence& b) {
                return distance(a) < distance(b);
            });
        }

        bool isLastOnTile(const Sequence& sequence) const
        {
            const auto last = std::find_if(_sequences.rbegin(), _sequences.rend(), [&](const Sequence& s) {
                return s.pos.x == sequence.pos.x && s.pos.y == sequence.pos.y;
            });
            return last->index == sequence.index;
        }

        void initSteps()
        {
            const auto count = VehicleGetMoveInfoSize(VehicleTrackSubposition::standard, _piece.type, _elementDirection);
            if (count == 0)
                return;
            const auto typeAndDirection = (EnumValue(_piece.type) << 2) | _elementDirection;
            const auto* info = gTrackVehicleInfo[EnumValue(VehicleTrackSubposition::standard)][typeAndDirection]->info;
            const auto view = CoordsXY{ 1, 1 }.rotate((4 - _piece.rotation) & 3);

            // Positions are relative to where the train enters the piece, which is at the top of pieces that go down.
            const auto startHeight = _ted.coordinates.zBegin + _rtd.Heights.VehicleZOffset + _extraHeight;

            for (int32_t i = 0; i < count; i++)
            {
                Step step;
                step.pos = kOrigin + CoordsXYZ{ info[i].x, info[i].y, info[i].z + startHeight };
                step.yaw = info[i].yaw;
                step.pitch = info[i].pitch;
                step.roll = info[i].roll;
                step.up = getUp(info, count, i);
                step.trackOnScreen = project(step.pos, _piece.rotation);
                step.carOnScreen = project(
                    offsetBy(step.pos, step.up.value_or(Vec3{ 0, 0, 1 }), _isHanging ? -kCarCentre : kCarCentre),
                    _piece.rotation);
                step.depth = step.pos.x * view.x + step.pos.y * view.y + step.pos.z;
                _steps.push_back(step);
            }
        }

        /** Finds out which part of the track a sprite shows. */
        const std::vector<size_t>& getSection(const PaintedSprite& sprite)
        {
            for (const auto& [key, section] : _sections)
            {
                if (key == sprite.record.key)
                    return section;
            }

            constexpr int32_t kReach = 3;
            const auto& pos = std::find_if(_sequences.begin(), _sequences.end(), [&](const Sequence& s) {
                                  return s.index == sprite.sequence;
                              })->pos;
            std::vector<size_t> onTile;
            std::vector<size_t> anywhere;
            for (size_t i = 0; i < _steps.size(); i++)
            {
                const auto at = _steps[i].trackOnScreen - sprite.screenPos;
                int32_t hits = 0;
                for (int32_t y = -kReach; y <= kReach; y++)
                    for (int32_t x = -kReach; x <= kReach; x++)
                        hits += sprite.mask->get(at.x + x, at.y + y) ? 1 : 0;
                if (hits < 6)
                    continue;
                anywhere.push_back(i);
                if (_steps[i].pos.toTileStart() == pos.toTileStart())
                    onTile.push_back(i);
            }
            // Sprites can show track that is on another tile, but only if there is none on their own.
            _sections.emplace_back(sprite.record.key, onTile.empty() ? std::move(anywhere) : std::move(onTile));
            return _sections.back().second;
        }

        void beginSession(const ScreenRect& area)
        {
            auto& s = *_session;
            s.rt = {};
            s.rt.x = area.getLeft();
            s.rt.y = area.getTop();
            s.rt.width = area.getWidth();
            s.rt.height = area.getHeight();
            s.rt.cullingX = s.rt.x;
            s.rt.cullingY = s.rt.y;
            s.rt.cullingWidth = s.rt.width;
            s.rt.cullingHeight = s.rt.height;
            s.ViewFlags = {};
            s.QuadrantBackIndex = std::numeric_limits<uint32_t>::max();
            s.QuadrantFrontIndex = 0;
            s.Flags = 0;
            s.CurrentRotation = _piece.rotation;
            s.PaintHead = nullptr;
            s.LastPS = nullptr;
            s.LastAttachedPS = nullptr;
            s.PSStringHead = nullptr;
            s.LastPSString = nullptr;
            s.WoodenSupportsPrependTo = nullptr;
            s.CurrentlyDrawnEntity = nullptr;
            s.CurrentlyDrawnTileElement = nullptr;
            s.Surface = nullptr;
            s.SelectedElement = nullptr;
            s.PathElementOnSameHeight = nullptr;
            s.TrackElementOnSameHeight = nullptr;
            s.TrackColours = ImageId(0, Colour::black);
            s.SupportColours = ImageId(0, Colour::black);
        }

        void endSession()
        {
            auto& s = *_session;
            if (s.QuadrantBackIndex <= s.QuadrantFrontIndex)
            {
                std::fill(
                    std::begin(s.Quadrants) + s.QuadrantBackIndex, std::begin(s.Quadrants) + s.QuadrantFrontIndex + 1, nullptr);
            }
            s.paintEntries.clear();
        }

        void paintSequence(const Sequence& sequence)
        {
            auto& s = *_session;
            PaintUtilSetSegmentSupportHeight(s, kSegmentsAll, 0xFFFF, 0);
            PaintUtilForceSetGeneralSupportHeight(s, -1, 0);
            s.WaterHeight = 0xFFFF;
            s.LeftTunnels.clear();
            s.RightTunnels.clear();
            s.VerticalTunnelHeight = 0xFF;
            s.MapPosition = sequence.pos;
            s.SpritePosition = sequence.pos;
            if (_piece.rotation == 1 || _piece.rotation == 2)
                s.SpritePosition.x += kCoordsXYStep;
            if (_piece.rotation == 2 || _piece.rotation == 3)
                s.SpritePosition.y += kCoordsXYStep;
            s.InteractionType = ViewportInteractionItem::ride;

            TileElement element{};
            element.setType(TileElementType::track);
            element.setDirection(_elementDirection);
            element.setBaseZ(sequence.pos.z);
            auto* track = element.asTrack();
            track->setTrackType(_piece.type);
            track->setRideType(_piece.rideType);
            track->setSequenceIndex(sequence.index);
            track->setInverted(_piece.inverted);
            s.CurrentlyDrawnTileElement = &element;

            const auto drawer = getTrackDrawerEntry(_rtd, _piece.inverted, trackTypeIsCovered(_piece.type));
            const auto paint = GetTrackPaintFunction(drawer.trackStyle, uncoverTrackType(_piece.type));
            paint(s, *_ride, sequence.index, _piece.direction, sequence.pos.z, *track, drawer.supportType);
            s.CurrentlyDrawnTileElement = nullptr;
        }

        void paintCar(const Step& step)
        {
            // Only the size of the image is used, to decide in which columns the car is.
            G1Element image{};
            const auto offset = step.carOnScreen - step.trackOnScreen;
            image.width = kCarRadiusX * 2 + 1;
            image.height = kCarRadiusY * 2 + 1;
            image.xOffset = offset.x - kCarRadiusX;
            image.yOffset = offset.y - kCarRadiusY;
            GfxSetG1Element(kCarImage, &image);

            Vehicle vehicle{};
            vehicle.pitch = step.pitch;
            vehicle.roll = step.roll;
            vehicle.orientation = step.yaw;

            auto& s = *_session;
            s.SpritePosition = step.pos;
            s.InteractionType = ViewportInteractionItem::entity;
            s.CurrentlyDrawnEntity = &vehicle;
            const auto imageDirection = ((_piece.rotation << 3) + step.yaw) & 0x1F;
            VehicleVisualDefault(s, imageDirection, step.pos.z, &vehicle, &_carEntry);
            s.CurrentlyDrawnEntity = nullptr;
        }
    };

    bool canScan(const Piece& piece)
    {
        if (piece.type >= TrackElemType::count || piece.type == TrackElemType::maze || trackTypeIsStation(piece.type))
            return false;
        const auto& rtd = GetRideTypeDescriptor(piece.rideType);
        if (rtd.Category != RideCategory::rollerCoaster)
            return false;
        if (piece.inverted && !rtd.flags.has(RtdFlag::hasInvertedVariant))
            return false;
        const auto elementDirection = (piece.direction - piece.rotation) & 3;
        return VehicleGetMoveInfoSize(VehicleTrackSubposition::standard, piece.type, elementDirection) > 0;
    }

    static std::vector<SpriteResult> getSpritesInScene(Scene& scene)
    {
        std::vector<SpriteResult> results;
        for (const auto& sprite : scene.paint(nullptr, scene.getFullArea()).sprites)
        {
            SpriteResult result;
            result.record = sprite.record;
            result.sequence = sprite.sequence;
            result.index = sprite.index;
            results.push_back(std::move(result));
        }
        return results;
    }

    std::vector<SpriteResult> getSprites(const Piece& piece)
    {
        if (!canScan(piece))
            return {};
        Scene scene(piece);
        return getSpritesInScene(scene);
    }

    static std::vector<SpriteResult> scanScene(Scene& scene, const std::vector<Rule>& rules)
    {
        auto results = getSpritesInScene(scene);
        // The previous order of each sprite, for finding flickering.
        struct History
        {
            Order actual{};
            Order expected{};
        };
        std::vector<History> history(results.size());

        for (size_t stepIndex = 0; stepIndex < scene.steps().size(); stepIndex++)
        {
            const auto& step = scene.steps()[stepIndex];
            std::vector<bool> isWrong(results.size());
            std::vector<History> current(results.size());
            for (const auto& column : Scene::getColumns(step))
            {
                const auto frame = scene.paint(&step, column);
                if (!frame.car.has_value())
                    continue;
                for (size_t i = 0; i < frame.sprites.size(); i++)
                {
                    const auto& sprite = frame.sprites[i];
                    const auto it = std::find_if(results.begin(), results.end(), [&](const SpriteResult& r) {
                        return r.sequence == sprite.sequence && r.record.key == sprite.record.key;
                    });
                    if (it == results.end() || scene.countOverlap(sprite, step) < kMinOverlapPixels)
                        continue;

                    const auto index = static_cast<size_t>(it - results.begin());
                    auto expected = scene.getExpectedOrder(sprite, stepIndex);
                    for (const auto& rule : rules)
                    {
                        if (rule.key == sprite.record.key)
                            expected = rule.order;
                    }
                    const auto actual = i < *frame.car ? Order::trainInFront : Order::trainBehind;
                    current[index].expected = expected;
                    if (current[index].actual == Order::unknown || actual != expected)
                        current[index].actual = actual;
                    if (expected != Order::unknown && actual != expected)
                        isWrong[index] = true;
                }
            }

            for (size_t i = 0; i < results.size(); i++)
            {
                auto& result = results[i];
                if (current[i].actual == Order::unknown)
                    continue;
                result.numOverlaps++;
                if (current[i].expected != Order::unknown)
                    result.numKnown++;
                if (isWrong[i])
                {
                    result.numWrong++;
                    if (current[i].actual == Order::trainInFront)
                        result.numWronglyInFront++;
                    else
                        result.numWronglyBehind++;
                    if (result.firstWrongStep < 0)
                        result.firstWrongStep = static_cast<int32_t>(stepIndex);
                    result.lastWrongStep = static_cast<int32_t>(stepIndex);
                    result.wrongSteps.push_back(static_cast<int32_t>(stepIndex));
                }
                if (history[i].actual != Order::unknown && history[i].actual != current[i].actual
                    && history[i].expected == current[i].expected && current[i].expected != Order::unknown)
                {
                    result.numFlickers++;
                }
                history[i] = current[i];
            }
        }
        return results;
    }

    std::vector<SpriteResult> scan(const Piece& piece, const std::vector<Rule>& rules)
    {
        if (!canScan(piece))
            return {};
        Scene scene(piece);
        return scanScene(scene, rules);
    }

    static std::vector<BoundBoxXYZ> getCandidates(const BoundBoxXYZ& original, int32_t spriteHeight)
    {
        std::vector<BoundBoxXYZ> result;
        const auto add = [&](CoordsXYZ offset, CoordsXYZ length) { result.push_back({ offset, length }); };

        // The same box moved up or down.
        for (int32_t z = -16; z <= spriteHeight + 32; z += 4)
            add({ original.offset.x, original.offset.y, z }, original.length);
        // Moved sideways.
        for (int32_t d = -32; d <= 32; d += 4)
        {
            add({ original.offset.x + d, original.offset.y, original.offset.z }, original.length);
            add({ original.offset.x, original.offset.y + d, original.offset.z }, original.length);
        }
        // The shapes that are commonly used for track: lying flat, or standing upright along one of the edges.
        for (int32_t z = 0; z <= spriteHeight + 32; z += 4)
        {
            add({ 0, 6, z }, { 32, 20, 3 });
            add({ 6, 0, z }, { 20, 32, 3 });
            add({ 0, 0, z }, { 32, 32, 3 });
        }
        for (const auto height : { 26, 64, 119 })
        {
            for (const auto d : { 0, 4, 8, 16, 24, 27, 30, 31 })
            {
                add({ 0, d, 0 }, { 32, 1, height });
                add({ d, 0, 0 }, { 1, 32, height });
            }
        }
        return result;
    }

    static int32_t getDifference(const BoundBoxXYZ& a, const BoundBoxXYZ& b)
    {
        const auto o = a.offset - b.offset;
        const auto l = a.length - b.length;
        return std::abs(o.x) + std::abs(o.y) + std::abs(o.z) + std::abs(l.x) + std::abs(l.y) + std::abs(l.z);
    }

    std::optional<Suggestion> suggest(const Piece& piece, const BoundBoxDebug::Key& key, const std::vector<Rule>& rules)
    {
        if (!canScan(piece))
            return std::nullopt;

        // The box in use now, which may be one that was already changed.
        std::optional<BoundBoxXYZ> existing;
        for (const auto& entry : BoundBoxDebug::getOverrides())
        {
            if (entry.key == key)
                existing = entry.box;
        }
        const auto current = existing.value_or(key.box);

        Scene scene(piece);
        struct Score
        {
            int32_t own{};
            int32_t others{};
        };
        const auto getScore = [&]() {
            Score score;
            for (const auto& result : scanScene(scene, rules))
                (result.record.key == key ? score.own : score.others) += result.numWrong;
            return score;
        };

        const auto before = getScore();
        if (before.own == 0)
            return std::nullopt;

        auto candidates = getCandidates(current, 96);
        std::stable_sort(candidates.begin(), candidates.end(), [&](const BoundBoxXYZ& a, const BoundBoxXYZ& b) {
            return getDifference(a, current) < getDifference(b, current);
        });

        // Track against track matters too: a train passing by must not be fixed by breaking the piece itself.
        const auto getTrackOrder = [&]() {
            std::vector<PaintedSprite> order = scene.paint(nullptr, scene.getFullArea()).sprites;
            return order;
        };
        const auto overlaps = [](const PaintedSprite& a, const PaintedSprite& b) {
            int32_t count = 0;
            for (int32_t y = 0; y < a.mask->height; y++)
            {
                for (int32_t x = 0; x < a.mask->width; x++)
                {
                    const auto px = a.mask->left + x;
                    const auto py = a.mask->top + y;
                    const auto d = a.screenPos - b.screenPos;
                    if (a.mask->get(px, py) && b.mask->get(px + d.x, py + d.y) && ++count >= kMinOverlapPixels)
                        return true;
                }
            }
            return false;
        };
        struct Neighbour
        {
            BoundBoxDebug::Key key;
            uint8_t sequence;
            bool drawnBefore;
        };
        std::vector<Neighbour> neighbours;
        {
            const auto order = getTrackOrder();
            for (size_t i = 0; i < order.size(); i++)
            {
                if (!(order[i].record.key == key))
                    continue;
                for (size_t j = 0; j < order.size(); j++)
                {
                    if (i != j && overlaps(order[i], order[j]))
                        neighbours.push_back({ order[j].record.key, order[j].sequence, j < i });
                }
                break;
            }
        }
        const auto keepsTrackOrder = [&]() {
            const auto order = getTrackOrder();
            const auto own = std::find_if(
                order.begin(), order.end(), [&](const PaintedSprite& s) { return s.record.key == key; });
            if (own == order.end())
                return false;
            return std::all_of(neighbours.begin(), neighbours.end(), [&](const Neighbour& n) {
                const auto it = std::find_if(order.begin(), order.end(), [&](const PaintedSprite& s) {
                    return s.record.key == n.key && s.sequence == n.sequence;
                });
                return it == order.end() || (it < own) == n.drawnBefore;
            });
        };

        std::optional<Suggestion> best;
        for (const auto& candidate : candidates)
        {
            if (getDifference(candidate, current) == 0)
                continue;
            BoundBoxDebug::setOverride(key, candidate, std::source_location::current());
            if (!keepsTrackOrder())
                continue;
            const auto score = getScore();
            if (score.others > before.others || score.own >= before.own)
                continue;
            if (!best.has_value() || score.own < best->numWrongAfter)
                best = Suggestion{ candidate, before.own, score.own };
            if (score.own == 0)
                break;
        }

        if (existing.has_value())
            BoundBoxDebug::setOverride(key, *existing, std::source_location::current());
        else
            BoundBoxDebug::removeOverride(key);
        return best;
    }

    Image render(const Piece& piece, const BoundBoxDebug::Key& key, int32_t stepIndex)
    {
        constexpr int32_t kSize = 192;
        constexpr int32_t kScale = 2;
        constexpr auto kCarColour = static_cast<PaletteIndex>(62);
        constexpr auto kCarEdgeColour = static_cast<PaletteIndex>(10);
        constexpr auto kSpriteColour = static_cast<PaletteIndex>(171);

        Image image;
        image.Width = kSize * kScale * 2;
        image.Height = kSize * kScale;
        image.Depth = 8;
        image.Stride = image.Width;
        image.Palette = kStandardPalette;
        image.Pixels.resize(static_cast<size_t>(image.Stride) * image.Height);

        Scene scene(piece);
        if (stepIndex < 0 || static_cast<size_t>(stepIndex) >= scene.steps().size())
            return image;
        const auto& step = scene.steps()[stepIndex];
        const auto topLeft = step.carOnScreen - ScreenCoordsXY{ kSize / 2, kSize / 2 };
        const auto frame = scene.paint(&step, scene.getFullArea());

        const auto plot = [&](int32_t panel, int32_t x, int32_t y, PaletteIndex colour) {
            x -= topLeft.x;
            y -= topLeft.y;
            if (x < 0 || y < 0 || x >= kSize || y >= kSize)
                return;
            for (int32_t i = 0; i < kScale * kScale; i++)
            {
                const auto px = (panel * kSize + x) * kScale + i % kScale;
                const auto py = y * kScale + i / kScale;
                image.Pixels[static_cast<size_t>(py) * image.Stride + px] = static_cast<uint8_t>(colour);
            }
        };
        const auto drawCar = [&](int32_t panel) {
            for (int32_t y = -kCarRadiusY; y <= kCarRadiusY; y++)
            {
                for (int32_t x = -kCarRadiusX; x <= kCarRadiusX; x++)
                {
                    if (!Scene::isInsideCar(x, y))
                        continue;
                    const bool isEdge = !Scene::isInsideCar(x - 1, y) || !Scene::isInsideCar(x + 1, y)
                        || !Scene::isInsideCar(x, y - 1) || !Scene::isInsideCar(x, y + 1);
                    plot(panel, step.carOnScreen.x + x, step.carOnScreen.y + y, isEdge ? kCarEdgeColour : kCarColour);
                }
            }
        };
        const auto drawSprite = [&](int32_t panel, const PaintedSprite& sprite) {
            const auto& mask = *sprite.mask;
            for (int32_t y = mask.top; y < mask.top + mask.height; y++)
            {
                for (int32_t x = mask.left; x < mask.left + mask.width; x++)
                {
                    if (!mask.get(x, y))
                        continue;
                    const auto colour = mask.pixels[static_cast<size_t>(y - mask.top) * mask.width + x - mask.left];
                    // Leave some of the shading visible.
                    const bool tint = sprite.record.key == key && ((x + y) & 1);
                    plot(panel, sprite.screenPos.x + x, sprite.screenPos.y + y, tint ? kSpriteColour : colour);
                }
            }
        };

        // In the correct picture the car only changes places with the given sprite.
        auto expected = Order::unknown;
        for (const auto& sprite : frame.sprites)
        {
            if (sprite.record.key == key)
                expected = scene.getExpectedOrder(sprite, stepIndex);
        }
        for (int32_t panel = 0; panel < 2; panel++)
        {
            for (size_t i = 0; i <= frame.sprites.size(); i++)
            {
                if (frame.car == i)
                    drawCar(panel);
                if (i == frame.sprites.size())
                    break;
                drawSprite(panel, frame.sprites[i]);
                if (panel == 0 && expected == Order::trainInFront && frame.sprites[i].record.key == key && i >= frame.car)
                    drawCar(panel);
            }
            if (panel == 0 && expected == Order::trainBehind)
            {
                for (const auto& sprite : frame.sprites)
                {
                    if (sprite.record.key == key)
                        drawSprite(panel, sprite);
                }
            }
        }
        return image;
    }

    std::vector<PickedSprite> pick(const Viewport& viewport, const ScreenCoordsXY& screenCoords)
    {
        // Always look at full size, so that sprites are not simplified.
        const auto offset = screenCoords - viewport.pos;
        const auto pos = viewport.viewPos + ScreenCoordsXY{ viewport.zoom.ApplyTo(offset.x), viewport.zoom.ApplyTo(offset.y) };
        RenderTarget rt;
        rt.x = pos.x;
        rt.y = pos.y;
        rt.width = 1;
        rt.height = 1;
        rt.cullingX = rt.x;
        rt.cullingY = rt.y;
        rt.cullingWidth = rt.width;
        rt.cullingHeight = rt.height;

        std::vector<PickedSprite> result;
        BoundBoxDebug::Recorder recorder;
        auto* session = PaintSessionAlloc(rt, viewport.flags, viewport.rotation);
        PaintSessionGenerate(*session);
        PaintSessionArrange(*session);

        const auto add = [&](const PaintStruct& ps) {
            const auto* record = recorder.find(&ps);
            const auto at = pos - ps.ScreenPos;
            if (record == nullptr || !getMask(ps.image_id.GetIndex()).get(at.x, at.y))
                return;

            PickedSprite picked{ *record, std::nullopt, 0 };
            if (ps.InteractionItem == ViewportInteractionItem::ride && ps.Element != nullptr
                && ps.Element->getType() == TileElementType::track)
            {
                const auto* track = ps.Element->asTrack();
                Piece piece{ track->getRideType(), track->getTrackType(),
                             track->isInverted(),  ps.Element->getDirectionWithOffset(viewport.rotation),
                             viewport.rotation,    getDefaultDrawOrder(track->getRideType()) };
                const auto* ride = GetRide(track->getRideIndex());
                const auto* rideEntry = ride != nullptr ? ride->getRideEntry() : nullptr;
                if (rideEntry != nullptr)
                    piece.drawOrder = rideEntry->Cars[rideEntry->DefaultCar].drawOrder;
                if (canScan(piece))
                    picked.piece = piece;
                picked.sequence = track->getSequenceIndex();
            }
            result.push_back(std::move(picked));
        };
        for (const auto* ps = session->PaintHead; ps != nullptr; ps = ps->NextQuadrantEntry)
        {
            for (const auto* child = ps; child != nullptr; child = child->Children)
                add(*child);
        }
        PaintSessionFree(session);
        std::reverse(result.begin(), result.end());
        return result;
    }

    uint8_t getDefaultDrawOrder(ride_type_t rideType)
    {
        switch (rideType)
        {
            case RIDE_TYPE_TWISTER_ROLLER_COASTER:
            case RIDE_TYPE_HYPER_TWISTER:
            case RIDE_TYPE_SINGLE_RAIL_ROLLER_COASTER:
                return 8;
            case RIDE_TYPE_STAND_UP_ROLLER_COASTER:
            case RIDE_TYPE_VERTICAL_DROP_ROLLER_COASTER:
                return 7;
            case RIDE_TYPE_LIM_LAUNCHED_ROLLER_COASTER:
            case RIDE_TYPE_HYPERCOASTER:
                return 9;
            case RIDE_TYPE_FLYING_ROLLER_COASTER:
            case RIDE_TYPE_LAY_DOWN_ROLLER_COASTER:
                return 6;
            default:
                return 5;
        }
    }
} // namespace OpenRCT2::BoundBoxScan

/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "SpatialScene.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <openrct2/SpriteIds.h>
#include <openrct2/drawing/Drawing.Sprite.h>
#include <openrct2/drawing/Drawing.h>
#include <openrct2/drawing/FilterPaletteIds.h>
#include <openrct2/drawing/Palette.h>
#include <openrct2/drawing/RenderTarget.h>
#include <openrct2/interface/Viewport.h>
#include <openrct2/paint/Paint.h>
#include <openrct2/world/Map.h>
#include <openrct2/world/tile_element/SurfaceElement.h>
#include <openrct2/world/tile_element/TileElement.h>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace OpenRCT2::Ui::Spatial
{
    using namespace OpenRCT2::Drawing;

    namespace
    {
        // The least a card's plane may face the camera (the cosine between them); 1-unit slopes rising towards the
        // camera face it by 0.23, steep ones by 0
        constexpr double kMinFacing = 0.2;
        constexpr int32_t kMaxSpriteSize = 1024;

        // ---------- The game's projection in 3D ----------

        struct Vec3
        {
            double x, y, z;
        };
        constexpr Vec3 operator+(Vec3 a, Vec3 b)
        {
            return { a.x + b.x, a.y + b.y, a.z + b.z };
        }
        constexpr Vec3 operator-(Vec3 a, Vec3 b)
        {
            return { a.x - b.x, a.y - b.y, a.z - b.z };
        }
        constexpr Vec3 operator*(Vec3 a, double s)
        {
            return { a.x * s, a.y * s, a.z * s };
        }
        constexpr double Dot(Vec3 a, Vec3 b)
        {
            return a.x * b.x + a.y * b.y + a.z * b.z;
        }
        constexpr Vec3 Cross(Vec3 a, Vec3 b)
        {
            return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
        }

        // Screen x = rotated y - x and screen y = (rotated x + y) / 2 - z is an orthographic camera 30° above the
        // ground, where a unit of height is sqrt(2/3) of a unit across. x right, y up, z towards the game's camera.
        constexpr double kInvSqrt2 = 0.70710678118654752;
        constexpr double kCos30 = 0.86602540378443865;
        constexpr double kSin30 = 0.5;
        constexpr double kHeightScale = 0.81649658092772603;
        constexpr Vec3 kTowardsCamera = { 0, kSin30, kCos30 };

        constexpr void Rotate(double& x, double& y, uint8_t rotation)
        {
            const double ox = x, oy = y;
            switch (rotation & 3)
            {
                case 1:
                    x = oy;
                    y = -ox;
                    break;
                case 2:
                    x = -ox;
                    y = -oy;
                    break;
                case 3:
                    x = -oy;
                    y = ox;
                    break;
                default:
                    break;
            }
        }

        Vec3 WorldTo3D(double x, double y, double z, uint8_t rotation)
        {
            Rotate(x, y, rotation);
            return { (y - x) * kInvSqrt2, z * kHeightScale, (x + y) * kInvSqrt2 };
        }

        // The point a view position's ray passes through in the plane of the screen
        constexpr Vec3 RayBase(double sx, double sy)
        {
            return { sx * kInvSqrt2, -sy * kInvSqrt2 * kCos30, sy * kInvSqrt2 * kSin30 };
        }

        struct Plane
        {
            Vec3 normal;
            double distance;
        };

        // The depth where a view position's ray meets the plane (its base has depth 0)
        double DepthOn(const Plane& plane, double sx, double sy)
        {
            const Vec3 base = RayBase(sx, sy);
            return (plane.distance - Dot(plane.normal, base)) / Dot(plane.normal, kTowardsCamera);
        }

        // The depth of the ground at a height (game z units) under a view y
        double GroundDepth(double groundHeight, double viewY)
        {
            return DepthOn({ { 0, 1, 0 }, groundHeight * kHeightScale }, 0, viewY);
        }

        uint64_t Bits(ImageId image)
        {
            uint64_t bits;
            static_assert(sizeof(bits) == sizeof(image));
            std::memcpy(&bits, &image, sizeof(bits));
            return bits;
        }

        // ---------- The sprites ----------

        // The sprite cache starts over past this many bytes of sprites, before a recording
        constexpr size_t kCacheBytes = 16 * 1024 * 1024;

        struct SpriteKey
        {
            uint64_t image;
            uint64_t colour; // a masked image's colour image
            bool operator==(const SpriteKey&) const = default;
        };

        struct SpriteKeyHash
        {
            size_t operator()(const SpriteKey& key) const
            {
                return std::hash<uint64_t>{}(key.image) ^ (std::hash<uint64_t>{}(key.colour) * 0x9E3779B97F4A7C15ull);
            }
        };

        // An image as drawn, coloured, so palette animation plays: palette indices, 0 transparent
        struct SpriteEntry
        {
            std::vector<uint8_t> pixels;
            uint16_t width = 0, height = 0;
            bool visible = false; // has pixels
            bool blended = false;
            bool blendSource = false;
            uint32_t remap = 0, remapSize = 0;
            ImageIndex index = kImageIndexUndefined, colourIndex = kImageIndexUndefined; // the images drawn
            // Scrolling text (IsRedrawn): its pixels when last drawn, and the recording that last compared them
            size_t content = 0;
            uint32_t checked = 0;
        };

        // Scrolling text's images are redrawn in place as it scrolls (ScrollingText::draw), so the same image is new
        // pixels from frame to frame
        bool IsRedrawn(ImageIndex index)
        {
            return index >= SPR_SCROLLING_TEXT_START && index < SPR_SCROLLING_TEXT_END;
        }

        size_t Content(const G1Element& g1)
        {
            if (g1.flags.has(G1Flag::hasRLECompression))
                return 0;
            const std::string_view bytes(
                reinterpret_cast<const char*>(g1.offset), static_cast<size_t>(g1.width) * static_cast<size_t>(g1.height));
            return std::hash<std::string_view>{}(bytes);
        }

        // The identity map, and a palette map as the game stores it (G1 palette elements: one map a row)
        void AppendMap(std::vector<uint8_t>& bytes, const uint8_t* map, size_t length)
        {
            for (size_t i = 0; i < 256; i++)
                bytes.push_back(map != nullptr && i < length ? map[i] : static_cast<uint8_t>(i));
        }

    } // namespace

    struct SceneRecorder::Impl
    {
        // The sprites (node-based, so an entry's pixels stay put while the map grows)
        std::unordered_map<SpriteKey, SpriteEntry, SpriteKeyHash> entries;
        size_t cacheBytes = 0;
        uint32_t recording = 0; // counts recordings
        // The images the entries were drawn from, and those of them that have changed since (InvalidateImage): an
        // object loaded after another unloaded takes over its image indices, so a sprite kept by index goes stale
        std::unordered_set<ImageIndex> cachedIndices, staleIndices;

        // The blended images' palette maps (Scene::remaps), each the game's map for a remap colour
        std::vector<uint8_t> remapBytes;
        std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> remapPlaces; // colour → offset, size

        double groundHeight = 0; // game z units: the land under the view, followed smoothly
        bool haveGroundHeight = false;

        // One recording's state
        uint8_t rotation = 0;
        double viewX = 0, viewY = 0;
        double depthOrigin = 0;
        std::vector<SceneCard> cards;
        std::vector<double> terrainHeights;

        // The entry's pixels, cleared
        RenderTarget SpriteTarget(SpriteEntry& entry, const G1Element& g1)
        {
            entry.pixels.assign(static_cast<size_t>(entry.width) * entry.height, 0);
            RenderTarget rt{};
            rt.bits = reinterpret_cast<PaletteIndex*>(entry.pixels.data());
            rt.x = g1.xOffset;
            rt.y = g1.yOffset;
            rt.width = entry.width;
            rt.height = entry.height;
            rt.pitch = 0;
            rt.zoom_level = ZoomLevel{ 0 };
            return rt;
        }

        // The palette map the game draws a blended image through (GfxDrawSpriteGetPalette): the remap colour's,
        // one map a source index when the image has a primary colour
        void PlaceRemap(SpriteEntry& entry, ImageId image)
        {
            const uint32_t colour = image.HasSecondary() ? UINT32_MAX : image.GetRemap();
            auto it = remapPlaces.find(colour);
            if (it == remapPlaces.end())
            {
                const G1Element* g1 = nullptr;
                if (colour != UINT32_MAX)
                {
                    if (auto index = GetPaletteG1Index(static_cast<FilterPaletteID>(colour)))
                        g1 = GfxGetG1Element(*index);
                }
                const uint32_t offset = static_cast<uint32_t>(remapBytes.size());
                if (g1 == nullptr || g1->offset == nullptr || g1->width <= 0 || g1->height <= 0)
                {
                    AppendMap(remapBytes, nullptr, 0);
                }
                else
                {
                    for (int32_t map = 0; map < g1->height; map++)
                        AppendMap(remapBytes, g1->offset + static_cast<size_t>(map) * g1->width, g1->width);
                }
                it = remapPlaces.emplace(colour, std::pair{ offset, static_cast<uint32_t>(remapBytes.size()) - offset }).first;
            }
            entry.blended = true;
            entry.blendSource = image.HasPrimary();
            entry.remap = it->second.first;
            entry.remapSize = it->second.second;
        }

        // Draws the image into its entry
        void Draw(SpriteEntry& entry, ImageId image, ImageId colour, bool masked, const G1Element& g1)
        {
            RenderTarget rt = SpriteTarget(entry, g1);
            if (masked)
            {
                GfxDrawSpriteRawMaskedSoftware(rt, { 0, 0 }, image, colour);
            }
            else if (image.IsBlended())
            {
                // The sprite holds its own indices, which say where it covers (and with a primary colour, which map
                // remaps there); the card remaps what is behind it
                GfxDrawSpriteSoftware(rt, ImageId(image.GetIndex()), { 0, 0 });
                PlaceRemap(entry, image);
            }
            else
            {
                GfxDrawSpriteSoftware(rt, image, { 0, 0 });
            }
        }

        // The image as drawn, drawn the first time (and scrolling text again whenever it has moved on)
        const SpriteEntry& Lookup(ImageId image, ImageId colour, bool masked, const G1Element& g1)
        {
            const SpriteKey key{ Bits(image), masked ? Bits(colour) : 0 };
            const bool redrawn = IsRedrawn(image.GetIndex());
            if (auto it = entries.find(key); it != entries.end())
            {
                SpriteEntry& entry = it->second;
                if (!redrawn || entry.checked == recording)
                    return entry;
                entry.checked = recording;
                const size_t content = Content(g1);
                if (entry.visible && entry.content == content)
                    return entry;
                if (entry.visible && entry.width == g1.width && entry.height == g1.height && g1.offset != nullptr)
                {
                    entry.content = content;
                    Draw(entry, image, colour, masked, g1);
                    return entry;
                }
                cacheBytes -= it->second.pixels.size();
                entries.erase(it); // another size: drawn anew
            }

            SpriteEntry& entry = entries.emplace(key, SpriteEntry{}).first->second;
            entry.checked = recording;
            entry.index = image.GetIndex();
            cachedIndices.insert(entry.index);
            if (masked)
            {
                entry.colourIndex = colour.GetIndex();
                cachedIndices.insert(entry.colourIndex);
            }
            if (g1.width <= 0 || g1.height <= 0 || g1.width > kMaxSpriteSize || g1.height > kMaxSpriteSize
                || g1.offset == nullptr)
            {
                return entry;
            }
            entry.width = g1.width;
            entry.height = g1.height;
            entry.visible = true;
            if (redrawn)
                entry.content = Content(g1);
            Draw(entry, image, colour, masked, g1);
            cacheBytes += entry.pixels.size();
            return entry;
        }

        // ---------- Depth ----------

        // The plane a paint struct's images lie on, unless it is nearly edge-on to the camera: then the depth along
        // a view ray through it runs off without bound (a steep slope rising towards the camera is exactly edge-on),
        // and the sprite faces the camera through the middle of the plane instead
        Plane Place(const PaintStruct& ps)
        {
            Vec3 centre;
            Plane plane = PlaceOn(ps, centre);
            const double length = std::sqrt(Dot(plane.normal, plane.normal));
            if (!(std::abs(Dot(plane.normal, kTowardsCamera)) >= kMinFacing * length))
                plane = { kTowardsCamera, Dot(kTowardsCamera, centre) };
            return plane;
        }

        Plane PlaceOn(const PaintStruct& ps, Vec3& centre)
        {
            const auto& b = ps.Bounds;
            const double x0 = std::min(b.x, b.x_end), x1 = std::max(b.x, b.x_end);
            const double y0 = std::min(b.y, b.y_end), y1 = std::max(b.y, b.y_end);
            const double z0 = std::min(b.z, b.z_end), z1 = std::max(b.z, b.z_end);
            centre = WorldTo3D((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2, rotation);
            const bool flat = z1 - z0 <= 2;

            // The ground: on its tile's slope (water on the tile lies flat, below)
            const auto* surface = ps.InteractionItem == ViewportInteractionItem::terrain && ps.Element != nullptr
                ? ps.Element->asSurface()
                : nullptr;
            if (surface != nullptr && flat && x1 - x0 >= 28 && y1 - y0 >= 28)
            {
                const auto tile = ps.MapPos;
                const auto baseZ = surface->getBaseZ();
                const auto slope = surface->getSlope();
                constexpr int32_t kCorners[4][2] = { { 0, 0 }, { 31, 0 }, { 31, 31 }, { 0, 31 } };
                Vec3 corners[4];
                for (int i = 0; i < 4; i++)
                {
                    const CoordsXY at{ tile.x + kCorners[i][0], tile.y + kCorners[i][1] };
                    corners[i] = WorldTo3D(at.x, at.y, TileElementHeight(CoordsXYZ{ at, baseZ }, slope), rotation);
                }
                Vec3 normal = Cross(corners[2] - corners[0], corners[3] - corners[1]);
                if (normal.y < 0)
                    normal = normal * -1;
                centre = (corners[0] + corners[1] + corners[2] + corners[3]) * 0.25;
                terrainHeights.push_back(baseZ);
                return { normal, Dot(normal, centre) };
            }

            // Flat things lie flat
            if (flat && (x1 - x0 >= 8 || y1 - y0 >= 8))
                return { { 0, 1, 0 }, z1 * kHeightScale };

            // Walls stand along their side
            if (x1 - x0 <= 2 && y1 - y0 >= 8)
            {
                const Vec3 normal = WorldTo3D(1, 0, 0, rotation);
                return { normal, Dot(normal, centre) };
            }
            if (y1 - y0 <= 2 && x1 - x0 >= 8)
            {
                const Vec3 normal = WorldTo3D(0, 1, 0, rotation);
                return { normal, Dot(normal, centre) };
            }

            // Everything else: by the middle of its bounding box
            return { kTowardsCamera, Dot(kTowardsCamera, centre) };
        }

        // A card for the part of the image in a column, which is all the column drew of it
        void Emit(const PaintRecordedImage& image, uint32_t column, const PaintRecordedColumn& bounds)
        {
            const auto* g1 = GfxGetG1Element(image.Image);
            if (g1 == nullptr)
                return;
            const int32_t left = image.ScreenPos.x + g1->xOffset, top = image.ScreenPos.y + g1->yOffset;
            const int32_t from = std::max(left, bounds.Left), to = std::min(left + g1->width, bounds.Right);
            const int32_t fromY = std::max(top, bounds.Top), toY = std::min(top + g1->height, bounds.Bottom);
            if (from >= to || fromY >= toY)
                return;
            const SpriteEntry& entry = Lookup(image.Image, image.ColourImage, image.IsMasked, *g1);
            if (!entry.visible)
                return;

            // The plane from the view position, the same for every column's card of an image, so that they meet exactly
            const Plane plane = Place(*image.Struct);
            const double origin = DepthOn(plane, viewX, viewY);
            SceneCard card{};
            card.flags = column << kCardColumnShift;
            card.view[0] = static_cast<float>(from - viewX);
            card.view[1] = static_cast<float>(fromY - viewY);
            card.depth = static_cast<float>(origin - depthOrigin);
            card.depthStep[0] = static_cast<float>(DepthOn(plane, viewX + 1, viewY) - origin);
            card.depthStep[1] = static_cast<float>(DepthOn(plane, viewX, viewY + 1) - origin);
            card.pixels = entry.pixels.data() + static_cast<size_t>(fromY - top) * entry.width + (from - left);
            card.pitch = entry.width;
            card.size[0] = static_cast<uint16_t>(to - from);
            card.size[1] = static_cast<uint16_t>(toY - fromY);
            if (entry.blended)
            {
                card.flags |= kCardBlended | (entry.blendSource ? kCardBlendSource : 0);
                card.remap = entry.remap;
                card.remapSize = entry.remapSize;
            }
            cards.push_back(card);
        }

        void Record(const Viewport& viewport, const PaintRecordedColumn* columns, size_t columnCount, Scene& scene)
        {
            // Past its size the cache starts over (the last scene's cards are done with)
            if (cacheBytes > kCacheBytes)
            {
                entries.clear();
                cacheBytes = 0;
                cachedIndices.clear();
                remapBytes.clear();
                remapPlaces.clear();
            }
            else if (!staleIndices.empty())
            {
                // Sprites of images that changed are drawn anew
                std::erase_if(entries, [&](const auto& item) {
                    const SpriteEntry& entry = item.second;
                    if (!staleIndices.contains(entry.index) && !staleIndices.contains(entry.colourIndex))
                        return false;
                    cacheBytes -= entry.pixels.size();
                    return true;
                });
                for (const ImageIndex index : staleIndices)
                    cachedIndices.erase(index);
            }
            staleIndices.clear();
            recording++;
            rotation = viewport.rotation;
            viewX = viewport.viewPos.x;
            viewY = viewport.viewPos.y;
            // The screen's surface: the ground under the bottom of the view, as it was followed until now
            depthOrigin = GroundDepth(groundHeight, viewY + viewport.ViewHeight());
            cards.clear();
            terrainHeights.clear();
            // Column by column, each in its own order: the columns never overlap, so this is the frame's own order
            // at every pixel
            for (size_t c = 0; c < columnCount; c++)
            {
                for (const PaintRecordedImage& image : columns[c].Images)
                    Emit(image, static_cast<uint32_t>(c), columns[c]);
            }

            scene.cards.swap(cards);
            scene.depthOrigin = depthOrigin;
            scene.remaps = &remapBytes;

            // The ground follows the land under the view, smoothly
            if (!terrainHeights.empty())
            {
                auto middle = terrainHeights.begin() + terrainHeights.size() / 2;
                std::nth_element(terrainHeights.begin(), middle, terrainHeights.end());
                groundHeight = haveGroundHeight ? groundHeight + (*middle - groundHeight) * 0.1 : *middle;
                haveGroundHeight = true;
            }
        }
    };

    SceneRecorder::SceneRecorder()
        : _impl(std::make_unique<Impl>())
    {
    }

    SceneRecorder::~SceneRecorder() = default;

    void SceneRecorder::InvalidateImage(ImageIndex image)
    {
        // Scrolling text changes every frame and is compared as it is drawn (Lookup)
        if (!IsRedrawn(image) && _impl->cachedIndices.contains(image))
            _impl->staleIndices.insert(image);
    }

    void SceneRecorder::Record(const Viewport& viewport, const PaintRecordedColumn* columns, size_t columnCount, Scene& scene)
    {
        _impl->Record(viewport, columns, columnCount, scene);
    }
} // namespace OpenRCT2::Ui::Spatial

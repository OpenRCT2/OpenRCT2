/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "PaletteType.h"

#include <cstdint>
#include <span>

struct CoordsXY;
struct CoordsXYZ;

namespace OpenRCT2
{
    struct EntityBase;
    struct Vehicle;
    struct Viewport;
} // namespace OpenRCT2

namespace OpenRCT2::Drawing
{
    struct RenderTarget;
    enum class PaletteIndex : uint8_t;
} // namespace OpenRCT2::Drawing

namespace OpenRCT2::Drawing::LightFx
{
    enum class LightType : uint8_t
    {
        none = 0,

        lantern0 = 4,
        lantern1 = 5,
        lantern2 = 6,
        lantern3 = 7,

        spot0 = 8,
        spot1 = 9,
        spot2 = 10,
        spot3 = 11,
    };

    void SetAvailable(bool available);
    bool IsAvailable();
    bool ForVehiclesIsAvailable();

    void Init();

    // Whether lights fall off by the depth of what each pixel shows: whenever lighting effects are available
    bool UsesDepth();
    // The main viewport's depth per pixel for the frame being drawn, from its top-left: how far the surface each pixel
    // shows is towards the game's camera, in game units across (infinite where nothing is). It must last until the
    // frame is displayed, and only lights that frame.
    void SetDepth(const float* depth, int32_t width, int32_t height);

    void UpdateBuffers(RenderTarget&);
    const GamePalette& GetPalette();

    void Add3DLight(const EntityBase& entity, uint8_t id, const CoordsXYZ& loc, LightType lightType);

    void Add3DLightMagicFromDrawingTile(
        const CoordsXY& mapPosition, int16_t offsetX, int16_t offsetY, int16_t offsetZ, LightType lightType);

    void AddLightsMagicVehicle(const Vehicle* vehicle);
    void AddLightsMagicVehicle_ObservationTower(const Vehicle* vehicle);
    void AddLightsMagicVehicle_MineTrainCoaster(const Vehicle* vehicle);
    void AddLightsMagicVehicle_ChairLift(const Vehicle* vehicle);
    void AddLightsMagicVehicle_BoatHire(const Vehicle* vehicle);
    void AddLightsMagicVehicle_Monorail(const Vehicle* vehicle);
    void AddLightsMagicVehicle_MiniatureRailway(const Vehicle* vehicle);

    void AddKioskLights(const CoordsXY& mapPosition, int32_t height, uint8_t zOffset);
    void AddShopLights(const CoordsXY& mapPosition, uint8_t direction, int32_t height, uint8_t zOffset);

    void ApplyPaletteFilter(uint8_t i, uint8_t* r, uint8_t* g, uint8_t* b);
    // A screen rectangle (right and bottom exclusive) that the lights must not touch, such as a window over the view
    struct UnlitRect
    {
        int32_t left, top, right, bottom;
    };

    void RenderToTexture(
        const Viewport& vp, void* dstPixels, uint32_t dstPitch, Drawing::PaletteIndex* bits, uint32_t width, uint32_t height,
        const uint32_t* palette, const uint32_t* lightPalette, std::span<const UnlitRect> unlit);

} // namespace OpenRCT2::Drawing::LightFx

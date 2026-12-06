/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "Drawing.h"

#include "../Game.h"
#include "../GameState.h"
#include "../SpriteIds.h"
#include "../interface/ScreenCoords.hpp"
#include "Drawing.Sprite.h"
#include "FilterPaletteIds.h"
#include "Font.h"
#include "Line.h"
#include "Rectangle.h"
#include "RenderTarget.h"
#include "Text.h"

#include <cassert>

using namespace OpenRCT2;
using namespace OpenRCT2::Drawing;

bool gPaintForceRedraw{ false };

static constexpr FilterPaletteID kGlassPaletteIds[kColourNumTotal] = {
    FilterPaletteID::paletteGlassBlack,
    FilterPaletteID::paletteGlassGrey,
    FilterPaletteID::paletteGlassWhite,
    FilterPaletteID::paletteGlassDarkPurple,
    FilterPaletteID::paletteGlassLightPurple,
    FilterPaletteID::paletteGlassBrightPurple,
    FilterPaletteID::paletteGlassDarkBlue,
    FilterPaletteID::paletteGlassLightBlue,
    FilterPaletteID::paletteGlassIcyBlue,
    FilterPaletteID::paletteGlassTeal,
    FilterPaletteID::paletteGlassAquamarine,
    FilterPaletteID::paletteGlassSaturatedGreen,
    FilterPaletteID::paletteGlassDarkGreen,
    FilterPaletteID::paletteGlassMossGreen,
    FilterPaletteID::paletteGlassBrightGreen,
    FilterPaletteID::paletteGlassOliveGreen,
    FilterPaletteID::paletteGlassDarkOliveGreen,
    FilterPaletteID::paletteGlassBrightYellow,
    FilterPaletteID::paletteGlassYellow,
    FilterPaletteID::paletteGlassDarkYellow,
    FilterPaletteID::paletteGlassLightOrange,
    FilterPaletteID::paletteGlassDarkOrange,
    FilterPaletteID::paletteGlassLightBrown,
    FilterPaletteID::paletteGlassSaturatedBrown,
    FilterPaletteID::paletteGlassDarkBrown,
    FilterPaletteID::paletteGlassSalmonPink,
    FilterPaletteID::paletteGlassBordeauxRed,
    FilterPaletteID::paletteGlassSaturatedRed,
    FilterPaletteID::paletteGlassBrightRed,
    FilterPaletteID::paletteGlassDarkPink,
    FilterPaletteID::paletteGlassBrightPink,
    FilterPaletteID::paletteGlassLightPink,
    FilterPaletteID::paletteGlassDarkOliveDark,
    FilterPaletteID::paletteGlassDarkOliveLight,
    FilterPaletteID::paletteGlassSaturatedBrownLight,
    FilterPaletteID::paletteGlassBordeauxRedDark,
    FilterPaletteID::paletteGlassBordeauxRedLight,
    FilterPaletteID::paletteGlassGrassGreenDark,
    FilterPaletteID::paletteGlassGrassGreenLight,
    FilterPaletteID::paletteGlassOliveDark,
    FilterPaletteID::paletteGlassOliveLight,
    FilterPaletteID::paletteGlassSaturatedGreenLight,
    FilterPaletteID::paletteGlassTanDark,
    FilterPaletteID::paletteGlassTanLight,
    FilterPaletteID::paletteGlassDullPurpleLight,
    FilterPaletteID::paletteGlassDullGreenDark,
    FilterPaletteID::paletteGlassDullGreenLight,
    FilterPaletteID::paletteGlassSaturatedPurpleDark,
    FilterPaletteID::paletteGlassSaturatedPurpleLight,
    FilterPaletteID::paletteGlassOrangeLight,
    FilterPaletteID::paletteGlassAquaDark,
    FilterPaletteID::paletteGlassMagentaLight,
    FilterPaletteID::paletteGlassDullBrownDark,
    FilterPaletteID::paletteGlassDullBrownLight,
    FilterPaletteID::paletteGlassInvisible,
    FilterPaletteID::paletteGlassVoid,
    FilterPaletteID::paletteGlassGold,
    FilterPaletteID::paletteGlassAmber,
    FilterPaletteID::paletteGlassAmethyst,
    FilterPaletteID::paletteGlassAsparagus,
    FilterPaletteID::paletteGlassBrown,
    FilterPaletteID::paletteGlassBurntPink,
    FilterPaletteID::paletteGlassCactus,
    FilterPaletteID::paletteGlassCaramel,
    FilterPaletteID::paletteGlassCopper,
    FilterPaletteID::paletteGlassCrimson,
    FilterPaletteID::paletteGlassDarkerWater,
    FilterPaletteID::paletteGlassEmerald,
    FilterPaletteID::paletteGlassIndigo,
    FilterPaletteID::paletteGlassPesto,
    FilterPaletteID::paletteGlassPineGreen,
    FilterPaletteID::paletteGlassRuby,
    FilterPaletteID::paletteGlassDeepBlue,
    FilterPaletteID::paletteGlassSilver,
};

// Previously 0x97FCBC use it to get the correct palette from g1_elements
// clang-format off
static constexpr uint16_t kPaletteToG1Offset[kPaletteTotalOffsets] = {
    // Main remap palettes
    SPR_PALETTE_BLACK,
    SPR_PALETTE_GREY,
    SPR_PALETTE_WHITE,
    SPR_PALETTE_DARK_PURPLE,
    SPR_PALETTE_LIGHT_PURPLE,
    SPR_PALETTE_BRIGHT_PURPLE,
    SPR_PALETTE_DARK_BLUE,
    SPR_PALETTE_LIGHT_BLUE,
    SPR_PALETTE_ICY_BLUE,
    SPR_PALETTE_TEAL,
    SPR_PALETTE_AQUAMARINE,
    SPR_PALETTE_SATURATED_GREEN,
    SPR_PALETTE_DARK_GREEN,
    SPR_PALETTE_MOSS_GREEN,
    SPR_PALETTE_BRIGHT_GREEN,
    SPR_PALETTE_OLIVE_GREEN,
    SPR_PALETTE_DARK_OLIVE_GREEN,
    SPR_PALETTE_BRIGHT_YELLOW,
    SPR_PALETTE_YELLOW,
    SPR_PALETTE_DARK_YELLOW,
    SPR_PALETTE_LIGHT_ORANGE,
    SPR_PALETTE_DARK_ORANGE,
    SPR_PALETTE_LIGHT_BROWN,
    SPR_PALETTE_SATURATED_BROWN,
    SPR_PALETTE_DARK_BROWN,
    SPR_PALETTE_SALMON_PINK,
    SPR_PALETTE_BORDEAUX_RED,
    SPR_PALETTE_SATURATED_RED,
    SPR_PALETTE_BRIGHT_RED,
    SPR_PALETTE_DARK_PINK,
    SPR_PALETTE_BRIGHT_PINK,
    SPR_PALETTE_LIGHT_PINK,

    // Extended remap palettes
    SPR_PALETTE_DARK_OLIVE_DARK,
    SPR_PALETTE_DARK_OLIVE_LIGHT,
    SPR_PALETTE_SATURATED_BROWN_LIGHT,
    SPR_PALETTE_BORDEAUX_RED_DARK,
    SPR_PALETTE_BORDEAUX_RED_LIGHT,
    SPR_PALETTE_GRASS_GREEN_DARK,
    SPR_PALETTE_GRASS_GREEN_LIGHT,
    SPR_PALETTE_OLIVE_DARK,
    SPR_PALETTE_OLIVE_LIGHT,
    SPR_PALETTE_SATURATED_GREEN_LIGHT,
    SPR_PALETTE_TAN_DARK,
    SPR_PALETTE_TAN_LIGHT,
    SPR_PALETTE_DULL_PURPLE_LIGHT,
    SPR_PALETTE_DULL_GREEN_DARK,
    SPR_PALETTE_DULL_GREEN_LIGHT,
    SPR_PALETTE_SATURATED_PURPLE_DARK,
    SPR_PALETTE_SATURATED_PURPLE_LIGHT,
    SPR_PALETTE_ORANGE_LIGHT,
    SPR_PALETTE_AQUA_DARK,
    SPR_PALETTE_MAGENTA_LIGHT,
    SPR_PALETTE_DULL_BROWN_DARK,
    SPR_PALETTE_DULL_BROWN_LIGHT,
    SPR_PALETTE_INVISIBLE,
    SPR_PALETTE_VOID,
    SPR_PALETTE_GOLD,
    SPR_PALETTE_AMBER,
    SPR_PALETTE_AMETHYST,
    SPR_PALETTE_ASPARAGUS,
    SPR_PALETTE_BROWN,
    SPR_PALETTE_BURNT_PINK,
    SPR_PALETTE_CACTUS,
    SPR_PALETTE_CARAMEL,
    SPR_PALETTE_COPPER,
    SPR_PALETTE_CRIMSON,
    SPR_PALETTE_DARKER_WATER,
    SPR_PALETTE_EMERALD,
    SPR_PALETTE_INDIGO,
    SPR_PALETTE_PESTO,
    SPR_PALETTE_PINE_GREEN,
    SPR_PALETTE_RUBY,
    SPR_PALETTE_DEEP_BLUE,
    SPR_PALETTE_SILVER,

    // Additional palettes
    SPR_PALETTE_WATER,
    SPR_PALETTE_LAND_MARKER_0,
    SPR_PALETTE_LAND_MARKER_1,
    SPR_PALETTE_LAND_MARKER_2,
    SPR_PALETTE_LAND_MARKER_3,
    SPR_PALETTE_SCENERY_GROUND_MARKER,
    SPR_PALETTE_WATER_MARKER,
    SPR_PALETTE_QUARTER_MARKER_0,
    SPR_PALETTE_QUARTER_MARKER_1,
    SPR_PALETTE_QUARTER_MARKER_2,
    SPR_PALETTE_QUARTER_MARKER_3,
    SPR_PALETTE_RIDE_GROUND_MARKER,
    SPR_PALETTE_GHOST,
    SPR_PALETTE_45,
    SPR_PALETTE_46,
    SPR_PALETTE_DARKEN_3,
    SPR_PALETTE_DECREASED_CONTRAST,
    SPR_PALETTE_DARKEN_1,
    SPR_PALETTE_DARKEN_2,
    SPR_PALETTE_51,

    // Translucent remap palettes
    SPR_PALETTE_TRANSLUCENT_GREY,
    SPR_PALETTE_TRANSLUCENT_GREY_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_GREY_SHADOW,
    SPR_PALETTE_TRANSLUCENT_LIGHT_BLUE,
    SPR_PALETTE_TRANSLUCENT_LIGHT_BLUE_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_LIGHT_BLUE_SHADOW,
    SPR_PALETTE_TRANSLUCENT_BORDEAUX_RED,
    SPR_PALETTE_TRANSLUCENT_BORDEAUX_RED_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_BORDEAUX_RED_SHADOW,
    SPR_PALETTE_TRANSLUCENT_DARK_GREEN,
    SPR_PALETTE_TRANSLUCENT_DARK_GREEN_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_DARK_GREEN_SHADOW,
    SPR_PALETTE_TRANSLUCENT_LIGHT_PURPLE,
    SPR_PALETTE_TRANSLUCENT_LIGHT_PURPLE_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_LIGHT_PURPLE_SHADOW,
    SPR_PALETTE_TRANSLUCENT_DARK_OLIVE_GREEN,
    SPR_PALETTE_TRANSLUCENT_DARK_OLIVE_GREEN_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_DARK_OLIVE_GREEN_SHADOW,
    SPR_PALETTE_TRANSLUCENT_LIGHT_BROWN,
    SPR_PALETTE_TRANSLUCENT_LIGHT_BROWN_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_LIGHT_BROWN_SHADOW,
    SPR_PALETTE_TRANSLUCENT_YELLOW,
    SPR_PALETTE_TRANSLUCENT_YELLOW_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_YELLOW_SHADOW,
    SPR_PALETTE_TRANSLUCENT_MOSS_GREEN,
    SPR_PALETTE_TRANSLUCENT_MOSS_GREEN_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_MOSS_GREEN_SHADOW,
    SPR_PALETTE_TRANSLUCENT_OLIVE_GREEN,
    SPR_PALETTE_TRANSLUCENT_OLIVE_GREEN_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_OLIVE_GREEN_SHADOW,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_GREEN,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_GREEN_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_GREEN_SHADOW,
    SPR_PALETTE_TRANSLUCENT_SALMON_PINK,
    SPR_PALETTE_TRANSLUCENT_SALMON_PINK_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_SALMON_PINK_SHADOW,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_PURPLE,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_PURPLE_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_PURPLE_SHADOW,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_RED,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_RED_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_RED_SHADOW,
    SPR_PALETTE_TRANSLUCENT_LIGHT_ORANGE,
    SPR_PALETTE_TRANSLUCENT_LIGHT_ORANGE_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_LIGHT_ORANGE_SHADOW,
    SPR_PALETTE_TRANSLUCENT_TEAL,
    SPR_PALETTE_TRANSLUCENT_TEAL_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_TEAL_SHADOW,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_PINK,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_PINK_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_BRIGHT_PINK_SHADOW,
    SPR_PALETTE_TRANSLUCENT_DARK_BROWN,
    SPR_PALETTE_TRANSLUCENT_DARK_BROWN_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_DARK_BROWN_SHADOW,
    SPR_PALETTE_TRANSLUCENT_LIGHT_PINK,
    SPR_PALETTE_TRANSLUCENT_LIGHT_PINK_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_LIGHT_PINK_SHADOW,
    SPR_PALETTE_TRANSLUCENT_WHITE,
    SPR_PALETTE_TRANSLUCENT_WHITE_HIGHLIGHT,
    SPR_PALETTE_TRANSLUCENT_WHITE_SHADOW,

    // Main glass remap palettes
    SPR_PALETTE_GLASS_BLACK,
    SPR_PALETTE_GLASS_GREY,
    SPR_PALETTE_GLASS_WHITE,
    SPR_PALETTE_GLASS_DARK_PURPLE,
    SPR_PALETTE_GLASS_LIGHT_PURPLE,
    SPR_PALETTE_GLASS_BRIGHT_PURPLE,
    SPR_PALETTE_GLASS_DARK_BLUE,
    SPR_PALETTE_GLASS_LIGHT_BLUE,
    SPR_PALETTE_GLASS_ICY_BLUE,
    SPR_PALETTE_GLASS_TEAL,
    SPR_PALETTE_GLASS_AQUAMARINE,
    SPR_PALETTE_GLASS_SATURATED_GREEN,
    SPR_PALETTE_GLASS_DARK_GREEN,
    SPR_PALETTE_GLASS_MOSS_GREEN,
    SPR_PALETTE_GLASS_BRIGHT_GREEN,
    SPR_PALETTE_GLASS_OLIVE_GREEN,
    SPR_PALETTE_GLASS_DARK_OLIVE_GREEN,
    SPR_PALETTE_GLASS_BRIGHT_YELLOW,
    SPR_PALETTE_GLASS_YELLOW,
    SPR_PALETTE_GLASS_DARK_YELLOW,
    SPR_PALETTE_GLASS_LIGHT_ORANGE,
    SPR_PALETTE_GLASS_DARK_ORANGE,
    SPR_PALETTE_GLASS_LIGHT_BROWN,
    SPR_PALETTE_GLASS_SATURATED_BROWN,
    SPR_PALETTE_GLASS_DARK_BROWN,
    SPR_PALETTE_GLASS_SALMON_PINK,
    SPR_PALETTE_GLASS_BORDEAUX_RED,
    SPR_PALETTE_GLASS_SATURATED_RED,
    SPR_PALETTE_GLASS_BRIGHT_RED,
    SPR_PALETTE_GLASS_DARK_PINK,
    SPR_PALETTE_GLASS_BRIGHT_PINK,
    SPR_PALETTE_GLASS_LIGHT_PINK,

    // Extended glass remap palettes
    SPR_PALETTE_GLASS_DARK_OLIVE_DARK,
    SPR_PALETTE_GLASS_DARK_OLIVE_LIGHT,
    SPR_PALETTE_GLASS_SATURATED_BROWN_LIGHT,
    SPR_PALETTE_GLASS_BORDEAUX_RED_DARK,
    SPR_PALETTE_GLASS_BORDEAUX_RED_LIGHT,
    SPR_PALETTE_GLASS_GRASS_GREEN_DARK,
    SPR_PALETTE_GLASS_GRASS_GREEN_LIGHT,
    SPR_PALETTE_GLASS_OLIVE_DARK,
    SPR_PALETTE_GLASS_OLIVE_LIGHT,
    SPR_PALETTE_GLASS_SATURATED_GREEN_LIGHT,
    SPR_PALETTE_GLASS_TAN_DARK,
    SPR_PALETTE_GLASS_TAN_LIGHT,
    SPR_PALETTE_GLASS_DULL_PURPLE_LIGHT,
    SPR_PALETTE_GLASS_DULL_GREEN_DARK,
    SPR_PALETTE_GLASS_DULL_GREEN_LIGHT,
    SPR_PALETTE_GLASS_SATURATED_PURPLE_DARK,
    SPR_PALETTE_GLASS_SATURATED_PURPLE_LIGHT,
    SPR_PALETTE_GLASS_ORANGE_LIGHT,
    SPR_PALETTE_GLASS_AQUA_DARK,
    SPR_PALETTE_GLASS_MAGENTA_LIGHT,
    SPR_PALETTE_GLASS_DULL_BROWN_DARK,
    SPR_PALETTE_GLASS_DULL_BROWN_LIGHT,
    SPR_PALETTE_GLASS_INVISIBLE,
    SPR_PALETTE_GLASS_VOID,
    SPR_PALETTE_GLASS_GOLD,
    SPR_PALETTE_GLASS_AMBER,
    SPR_PALETTE_GLASS_AMETHYST,
    SPR_PALETTE_GLASS_ASPARAGUS,
    SPR_PALETTE_GLASS_BROWN,
    SPR_PALETTE_GLASS_BURNT_PINK,
    SPR_PALETTE_GLASS_CACTUS,
    SPR_PALETTE_GLASS_CARAMEL,
    SPR_PALETTE_GLASS_COPPER,
    SPR_PALETTE_GLASS_CRIMSON,
    SPR_PALETTE_GLASS_DARKER_WATER,
    SPR_PALETTE_GLASS_EMERALD,
    SPR_PALETTE_GLASS_INDIGO,
    SPR_PALETTE_GLASS_PESTO,
    SPR_PALETTE_GLASS_PINE_GREEN,
    SPR_PALETTE_GLASS_RUBY,
    SPR_PALETTE_GLASS_DEEP_BLUE,
    SPR_PALETTE_GLASS_SILVER,
};

static constexpr TranslucentWindowPalette kWindowPaletteGrey = { FilterPaletteID::paletteTranslucentGrey,                  FilterPaletteID::paletteTranslucentGreyHighlight,             FilterPaletteID::paletteTranslucentGreyShadow };
static constexpr TranslucentWindowPalette kWindowPaletteLightPurple = { FilterPaletteID::paletteTranslucentLightPurple,          FilterPaletteID::paletteTranslucentLightPurpleHighlight,     FilterPaletteID::paletteTranslucentLightPurpleShadow };
static constexpr TranslucentWindowPalette kWindowPaletteBrightPurple = { FilterPaletteID::paletteTranslucentBrightPurple,     FilterPaletteID::paletteTranslucentBrightPurpleHighlight,    FilterPaletteID::paletteTranslucentBrightPurpleShadow };
static constexpr TranslucentWindowPalette kWindowPaletteLightBlue = { FilterPaletteID::paletteTranslucentLightBlue,            FilterPaletteID::paletteTranslucentLightBlueHighlight,       FilterPaletteID::paletteTranslucentLightBlueShadow };
static constexpr TranslucentWindowPalette kWindowPaletteTeal = { FilterPaletteID::paletteTranslucentTeal,                  FilterPaletteID::paletteTranslucentTealHighlight,             FilterPaletteID::paletteTranslucentTealShadow };
static constexpr TranslucentWindowPalette kWindowPaletteBrightGreen = { FilterPaletteID::paletteTranslucentBrightGreen,          FilterPaletteID::paletteTranslucentBrightGreenHighlight,     FilterPaletteID::paletteTranslucentBrightGreenShadow };
static constexpr TranslucentWindowPalette kWindowPaletteDarkGreen = { FilterPaletteID::paletteTranslucentDarkGreen,        FilterPaletteID::paletteTranslucentDarkGreenHighlight,       FilterPaletteID::paletteTranslucentDarkGreenShadow };
static constexpr TranslucentWindowPalette kWindowPaletteMossGreen = { FilterPaletteID::paletteTranslucentMossGreen,        FilterPaletteID::paletteTranslucentMossGreenHighlight,       FilterPaletteID::paletteTranslucentMossGreenShadow };
static constexpr TranslucentWindowPalette kWindowPaletteOliveGreen = { FilterPaletteID::paletteTranslucentOliveGreen,       FilterPaletteID::paletteTranslucentOliveGreenHighlight,      FilterPaletteID::paletteTranslucentOliveGreenShadow };
static constexpr TranslucentWindowPalette kWindowPaletteDarkOliveGreen = { FilterPaletteID::paletteTranslucentDarkOliveGreen,  FilterPaletteID::paletteTranslucentDarkOliveGreenHighlight, FilterPaletteID::paletteTranslucentDarkOliveGreenShadow };
static constexpr TranslucentWindowPalette kWindowPaletteYellow = { FilterPaletteID::paletteTranslucentYellow,                FilterPaletteID::paletteTranslucentYellowHighlight,           FilterPaletteID::paletteTranslucentYellowShadow };
static constexpr TranslucentWindowPalette kWindowPaletteLightOrange = { FilterPaletteID::paletteTranslucentLightOrange,          FilterPaletteID::paletteTranslucentLightOrangeHighlight,     FilterPaletteID::paletteTranslucentLightOrangeShadow };
static constexpr TranslucentWindowPalette kWindowPaletteLightBrown = { FilterPaletteID::paletteTranslucentLightBrown,           FilterPaletteID::paletteTranslucentLightBrownHighlight,      FilterPaletteID::paletteTranslucentLightBrownShadow };
static constexpr TranslucentWindowPalette kWindowPaletteDarkBrown = { FilterPaletteID::paletteTranslucentDarkBrown,        FilterPaletteID::paletteTranslucentDarkBrownHighlight,       FilterPaletteID::paletteTranslucentDarkBrownShadow };
static constexpr TranslucentWindowPalette kWindowPaletteSalmonPink = { FilterPaletteID::paletteTranslucentSalmonPink,       FilterPaletteID::paletteTranslucentSalmonPinkHighlight,      FilterPaletteID::paletteTranslucentSalmonPinkShadow };
static constexpr TranslucentWindowPalette kWindowPaletteBordeauxRed = { FilterPaletteID::paletteTranslucentBordeauxRed,      FilterPaletteID::paletteTranslucentBordeauxRedHighlight,     FilterPaletteID::paletteTranslucentBordeauxRedShadow };
static constexpr TranslucentWindowPalette kWindowPaletteBrightRed = { FilterPaletteID::paletteTranslucentBrightRed,            FilterPaletteID::paletteTranslucentBrightRedHighlight,       FilterPaletteID::paletteTranslucentBrightRedShadow };
static constexpr TranslucentWindowPalette kWindowPaletteBrightPink = { FilterPaletteID::paletteTranslucentBrightPink,           FilterPaletteID::paletteTranslucentBrightPinkHighlight,      FilterPaletteID::paletteTranslucentBrightPinkShadow };

const TranslucentWindowPalette kTranslucentWindowPalettes[kColourNumTotal] = {
    kWindowPaletteGrey,                    // Colour::black
    kWindowPaletteGrey,                    // Colour::grey
    { FilterPaletteID::paletteTranslucentWhite, FilterPaletteID::paletteTranslucentWhiteHighlight,FilterPaletteID::paletteTranslucentWhiteShadow },
    kWindowPaletteLightPurple,            // Colour::darkPurple
    kWindowPaletteLightPurple,            // Colour::lightPurple
    kWindowPaletteBrightPurple,           // Colour::brightPurple
    kWindowPaletteLightBlue,              // Colour::darkBlue
    kWindowPaletteLightBlue,              // Colour::lightBlue
    kWindowPaletteLightBlue,              // Colour::icyBlue
    kWindowPaletteTeal,                   // Colour::darkWater
    kWindowPaletteTeal,                   // Colour::lightWater
    kWindowPaletteBrightGreen,            // Colour::saturatedGreen
    kWindowPaletteDarkGreen,              // Colour::darkGreen
    kWindowPaletteMossGreen,              // Colour::mossGreen
    kWindowPaletteBrightGreen,            // Colour::brightGreen
    kWindowPaletteOliveGreen,             // Colour::oliveGreen
    kWindowPaletteDarkOliveGreen,        // Colour::darkOliveGreen
    kWindowPaletteYellow,                  // Colour::brightYellow
    kWindowPaletteYellow,                  // Colour::yellow
    kWindowPaletteYellow,                  // Colour::darkYellow
    kWindowPaletteLightOrange,            // Colour::lightOrange
    kWindowPaletteLightOrange,            // Colour::darkOrange
    kWindowPaletteLightBrown,             // Colour::lightBrown
    kWindowPaletteLightBrown,             // Colour::saturatedBrown
    kWindowPaletteDarkBrown,              // Colour::darkBrown
    kWindowPaletteSalmonPink,             // Colour::salmonPink
    kWindowPaletteBordeauxRed,            // Colour::bordeauxRed
    kWindowPaletteBrightRed,              // Colour::saturatedRed
    kWindowPaletteBrightRed,              // Colour::brightRed
    kWindowPaletteBrightPink,             // Colour::darkPink
    kWindowPaletteBrightPink,             // Colour::brightPink
    { FilterPaletteID::paletteTranslucentLightPink, FilterPaletteID::paletteTranslucentLightPinkHighlight, FilterPaletteID::paletteTranslucentLightPinkShadow },
    kWindowPaletteDarkOliveGreen,        // Colour::armyGreen
    kWindowPaletteDarkOliveGreen,        // Colour::honeyDew
    kWindowPaletteLightBrown,             // Colour::tan
    kWindowPaletteBordeauxRed,            // Colour::maroon
    kWindowPaletteBordeauxRed,            // Colour::coralPink
    kWindowPaletteMossGreen,              // Colour::forestGreen
    kWindowPaletteMossGreen,              // Colour::chartreuse
    kWindowPaletteOliveGreen,             // Colour::hunterGreen
    kWindowPaletteOliveGreen,             // Colour::celadon
    kWindowPaletteBrightGreen,            // Colour::limeGreen
    kWindowPaletteSalmonPink,             // Colour::sepia
    kWindowPaletteSalmonPink,             // Colour::peach
    kWindowPaletteLightPurple,            // Colour::periwinkle
    kWindowPaletteDarkGreen,              // Colour::viridian
    kWindowPaletteDarkGreen,              // Colour::seafoamGreen
    kWindowPaletteBrightPurple,           // Colour::violet
    kWindowPaletteBrightPurple,           // Colour::lavender
    kWindowPaletteLightOrange,            // Colour::pastelOrange
    kWindowPaletteTeal,                   // Colour::deepWater
    kWindowPaletteBrightPink,             // Colour::pastelPink
    kWindowPaletteDarkBrown,              // Colour::umber
    kWindowPaletteDarkBrown,              // Colour::beige
    { FilterPaletteID::paletteDarken1,           FilterPaletteID::paletteDarken1,      FilterPaletteID::paletteDarken1 },
    { FilterPaletteID::paletteDarken2,           FilterPaletteID::paletteDarken2,      FilterPaletteID::paletteDarken2 },
    kWindowPaletteYellow,                 // Colour::gold
    kWindowPaletteLightOrange,            // Colour::amber
    kWindowPaletteBrightPurple,           // Colour::amethyst
    kWindowPaletteOliveGreen,             // Colour::asparagus
    kWindowPaletteDarkBrown,              // Colour::brown
    kWindowPaletteBrightPink,             // Colour::burntPink
    kWindowPaletteMossGreen,              // Colour::cactus
    kWindowPaletteLightBrown,             // Colour::caramel
    kWindowPaletteSalmonPink,             // Colour::copper
    kWindowPaletteBordeauxRed,            // Colour::crimson
    kWindowPaletteTeal,                   // Colour::darkerWater
    kWindowPaletteBrightGreen,            // Colour::emerald
    kWindowPaletteLightPurple,            // Colour::indigo
    kWindowPaletteDarkOliveGreen,         // Colour::pesto
    kWindowPaletteDarkGreen,              // Colour::pineGreen
    kWindowPaletteBrightRed,              // Colour::ruby
    kWindowPaletteLightBlue,              // Colour::deepBlue
    kWindowPaletteGrey,                   // Colour::silver
};
// clang-format on

/*
 *
 * rct2: 0x006EE53B
 * left (ax)
 * width (bx)
 * top (cx)
 * height (dx)
 * drawpixelinfo (edi)
 */
bool ClipRenderTarget(RenderTarget& dst, RenderTarget& src, const ScreenCoordsXY& coords, int32_t width, int32_t height)
{
    assert(src.zoom_level == ZoomLevel{ 0 });
    int32_t right = coords.x + width;
    int32_t bottom = coords.y + height;

    dst = src;
    dst.zoom_level = ZoomLevel{ 0 };

    if (coords.x > dst.x)
    {
        uint16_t clippedFromLeft = coords.x - dst.x;
        dst.width -= clippedFromLeft;
        dst.x = coords.x;
        dst.pitch += clippedFromLeft;
        dst.bits += clippedFromLeft;
    }

    int32_t stickOutWidth = dst.x + dst.width - right;
    if (stickOutWidth > 0)
    {
        dst.width -= stickOutWidth;
        dst.pitch += stickOutWidth;
    }

    if (coords.y > dst.y)
    {
        uint16_t clippedFromTop = coords.y - dst.y;
        dst.height -= clippedFromTop;
        dst.y = coords.y;
        const size_t bitsPlus = static_cast<size_t>(dst.LineStride()) * clippedFromTop;
        dst.bits += bitsPlus;
    }

    int32_t bp = dst.y + dst.height - bottom;
    if (bp > 0)
    {
        dst.height -= bp;
    }

    if (dst.width > 0 && dst.height > 0)
    {
        dst.x -= coords.x;
        dst.y -= coords.y;
        return true;
    }

    return false;
}

std::optional<uint32_t> GetPaletteG1Index(FilterPaletteID paletteId)
{
    if (EnumValue(paletteId) < kPaletteTotalOffsets)
    {
        return kPaletteToG1Offset[EnumValue(paletteId)];
    }
    return std::nullopt;
}

std::optional<PaletteMap> GetPaletteMapForColour(FilterPaletteID paletteId)
{
    auto g1Index = GetPaletteG1Index(paletteId);
    if (g1Index.has_value())
    {
        auto g1 = GfxGetG1Element(g1Index.value());
        if (g1 != nullptr)
        {
            return PaletteMap(reinterpret_cast<PaletteIndex*>(g1->offset), g1->height, g1->width);
        }
    }
    return std::nullopt;
}

FilterPaletteID GetGlassPaletteId(Colour c)
{
    return kGlassPaletteIds[EnumValue(c)];
}

void DebugRT(RenderTarget& rt)
{
    ScreenCoordsXY topLeft = { rt.x, rt.y };
    ScreenCoordsXY bottomRight = { rt.x + rt.width - 1, rt.y + rt.height - 1 };
    ScreenCoordsXY topRight = { rt.x + rt.width - 1, rt.y };
    ScreenCoordsXY bottomLeft = { rt.x, rt.y + rt.height - 1 };

    GfxDrawLine(rt, { topLeft, bottomRight }, PaletteIndex::pi136);
    GfxDrawLine(rt, { bottomLeft, topRight }, PaletteIndex::pi136);
    GfxDrawLine(rt, { topLeft, topRight }, PaletteIndex::pi129);
    GfxDrawLine(rt, { topRight, bottomRight }, PaletteIndex::pi129);
    GfxDrawLine(rt, { bottomLeft, bottomRight }, PaletteIndex::pi129);
    GfxDrawLine(rt, { topLeft, bottomLeft }, PaletteIndex::pi129);

    GfxDrawLine(rt, { topLeft, topLeft + ScreenCoordsXY{ 4, 0 } }, PaletteIndex::pi136);

    const auto str = std::to_string(rt.x);
    drawText(rt, ScreenCoordsXY{ rt.x, rt.y }, str, { Colour::white, FontStyle::tiny });

    const auto str2 = std::to_string(rt.y);
    drawText(rt, ScreenCoordsXY{ rt.x, rt.y + 6 }, str2, { Colour::white, FontStyle::tiny });
}

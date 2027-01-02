/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#ifdef ENABLE_SCRIPTING

    #include <openrct2/scripting/ScriptEngine.h>
    #include <openrct2/world/MapSelection.h>

namespace OpenRCT2::Scripting
{
    class ScTileSelection;
    extern ScTileSelection gScTileSelection;

    class ScTileSelection final : public ScBase
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry funcs[] = {
                JS_CGETSET_DEF("range", ScTileSelection::range_get, ScTileSelection::range_set),
                JS_CGETSET_DEF("tiles", ScTileSelection::tiles_get, ScTileSelection::tiles_set),
            };
            RegisterBase(ctx, "TileSelection", nullptr, funcs);
        }

        JSValue New(JSContext* ctx)
        {
            return MakeWithOpaque(ctx, nullptr);
        }

        static JSValue range_get(JSContext* ctx, JSValue thisVal)
        {
            using namespace JS;
            if (gMapSelectFlags.has(MapSelectFlag::enable))
            {
                ScopedValue range = NewObject(ctx);

                ScopedValue leftTop = NewObject(ctx);
                SetPropertyStr(ctx, leftTop.get(), "x", NewInt32(ctx, gMapSelectPositionA.x));
                SetPropertyStr(ctx, leftTop.get(), "y", NewInt32(ctx, gMapSelectPositionA.y));

                ScopedValue rightBottom = NewObject(ctx);
                SetPropertyStr(ctx, rightBottom.get(), "x", NewInt32(ctx, gMapSelectPositionB.x));
                SetPropertyStr(ctx, rightBottom.get(), "y", NewInt32(ctx, gMapSelectPositionB.y));

                SetPropertyStr(ctx, range.get(), "leftTop", std::move(leftTop));
                SetPropertyStr(ctx, range.get(), "rightBottom", std::move(rightBottom));
                return range.release();
            }

            return JS_NULL;
        }

        static JSValue range_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            if (JS_IsObject(value))
            {
                auto range = GetMapRange(ctx, value);
                if (range)
                {
                    gMapSelectPositionA.x = range->getX1();
                    gMapSelectPositionA.y = range->getY1();
                    gMapSelectPositionB.x = range->getX2();
                    gMapSelectPositionB.y = range->getY2();
                    gMapSelectType = MapSelectType::full;
                    gMapSelectFlags.set(MapSelectFlag::enable);
                }
            }
            else
            {
                gMapSelectFlags.unset(MapSelectFlag::enable);
            }

            return JS_UNDEFINED;
        }

        static JSValue tiles_get(JSContext* ctx, JSValue thisVal)
        {
            using namespace JS;
            ScopedValue tiles = NewArray(ctx);
            if (gMapSelectFlags.has(MapSelectFlag::enableConstruct))
            {
                int64_t index = 0;
                for (const auto& tile : MapSelection::getSelectedTiles())
                {
                    ScopedValue val = NewObject(ctx);
                    SetPropertyStr(ctx, val.get(), "x", NewInt32(ctx, tile.x));
                    SetPropertyStr(ctx, val.get(), "y", NewInt32(ctx, tile.y));
                    SetPropertyInt64(ctx, tiles.get(), index, std::move(val));
                    index++;
                }
            }
            return tiles.release();
        }

        static JSValue tiles_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            std::vector<CoordsXY> tiles;
            if (JS_IsArray(value))
            {
                int64_t length = 0;
                if (JS_GetLength(ctx, value, &length) >= 0 && length > 0)
                {
                    tiles.reserve(static_cast<size_t>(length));
                }
                JS::IterateArray(ctx, value, [&tiles](JSContext* ctx2, JSValueConst v) {
                    auto coords = GetCoordsXY(ctx2, v);
                    if (coords.has_value())
                    {
                        tiles.push_back(coords.value());
                    }
                });
            }

            const bool isEmpty = tiles.empty();
            MapSelection::setSelectedTiles(std::move(tiles));

            if (isEmpty)
            {
                gMapSelectFlags.unset(MapSelectFlag::enableConstruct);
                gMapSelectFlags.unset(MapSelectFlag::green);
            }
            else
            {
                gMapSelectFlags.set(MapSelectFlag::enableConstruct);
            }

            return JS_UNDEFINED;
        }

    private:
        static std::optional<CoordsXY> GetCoordsXY(JSContext* ctx, JSValueConst jsCoords)
        {
            if (JS_IsObject(jsCoords))
            {
                auto x = JS::ToOptionalInt(ctx, jsCoords, "x");
                auto y = JS::ToOptionalInt(ctx, jsCoords, "y");
                if (x.has_value() && y.has_value())
                {
                    return CoordsXY(x.value(), y.value());
                }
            }
            return std::nullopt;
        }

        static std::optional<MapRange> GetMapRange(JSContext* ctx, JSValueConst jsMapRange)
        {
            using namespace JS;
            if (JS_IsObject(jsMapRange))
            {
                ScopedValue jsLeftTop = GetPropertyStr(ctx, jsMapRange, "leftTop");
                auto leftTop = GetCoordsXY(ctx, jsLeftTop.get());
                if (leftTop.has_value())
                {
                    ScopedValue jsRightBottom = GetPropertyStr(ctx, jsMapRange, "rightBottom");
                    auto rightBottom = GetCoordsXY(ctx, jsRightBottom.get());
                    if (rightBottom.has_value())
                    {
                        return MapRange(leftTop->x, leftTop->y, rightBottom->x, rightBottom->y);
                    }
                }
            }
            return std::nullopt;
        }
    };
} // namespace OpenRCT2::Scripting

#endif

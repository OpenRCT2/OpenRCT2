/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef ENABLE_SCRIPTING

    #include "CustomImages.h"

    #include "ScGraphicsContext.hpp"

    #include <openrct2/Context.h>
    #include <openrct2/drawing/Drawing.Sprite.h>
    #include <openrct2/drawing/Image.h>
    #include <openrct2/drawing/ImageImporter.h>
    #include <openrct2/drawing/NewDrawing.h>
    #include <openrct2/drawing/X8DrawingEngine.h>
    #include <thirdparty/base64.hpp>

using namespace OpenRCT2::Drawing;

namespace OpenRCT2::Scripting
{
    enum class PixelDataKind
    {
        unknown,
        raw,
        rle,
        palette,
        png
    };

    enum class PixelDataPaletteKind
    {
        none,
        keep,
        closest,
        dither
    };

    struct PixelData
    {
        PixelDataKind Type;
        int32_t Width;
        int32_t Height;
        int32_t Stride;
        PixelDataPaletteKind Palette;
        JS::ScopedValue Data;
    };

    struct AllocatedImageList
    {
        std::shared_ptr<Plugin> Owner;
        ImageList Range;
    };

    static std::vector<AllocatedImageList> _allocatedImages;

    static void FreeImages(ImageList range)
    {
        for (ImageIndex i = 0; i < range.Count; i++)
        {
            auto index = range.BaseId + i;
            auto g1 = GfxGetG1Element(index);
            if (g1 != nullptr)
            {
                // Free pixel data
                delete[] g1->offset;

                // Replace slot with empty element
                G1Element empty{};
                GfxSetG1Element(index, &empty);
            }
        }
        GfxObjectFreeImages(range.BaseId, range.Count);
    }

    std::optional<ImageList> AllocateCustomImages(const std::shared_ptr<Plugin>& plugin, uint32_t count)
    {
        std::vector<G1Element> images;
        images.resize(count);

        auto base = GfxObjectAllocateImages(images.data(), count);
        if (base == kImageIndexUndefined)
        {
            return {};
        }
        auto range = ImageList(base, count);

        AllocatedImageList item;
        item.Owner = plugin;
        item.Range = range;
        _allocatedImages.push_back(std::move(item));
        return range;
    }

    bool FreeCustomImages(const std::shared_ptr<Plugin>& plugin, ImageList range)
    {
        auto it = std::find_if(
            _allocatedImages.begin(), _allocatedImages.end(),
            [&plugin, range](const AllocatedImageList& item) { return item.Owner == plugin && item.Range == range; });
        if (it == _allocatedImages.end())
        {
            return false;
        }

        FreeImages(it->Range);
        _allocatedImages.erase(it);
        return true;
    }

    bool DoesPluginOwnImage(const std::shared_ptr<Plugin>& plugin, ImageIndex index)
    {
        auto it = std::find_if(
            _allocatedImages.begin(), _allocatedImages.end(),
            [&plugin, index](const AllocatedImageList& item) { return item.Owner == plugin && item.Range.Contains(index); });
        return it != _allocatedImages.end();
    }

    static void FreeCustomImages(const std::shared_ptr<Plugin>& plugin)
    {
        auto it = _allocatedImages.begin();
        while (it != _allocatedImages.end())
        {
            if (it->Owner == plugin)
            {
                FreeImages(it->Range);
                it = _allocatedImages.erase(it);
            }
            else
            {
                it++;
            }
        }
    }

    void InitialiseCustomImages(ScriptEngine& scriptEngine)
    {
        scriptEngine.SubscribeToPluginStoppedEvent([](std::shared_ptr<Plugin> plugin) -> void { FreeCustomImages(plugin); });
    }

    JS::ScopedValue JSGetImageInfo(JSContext* ctx, ImageIndex id)
    {
        using namespace JS;

        auto* g1 = GfxGetG1Element(id);
        if (g1 == nullptr)
        {
            return ScopedValue(ctx);
        }

        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "id", NewInt32(ctx, id));
        SetPropertyStr(ctx, obj.get(), "offset", ToJSValue(ctx, ScreenCoordsXY{ g1->xOffset, g1->yOffset }));
        SetPropertyStr(ctx, obj.get(), "width", NewInt32(ctx, g1->width));
        SetPropertyStr(ctx, obj.get(), "height", NewInt32(ctx, g1->height));

        SetPropertyStr(ctx, obj.get(), "hasTransparent", NewBool(ctx, g1->flags.has(G1Flag::hasTransparency)));
        SetPropertyStr(ctx, obj.get(), "isRLE", NewBool(ctx, g1->flags.has(G1Flag::hasRLECompression)));
        SetPropertyStr(ctx, obj.get(), "isPalette", NewBool(ctx, g1->flags.has(G1Flag::isPalette)));
        SetPropertyStr(ctx, obj.get(), "noZoom", NewBool(ctx, g1->flags.has(G1Flag::noZoomDraw)));

        if (g1->flags.has(G1Flag::hasZoomSprite))
        {
            SetPropertyStr(ctx, obj.get(), "nextZoomId", NewInt32(ctx, id - g1->zoomedOffset));
        }
        else
        {
            SetPropertyStr(ctx, obj.get(), "nextZoomId", ScopedValue(ctx));
        }
        return obj;
    }

    static std::string_view GetPixelDataTypeForG1(const G1Element& g1)
    {
        if (g1.flags.has(G1Flag::hasRLECompression))
            return "rle";
        else if (g1.flags.has(G1Flag::isPalette))
            return "palette";
        return "raw";
    }

    JS::ScopedValue JSGetImagePixelData(JSContext* ctx, ImageIndex id)
    {
        using namespace JS;

        auto* g1 = GfxGetG1Element(id);
        if (g1 == nullptr)
        {
            return ScopedValue(ctx);
        }
        auto dataSize = G1CalculateDataSize(g1);
        auto type = GetPixelDataTypeForG1(*g1);

        // Copy the G1 data to a JS buffer wrapped in a Uint8Array
        ScopedValue data(ctx, JS_NewUint8ArrayCopy(ctx, g1->offset, dataSize));

        ScopedValue obj = NewObject(ctx);
        SetPropertyStr(ctx, obj.get(), "type", NewString(ctx, type));
        SetPropertyStr(ctx, obj.get(), "width", NewInt32(ctx, g1->width));
        SetPropertyStr(ctx, obj.get(), "height", NewInt32(ctx, g1->height));
        SetPropertyStr(ctx, obj.get(), "data", std::move(data));
        return obj;
    }

    static std::vector<uint8_t> GetDataFromBufferLikeObject(JSContext* ctx, JSValueConst data)
    {
        std::vector<uint8_t> result;
        if (JS_IsArray(data))
        {
            // From array of numbers
            int64_t arrSz = 0;
            JS_GetLength(ctx, data, &arrSz);
            if (arrSz > 0)
            {
                result.reserve(arrSz);
                JS::IterateArray(
                    ctx, data, [&result](JSContext* ctx2, JSValue val) { result.push_back(JS::ToInt(ctx2, val)); });
            }
        }
        else if (JS_IsString(data))
        {
            std::string str = JS::ToStdString(ctx, data);
            result = base64::decode_into<std::vector<uint8_t>>(str);
        }
        else if (JS_GetTypedArrayType(data) == JSTypedArrayEnum::JS_TYPED_ARRAY_UINT8)
        {
            // From Uint8Array
            size_t sz = 0;
            uint8_t* arr = JS_GetUint8Array(ctx, &sz, data);
            if (arr)
            {
                result = std::vector<uint8_t>(arr, arr + sz);
            }
        }
        return result;
    }

    static std::vector<uint8_t> RemovePadding(const std::vector<uint8_t>& srcData, const PixelData& pixelData)
    {
        std::vector<uint8_t> unpadded(pixelData.Width * pixelData.Height, 0);
        auto* src = srcData.data();
        auto* dst = unpadded.data();
        for (int32_t y = 0; y < pixelData.Height; y++)
        {
            std::memcpy(dst, src, pixelData.Width);
            src += pixelData.Stride;
            dst += pixelData.Width;
        }
        return unpadded;
    }

    static ImportMode getImportModeFromPalette(const PixelDataPaletteKind& palette)
    {
        switch (palette)
        {
            case PixelDataPaletteKind::closest:
                return ImportMode::closest;
            case PixelDataPaletteKind::dither:
                return ImportMode::dithering;
            case PixelDataPaletteKind::none:
            case PixelDataPaletteKind::keep:
            default:
                return ImportMode::standard;
        }
    }

    static std::vector<uint8_t> GetBufferFromPixelData(JSContext* ctx, PixelData& pixelData)
    {
        std::vector<uint8_t> imageData;
        switch (pixelData.Type)
        {
            case PixelDataKind::raw:
            {
                auto data = GetDataFromBufferLikeObject(ctx, pixelData.Data.get());
                if (pixelData.Stride != pixelData.Width)
                {
                    // Make sure data is expected size for RemovePadding
                    data.resize(pixelData.Stride * pixelData.Height);
                    data = RemovePadding(data, pixelData);
                }

                // Make sure data is expected size
                data.resize(pixelData.Width * pixelData.Height);
                imageData = std::move(data);
                break;
            }
            case PixelDataKind::rle:
            {
                imageData = GetDataFromBufferLikeObject(ctx, pixelData.Data.get());
                break;
            }
            case PixelDataKind::png:
            {
                auto imageFormat = pixelData.Palette == PixelDataPaletteKind::keep ? ImageFormat::png : ImageFormat::png32;
                auto palette = pixelData.Palette == PixelDataPaletteKind::keep ? Palette::keepIndices : Palette::openRCT2;
                auto importMode = getImportModeFromPalette(pixelData.Palette);
                auto pngData = GetDataFromBufferLikeObject(ctx, pixelData.Data.get());
                auto image = Imaging::ReadFromBuffer(pngData, imageFormat);
                constexpr ImportFlags flags = { ImportFlag::rle };
                ImageImportMeta meta = { { 0, 0 }, palette, flags, importMode };

                ImageImporter importer;
                auto importResult = importer.Import(ImageView(image), meta);

                pixelData.Type = PixelDataKind::rle;
                pixelData.Width = importResult.Element.width;
                pixelData.Height = importResult.Element.height;

                imageData = std::move(importResult.Buffer);
                break;
            }
            default:
                throw JS::RangeException(ctx, "Unsupported pixel data type.");
        }
        return imageData;
    }

    static PixelDataKind PixelDataKindFromJS(const std::string& s)
    {
        if (s == "raw")
            return PixelDataKind::raw;
        if (s == "rle")
            return PixelDataKind::rle;
        if (s == "palette")
            return PixelDataKind::palette;
        if (s == "png")
            return PixelDataKind::png;
        return PixelDataKind::unknown;
    }

    static PixelDataPaletteKind PixelDataPaletteKindFromJS(const std::optional<std::string>& s)
    {
        if (s == "keep")
            return PixelDataPaletteKind::keep;
        if (s == "closest")
            return PixelDataPaletteKind::closest;
        if (s == "dither")
            return PixelDataPaletteKind::dither;
        return PixelDataPaletteKind::none;
    }

    static PixelData GetPixelDataFromJS(JSContext* ctx, JSValue jsPixelData)
    {
        using namespace JS;

        PixelData pixelData;
        pixelData.Type = PixelDataKindFromJS(ToStdString(ctx, jsPixelData, "type"));
        pixelData.Palette = PixelDataPaletteKindFromJS(ToOptionalStdString(ctx, jsPixelData, "palette"));
        pixelData.Width = ToOptionalInt(ctx, jsPixelData, "width").value_or(0);
        pixelData.Height = ToOptionalInt(ctx, jsPixelData, "height").value_or(0);
        pixelData.Stride = ToOptionalInt(ctx, jsPixelData, "stride").value_or(pixelData.Width);
        pixelData.Data = GetPropertyStr(ctx, jsPixelData, "data");
        return pixelData;
    }

    static void ReplacePixelDataForImage(ImageIndex id, const PixelData& pixelData, std::vector<uint8_t>&& data)
    {
        // Setup the g1 element
        G1Element el{};
        auto* lastel = GfxGetG1Element(id);
        if (lastel != nullptr)
        {
            el = *lastel;
            delete[] el.offset;
        }

        // Copy data into new unmanaged uint8_t[]
        auto newData = new uint8_t[data.size()];
        std::memcpy(newData, data.data(), data.size());

        el.offset = newData;
        el.width = pixelData.Width;
        el.height = pixelData.Height;
        el.flags = {};
        if (pixelData.Type == PixelDataKind::rle)
        {
            el.flags.set(G1Flag::hasRLECompression);
        }
        GfxSetG1Element(id, &el);
        DrawingEngineInvalidateImage(id);
    }

    void JSSetPixelData(JSContext* ctx, ImageIndex id, JSValue jsPixelData)
    {
        auto pixelData = GetPixelDataFromJS(ctx, jsPixelData);
        auto newData = GetBufferFromPixelData(ctx, pixelData);
        ReplacePixelDataForImage(id, pixelData, std::move(newData));
    }

    void JSDrawCustomImage(
        JSContext* ctx, ScriptEngine& scriptEngine, ImageIndex id, ScreenSize size, const JS::Callback& callback)
    {
        auto plugin = scriptEngine.GetExecInfo().GetCurrentPlugin();

        auto drawingEngine = std::make_unique<X8DrawingEngine>(GetContext()->GetUiContext());
        RenderTarget rt;
        rt.DrawingEngine = drawingEngine.get();
        rt.width = size.width;
        rt.height = size.height;

        auto createNewImage = false;
        auto g1 = GfxGetG1Element(id);
        if (g1 == nullptr || g1->width != size.width || g1->height != size.height || g1->flags.has(G1Flag::hasRLECompression))
        {
            createNewImage = true;
        }

        if (createNewImage)
        {
            auto bufferSize = size.width * size.height;
            rt.bits = new PaletteIndex[bufferSize];
            std::memset(rt.bits, 0, bufferSize);

            drawingEngine->BeginDraw();

            // Draw the original image if we are creating a new one
            GfxDrawSprite(rt, ImageId(id), { 0, 0 });

            drawingEngine->EndDraw();
        }
        else
        {
            rt.bits = reinterpret_cast<PaletteIndex*>(g1->offset);
        }

        if (callback.IsValid())
        {
            drawingEngine->BeginDraw();
            scriptEngine.ExecutePluginCall(plugin, callback.callback, { gScGraphicsContext.New(ctx, rt) }, false);
            drawingEngine->EndDraw();
        }

        if (createNewImage)
        {
            G1Element newg1{};
            if (g1 != nullptr)
            {
                delete[] g1->offset;
                newg1 = *g1;
            }
            newg1.offset = reinterpret_cast<uint8_t*>(rt.bits);
            newg1.width = size.width;
            newg1.height = size.height;
            newg1.flags = { G1Flag::hasTransparency };
            GfxSetG1Element(id, &newg1);
        }

        DrawingEngineInvalidateImage(id);
    }

} // namespace OpenRCT2::Scripting

#endif

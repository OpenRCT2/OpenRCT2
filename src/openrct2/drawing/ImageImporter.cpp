/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "ImageImporter.h"

#include "../core/Guard.hpp"
#include "../core/Imaging.h"
#include "../core/Json.hpp"

#include <cstring>
#include <stdexcept>
#include <string>

namespace OpenRCT2::Drawing
{
    static consteval auto populateStandardPaletteIndices()
    {
        const GamePalette& palette = kStandardPalette;

        std::array<std::pair<uint32_t, uint8_t>, kStandardPalette.size()> result;

        for (size_t i = 0; i < palette.size(); ++i)
        {
            const auto& colour = palette[i];
            result[i] = { colour.blue << 16 | colour.green << 8 | colour.red, static_cast<uint8_t>(i) };
        }

        std::sort(result.begin(), result.end());

        return result;
    }

    static constexpr int32_t kPaletteTransparent = -1;

    ImageImportResult ImageImporter::Import(const ImageView& image, ImageImportMeta& meta) const
    {
        if (meta.srcSize.width == 0)
            meta.srcSize.width = image.Width;

        if (meta.srcSize.height == 0)
            meta.srcSize.height = image.Height;

        if (meta.srcSize.width > 300 || meta.srcSize.height > 300)
        {
            throw std::invalid_argument("Only images 300x300 or less are supported.");
        }

        if (meta.palette == Palette::keepIndices && image.Depth != 8)
        {
            throw std::invalid_argument("Image is not paletted, it has bit depth of " + std::to_string(image.Depth));
        }
        const bool isRLE = meta.importFlags.has(ImportFlag::rle);

        auto pixels = GetPixels(image, meta);
        auto buffer = isRLE ? EncodeRLE(pixels.data(), meta.srcSize) : EncodeRaw(pixels.data(), meta.srcSize);

        G1Flags flags = { G1Flag::hasTransparency };
        flags.set(G1Flag::hasRLECompression, isRLE);
        G1Element outElement;
        outElement.width = meta.srcSize.width;
        outElement.height = meta.srcSize.height;
        outElement.flags = flags;
        outElement.xOffset = meta.offset.x;
        outElement.yOffset = meta.offset.y;
        outElement.zoomedOffset = meta.zoomedOffset;
        if (meta.importFlags.has(ImportFlag::noDrawOnZoom))
            outElement.flags.set(G1Flag::noZoomDraw);
        if (meta.zoomedOffset != 0)
            outElement.flags.set(G1Flag::hasZoomSprite);

        ImageImportResult result;
        result.Element = outElement;
        result.Buffer = std::move(buffer);
        result.Element.offset = result.Buffer.data();
        return result;
    }

    PaletteImportResult ImageImporter::importJSONPalette(json_t& jPalette) const
    {
        Guard::Assert(jPalette.is_object(), "ImageImporter::importJSONPalette expects parameter jPalette to be an object");

        auto jColours = jPalette["colours"];
        auto numColours = jColours.size();

        std::vector<BGRColour> buffer;
        buffer.reserve(numColours);

        for (auto& jColour : jColours)
        {
            BGRColour colour{};
            if (jColour.is_string())
            {
                colour = parseJSONPaletteColour(Json::GetString(jColour));
            }
            buffer.push_back(colour);
        }

        G1Palette outElement = {};
        outElement.numColours = static_cast<int16_t>(numColours);
        outElement.startIndex = Json::GetNumber<int16_t>(jPalette["index"]);
        outElement.flags = { G1Flag::isPalette };

        PaletteImportResult result;
        result.element = outElement;
        result.buffer = std::move(buffer);
        result.element.palette = result.buffer.data();
        return result;
    }

    BGRColour ImageImporter::parseJSONPaletteColour(const std::string& s) const
    {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        if (s[0] == '#' && s.size() == 7)
        {
            // Expect #RRGGBB
            r = std::stoul(s.substr(1, 2), nullptr, 16) & 0xFF;
            g = std::stoul(s.substr(3, 2), nullptr, 16) & 0xFF;
            b = std::stoul(s.substr(5, 2), nullptr, 16) & 0xFF;
        }
        return { b, g, r };
    }

    std::vector<int32_t> ImageImporter::GetPixels(const ImageView& image, const ImageImportMeta& meta)
    {
        const uint8_t* pixels = image.Pixels.data();
        std::vector<int32_t> buffer;
        buffer.reserve(meta.srcSize.width * meta.srcSize.height);

        // A larger range is needed for proper dithering
        auto palettedSrc = pixels;
        std::unique_ptr<int16_t[]> rgbaSrcBuffer;
        if (meta.palette != Palette::keepIndices)
        {
            rgbaSrcBuffer = std::make_unique<int16_t[]>(meta.srcSize.height * meta.srcSize.width * 4);
        }

        auto rgbaSrc = rgbaSrcBuffer.get();
        if (meta.palette != Palette::keepIndices)
        {
            auto src = pixels + (meta.srcOffset.y * image.Stride) + (meta.srcOffset.x * 4);
            auto dst = rgbaSrc;
            for (auto y = 0; y < meta.srcSize.height; y++)
            {
                for (auto x = 0; x < meta.srcSize.width * 4; x++)
                {
                    *dst = static_cast<int16_t>(*src);
                    src++;
                    dst++;
                }
                src += (image.Stride - (meta.srcSize.width * 4));
            }
        }

        if (meta.palette == Palette::keepIndices)
        {
            palettedSrc += meta.srcOffset.x + meta.srcOffset.y * image.Stride;
            for (auto y = 0; y < meta.srcSize.height; y++)
            {
                for (auto x = 0; x < meta.srcSize.width; x++)
                {
                    int32_t paletteIndex = *palettedSrc;
                    // The 1st index is always transparent
                    if (paletteIndex == 0)
                    {
                        paletteIndex = kPaletteTransparent;
                    }
                    palettedSrc += 1;
                    buffer.push_back(paletteIndex);
                }
                palettedSrc += (image.Stride - meta.srcSize.width);
            }
        }
        else
        {
            for (auto y = 0; y < meta.srcSize.height; y++)
            {
                for (auto x = 0; x < meta.srcSize.width; x++)
                {
                    auto paletteIndex = CalculatePaletteIndex(
                        meta.importMode, rgbaSrc, x, y, meta.srcSize.width, meta.srcSize.height);
                    rgbaSrc += 4;
                    buffer.push_back(paletteIndex);
                }
            }
        }

        return buffer;
    }

    std::vector<uint8_t> ImageImporter::EncodeRaw(const int32_t* pixels, ScreenSize size)
    {
        auto bufferLength = size.width * size.height;
        std::vector<uint8_t> buffer(bufferLength);
        for (auto i = 0; i < bufferLength; i++)
        {
            auto p = pixels[i];
            buffer[i] = (p == kPaletteTransparent ? 0 : static_cast<uint8_t>(p));
        }
        return buffer;
    }

    std::vector<uint8_t> ImageImporter::EncodeRLE(const int32_t* pixels, ScreenSize size)
    {
        struct RLECode
        {
            uint8_t NumPixels{};
            uint8_t OffsetX{};
        };

        auto src = pixels;
        std::vector<uint8_t> buffer((size.height * 2) + (size.width * size.height * 16));

        std::fill_n(buffer.data(), (size.height * 2) + (size.width * size.height * 16), 0x00);
        auto yOffsets = reinterpret_cast<uint16_t*>(buffer.data());
        auto dst = buffer.data() + (size.height * 2);
        for (auto y = 0; y < size.height; y++)
        {
            yOffsets[y] = static_cast<uint16_t>(dst - buffer.data());

            auto previousCode = static_cast<RLECode*>(nullptr);
            auto currentCode = reinterpret_cast<RLECode*>(dst);
            dst += 2;

            auto startX = 0;
            auto npixels = 0;
            bool pushRun = false;
            for (auto x = 0; x < size.width; x++)
            {
                int32_t paletteIndex = *src++;
                if (paletteIndex == kPaletteTransparent)
                {
                    if (npixels != 0)
                    {
                        x--;
                        src--;
                        pushRun = true;
                    }
                }
                else
                {
                    if (npixels == 0)
                    {
                        startX = x;
                    }

                    npixels++;
                    *dst++ = static_cast<uint8_t>(paletteIndex);
                }
                if (npixels == 127 || x == size.width - 1)
                {
                    pushRun = true;
                }

                if (pushRun)
                {
                    if (npixels > 0)
                    {
                        previousCode = currentCode;
                        currentCode->NumPixels = npixels;
                        currentCode->OffsetX = startX;

                        auto isLastPixel = x == size.width - 1;
                        if (isLastPixel)
                        {
                            currentCode->NumPixels |= 0x80;
                        }

                        currentCode = reinterpret_cast<RLECode*>(dst);
                        if (!isLastPixel)
                            dst += 2;
                    }
                    else
                    {
                        if (previousCode == nullptr)
                        {
                            currentCode->NumPixels = 0x80;
                            currentCode->OffsetX = 0;
                        }
                        else
                        {
                            previousCode->NumPixels |= 0x80;
                            dst -= 2;
                        }
                    }

                    startX = 0;
                    npixels = 0;
                    pushRun = false;
                }
            }
        }

        auto bufferLength = static_cast<size_t>(dst - buffer.data());
        buffer.resize(bufferLength);
        return buffer;
    }

    int32_t ImageImporter::CalculatePaletteIndex(
        ImportMode mode, int16_t* rgbaSrc, int32_t x, int32_t y, int32_t width, int32_t height)
    {
        auto paletteIndex = TryGetStandardPaletteIndex(rgbaSrc);
        if ((mode == ImportMode::closest || mode == ImportMode::dithering) && !paletteIndex)
        {
            const auto& palette = kStandardPalette;
            paletteIndex = GetClosestPaletteIndex(palette, rgbaSrc);
            if (mode == ImportMode::dithering)
            {
                const int32_t index = *paletteIndex;
                const auto dr = rgbaSrc[0] - static_cast<int16_t>(palette[index].red);
                const auto dg = rgbaSrc[1] - static_cast<int16_t>(palette[index].green);
                const auto db = rgbaSrc[2] - static_cast<int16_t>(palette[index].blue);

                // We don't want to dither remappable colours with nonremappable colours, etc
                const PaletteIndexType thisIndexType = GetPaletteIndexType(index);

                if (x + 1 < width)
                {
                    if (!TryGetStandardPaletteIndex(rgbaSrc + 4)
                        && thisIndexType == GetPaletteIndexType(GetClosestPaletteIndex(palette, rgbaSrc + 4)))
                    {
                        // Right
                        rgbaSrc[4] += dr * 7 / 16;
                        rgbaSrc[5] += dg * 7 / 16;
                        rgbaSrc[6] += db * 7 / 16;
                    }
                }

                if (y + 1 < height)
                {
                    if (x > 0)
                    {
                        if (!TryGetStandardPaletteIndex(rgbaSrc + 4 * (width - 1))
                            && thisIndexType == GetPaletteIndexType(GetClosestPaletteIndex(palette, rgbaSrc + 4 * (width - 1))))
                        {
                            // Bottom left
                            rgbaSrc[4 * (width - 1)] += dr * 3 / 16;
                            rgbaSrc[4 * (width - 1) + 1] += dg * 3 / 16;
                            rgbaSrc[4 * (width - 1) + 2] += db * 3 / 16;
                        }
                    }

                    // Bottom
                    if (!TryGetStandardPaletteIndex(rgbaSrc + 4 * width)
                        && thisIndexType == GetPaletteIndexType(GetClosestPaletteIndex(palette, rgbaSrc + 4 * width)))
                    {
                        rgbaSrc[4 * width] += dr * 5 / 16;
                        rgbaSrc[4 * width + 1] += dg * 5 / 16;
                        rgbaSrc[4 * width + 2] += db * 5 / 16;
                    }

                    if (x + 1 < width)
                    {
                        if (!TryGetStandardPaletteIndex(rgbaSrc + 4 * (width + 1))
                            && thisIndexType == GetPaletteIndexType(GetClosestPaletteIndex(palette, rgbaSrc + 4 * (width + 1))))
                        {
                            // Bottom right
                            rgbaSrc[4 * (width + 1)] += dr * 1 / 16;
                            rgbaSrc[4 * (width + 1) + 1] += dg * 1 / 16;
                            rgbaSrc[4 * (width + 1) + 2] += db * 1 / 16;
                        }
                    }
                }
            }
        }

        return paletteIndex.value_or(kPaletteTransparent);
    }

    std::optional<int32_t> ImageImporter::TryGetStandardPaletteIndex(const int16_t* colour)
    {
        if (IsTransparentPixel(colour))
        {
            return kPaletteTransparent;
        }
        else
        {
            const int16_t red = colour[0];
            const int16_t green = colour[1];
            const int16_t blue = colour[2];
            // Ensure the colors are in range, so dithered colors don't get false positives
            if (red >= 0 && red <= 255 && green >= 0 && green <= 255 && blue >= 0 && blue <= 255)
            {
                static constexpr auto kIndices = populateStandardPaletteIndices();
                const uint32_t col = blue << 16 | green << 8 | red;

                auto iter = std::lower_bound(
                    kIndices.begin(), kIndices.end(), col, [](const auto& left, uint32_t right) { return left.first < right; });
                if (iter != kIndices.end() && iter->first == col)
                {
                    return iter->second;
                }
            }
        }
        return std::nullopt;
    }

    bool ImageImporter::IsTransparentPixel(const int16_t* colour)
    {
        return colour[3] < 128;
    }

    /**
     * @returns true if palette index is an index not used for a special purpose.
     */
    bool ImageImporter::IsChangablePixel(int32_t paletteIndex)
    {
        PaletteIndexType entryType = GetPaletteIndexType(paletteIndex);
        return entryType != PaletteIndexType::special && entryType != PaletteIndexType::primaryRemap;
    }

    /**
     * @returns the type of palette entry this is.
     */
    ImageImporter::PaletteIndexType ImageImporter::GetPaletteIndexType(int32_t paletteIndex)
    {
        if (paletteIndex <= 9)
            return PaletteIndexType::special;
        if (paletteIndex >= 230 && paletteIndex <= 239)
            return PaletteIndexType::special;
        if (paletteIndex == 255)
            return PaletteIndexType::special;
        if (paletteIndex >= 243 && paletteIndex <= 254)
            return PaletteIndexType::primaryRemap;
        if (paletteIndex >= 202 && paletteIndex <= 213)
            return PaletteIndexType::secondaryRemap;
        if (paletteIndex >= 46 && paletteIndex <= 57)
            return PaletteIndexType::tertiaryRemap;
        return PaletteIndexType::normal;
    }

    int32_t ImageImporter::GetClosestPaletteIndex(const GamePalette& palette, const int16_t* colour)
    {
        auto smallestError = static_cast<uint32_t>(-1);
        auto bestMatch = kPaletteTransparent;
        for (uint32_t x = 0; x < kGamePaletteSize; x++)
        {
            if (IsChangablePixel(x))
            {
                uint32_t error = (static_cast<int16_t>(palette[x].red) - colour[0])
                        * (static_cast<int16_t>(palette[x].red) - colour[0])
                    + (static_cast<int16_t>(palette[x].green) - colour[1])
                        * (static_cast<int16_t>(palette[x].green) - colour[1])
                    + (static_cast<int16_t>(palette[x].blue) - colour[2]) * (static_cast<int16_t>(palette[x].blue) - colour[2]);

                if (smallestError == static_cast<uint32_t>(-1) || smallestError > error)
                {
                    bestMatch = x;
                    smallestError = error;
                }
            }
        }
        return bestMatch;
    }

    ImageImportMeta createImageImportMetaFromJson(json_t& input)
    {
        auto xOffset = Json::GetNumber<int16_t>(input["x"]);
        auto yOffset = Json::GetNumber<int16_t>(input["y"]);
        auto keepPalette = Json::GetString(input["palette"]) == "keep";
        auto palette = keepPalette ? Palette::keepIndices : Palette::openRCT2;
        ImportFlags flags = {};

        auto raw = Json::GetString(input["format"]) == "raw";
        if (!raw)
            flags.set(ImportFlag::rle);

        if (Json::GetBoolean("noDrawOnZoom"))
            flags.set(ImportFlag::noDrawOnZoom);

        auto srcX = Json::GetNumber<int16_t>(input["srcX"]);
        auto srcY = Json::GetNumber<int16_t>(input["srcY"]);
        auto srcWidth = Json::GetNumber<int16_t>(input["srcWidth"]);
        auto srcHeight = Json::GetNumber<int16_t>(input["srcHeight"]);
        auto zoomedOffset = Json::GetNumber<int32_t>(input["zoom"]);

        return ImageImportMeta{ { xOffset, yOffset },    palette,     flags, ImportMode::standard, { srcX, srcY },
                                { srcWidth, srcHeight }, zoomedOffset };
    }
} // namespace OpenRCT2::Drawing

/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "TestData.h"

#include <gtest/gtest.h>
#include <openrct2/core/Path.hpp>
#include <openrct2/drawing/Drawing.Sprite.h>
#include <openrct2/drawing/ImageImporter.h>
#include <string_view>

using namespace OpenRCT2;
using namespace OpenRCT2::Drawing;

class ImageImporterTests : public testing::Test
{
public:
    static std::string GetImagePath(std::string_view name)
    {
        return Path::Combine(TestData::GetBasePath(), u8"images", name);
    }

    static uint32_t GetHash(const void* buffer, size_t bufferLength)
    {
        uint32_t hash = 27;
        for (size_t i = 0; i < bufferLength; i++)
        {
            hash = (13 * hash) + (static_cast<const uint8_t*>(buffer))[i];
        }
        return hash;
    }
};

TEST_F(ImageImporterTests, Import_Logo)
{
    auto logoPath = GetImagePath("logo.png");

    ImageImporter importer;
    auto image = Imaging::ReadFromFile(logoPath, ImageFormat::png32);
    auto meta = ImageImportMeta{ .offset = { 3, 5 } };
    auto result = importer.Import(ImageView(image), meta);

    ASSERT_EQ(result.Buffer.data(), result.Element.offset);
    ASSERT_EQ(128, result.Element.width);
    ASSERT_EQ(128, result.Element.height);
    ASSERT_EQ(3, result.Element.xOffset);
    ASSERT_EQ(5, result.Element.yOffset);
    ASSERT_EQ(0, result.Element.zoomedOffset);

    // Check to ensure RLE data doesn't change unexpectedly.
    // Update expected hash if change is expected.
    ASSERT_NE(nullptr, result.Buffer.data());
    auto hash = GetHash(result.Buffer.data(), result.Buffer.size());
    ASSERT_EQ(uint32_t(0x212A99BC), hash);
}

// Added test for rejecting corrupted dimensions
TEST(G1CalculateDataSizeTest, RejectCorruptedDimensions)
{
    OpenRCT2::G1Element corruptedElement = {};
    corruptedElement.width = -50;
    corruptedElement.height = -50;

    EXPECT_THROW(G1CalculateDataSize(&corruptedElement), std::runtime_error);
}

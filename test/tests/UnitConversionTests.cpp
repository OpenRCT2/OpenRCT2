/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/
#include <gtest/gtest.h>
#include <openrct2/core/UnitConversion.h>

using namespace OpenRCT2;

// For convenience, make all tests share test data.
static constexpr int32_t kUnitConversionTestInt32Data[] = {
    0,
    1,
    -1,
    1000,
    12345678,
    -2500,
    -23456789,
    INT32_MAX / 2,
    INT32_MIN / 2,
    INT32_MAX,
    INT32_MIN,

    // Edge cases of (old, signed) SquaredMetresToSquaredFeet
    INT32_MAX / 11,
    (INT32_MAX / 11 + 1),
    INT32_MIN / 11,
    (INT32_MIN / 11 - 1),

    // Edge cases of MetresToFeet
    INT32_MAX / 840 * 256,
    (INT32_MAX / 840 * 256 + 1),
    INT32_MIN / 840 * 256,
    (INT32_MIN / 840 * 256 - 1),
};

static constexpr uint32_t kUnitConversionTestUInt32Data[] = {
    0,
    1,
    1000,
    12345678,
    INT32_MAX / 2,
    INT32_MAX,
    UINT32_MAX / 2,
    UINT32_MAX,

    // Edge cases of (old, signed) SquaredMetresToSquaredFeet
    INT32_MAX / 11,
    (INT32_MAX / 11 + 1),
    UINT32_MAX / 11,
    (UINT32_MAX / 11 - 1),
};

static constexpr int16_t kUnitConversionTestInt16Data[] = {
    0, 1, -1, 1000, -2500, INT16_MAX / 2, INT16_MIN / 2, INT16_MAX, INT16_MIN,
};

static constexpr uint16_t kUnitConversionTestUInt16Data[] = {
    0, 1, 1000, INT16_MAX / 2, UINT16_MAX / 2, INT16_MAX, UINT16_MAX,
};

template<typename T, size_t N, typename TestedFn, typename ReferenceRn>
static void runTestsForData(const T (&data)[N], TestedFn testedFn, ReferenceRn referenceRn)
{
    for (T value : data)
    {
        SCOPED_TRACE(::testing::Message() << "Input: " << value);

        const auto calculated = testedFn(value);
        const auto expected = referenceRn(value);
        EXPECT_EQ(calculated, expected);
    }
}

TEST(UnitConversionTests, SquaredMetresToSquaredFeet)
{
    auto reference = [](uint32_t value) { return value * 11uLL; };
    runTestsForData(kUnitConversionTestUInt32Data, &SquaredMetresToSquaredFeet, reference);
}

TEST(UnitConversionTests, MetresToFeet)
{
    auto reference = [](int32_t value) { return (value * 840LL) / 256LL; };
    runTestsForData(kUnitConversionTestInt32Data, &MetresToFeet, reference);
}

TEST(UnitConversionTests, FeetToMetres)
{
    auto reference = [](int32_t value) { return (value * 256LL) / 840LL; };
    runTestsForData(kUnitConversionTestInt32Data, &FeetToMetres, reference);
}

TEST(UnitConversionTests, MphToKmph)
{
    auto reference = [](int32_t value) { return (value * 1648LL) >> 10; };
    runTestsForData(kUnitConversionTestInt32Data, &MphToKmph, reference);
}

TEST(UnitConversionTests, MphToDmps)
{
    auto reference = [](int32_t value) { return (value * 73243LL) >> 14; };
    runTestsForData(kUnitConversionTestInt32Data, &MphToDmps, reference);
}

TEST(UnitConversionTests, BaseZToMetres)
{
    auto reference = [](int32_t value) { return static_cast<int64_t>((value / 2LL - 7) * 1.5); };
    runTestsForData(kUnitConversionTestInt16Data, &BaseZToMetres, reference);
}

TEST(UnitConversionTests, MetresToBaseZ)
{
    auto reference = [](int32_t value) { return static_cast<int64_t>(((value / 1.5) + 7) * 2); };
    runTestsForData(kUnitConversionTestInt16Data, &MetresToBaseZ, reference);
}

TEST(UnitConversionTests, HeightUnitsToMetres)
{
    auto reference = [](int32_t value) { return (value * 3LL) >> 2; };
    runTestsForData(kUnitConversionTestInt32Data, &HeightUnitsToMetres, reference);
}

TEST(UnitConversionTests, ToHumanReadableSpeed)
{
    auto reference = [](int32_t value) { return (value * 9LL) >> 18; };
    runTestsForData(kUnitConversionTestInt32Data, &ToHumanReadableSpeed, reference);
}

TEST(UnitConversionTests, ToHumanReadableAirTime)
{
    auto reference = [](int32_t value) { return value * 3LL; };
    runTestsForData(kUnitConversionTestUInt16Data, &ToHumanReadableAirTime, reference);
}

TEST(UnitConversionTests, ToHumanReadableRideLength)
{
    auto reference = [](int32_t value) { return value >> 16; };
    runTestsForData(kUnitConversionTestInt32Data, &ToHumanReadableRideLength, reference);
}

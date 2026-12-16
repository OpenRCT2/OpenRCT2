/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/
#include <gtest/gtest.h>
#include <openrct2/core/BigInt.hpp>

using namespace OpenRCT2;

template<typename T>
class BigInt128Tests : public testing::Test
{
public:
    static T MakeResult(int64_t high, uint64_t low)
    {
        return T(high, low);
    }
};

using BigIntTypes = ::testing::Types<
    BigInt128Base<Detail::GenericImpl>
#if OPENRCT2_BIGINT_IMPL == OPENRCT2_BIGINT_INT128
    ,
    BigInt128Base<Detail::Int128Impl>
#elif OPENRCT2_BIGINT_IMPL == OPENRCT2_BIGINT_MSVC_X64
    ,
    BigInt128Base<Detail::MSVC_X64Impl>
#endif
    >;
TYPED_TEST_SUITE(BigInt128Tests, BigIntTypes);

TYPED_TEST(BigInt128Tests, construct)
{
    const int32_t small = 1234;
    EXPECT_EQ(TypeParam(small), TestFixture::MakeResult(0, 1234));

    const int32_t small_negative = -1234;
    EXPECT_EQ(TypeParam(small_negative), TestFixture::MakeResult(-1, 0xFFFFFFFFFFFFFB2EuLL));

    const int64_t big = 0x0FFFFFFFDDDDDDDDLL;
    EXPECT_EQ(TypeParam(big), TestFixture::MakeResult(0, 0x0FFFFFFFDDDDDDDDuLL));

    const int64_t big_negative = -0x0FFFFFFFDDDDDDDDLL;
    EXPECT_EQ(TypeParam(big_negative), TestFixture::MakeResult(-1, 0xF000000022222223uLL));

    const uint64_t big_unsigned = 0xFFFFFFFFDDDDDDDDuLL;
    EXPECT_EQ(TypeParam(big_unsigned), TestFixture::MakeResult(0, 0xFFFFFFFFDDDDDDDDuLL));
}

TYPED_TEST(BigInt128Tests, compare)
{
    const TypeParam positive_small = TestFixture::MakeResult(0, 50000);
    const TypeParam positive_big = TestFixture::MakeResult(40, 50000);

    const TypeParam negative_small = TestFixture::MakeResult(-1, UINT64_MAX - 49999);
    const TypeParam negative_big = TestFixture::MakeResult(-10, UINT64_MAX - 49999);

    EXPECT_EQ(positive_small, 50000);
    EXPECT_NE(positive_big, 50000);
    EXPECT_EQ(negative_small, -50000);
    EXPECT_NE(negative_big, -50000);

    EXPECT_LT(positive_small, positive_big);
    EXPECT_GT(positive_big, negative_small);
    EXPECT_LE(negative_big, negative_small);
    EXPECT_GE(positive_big, negative_big);
}

TYPED_TEST(BigInt128Tests, getter)
{
    const TypeParam fit_for_int64 = TestFixture::MakeResult(-1, UINT64_MAX - 10);
    EXPECT_EQ(fit_for_int64.TryGetInt64(), -11);
    EXPECT_FALSE(fit_for_int64.TryGetUInt64());

    const TypeParam fit_for_uint64 = TestFixture::MakeResult(0, UINT64_MAX - 10);
    EXPECT_FALSE(fit_for_uint64.TryGetInt64());
    EXPECT_EQ(fit_for_uint64.TryGetUInt64(), UINT64_MAX - 10);

    const TypeParam fit_for_both = TestFixture::MakeResult(0, INT64_MAX);
    EXPECT_EQ(fit_for_both.TryGetInt64(), INT64_MAX);
    EXPECT_EQ(fit_for_both.TryGetUInt64(), uint64_t(INT64_MAX));

    const TypeParam fit_for_neither = TestFixture::MakeResult(1, 0);
    EXPECT_FALSE(fit_for_neither.TryGetInt64());
    EXPECT_FALSE(fit_for_neither.TryGetUInt64());
}

TYPED_TEST(BigInt128Tests, add_sub)
{
    TypeParam regular = INT64_MAX;
    regular += 1;
    EXPECT_EQ(regular, TestFixture::MakeResult(0, INT64_MAX + 1uLL));

    regular -= 10;
    EXPECT_EQ(regular, TestFixture::MakeResult(0, INT64_MAX - 9uLL));

    TypeParam overflow = UINT64_MAX;
    overflow += 3;
    EXPECT_EQ(overflow, TestFixture::MakeResult(1, 2));

    overflow -= 22;
    EXPECT_EQ(overflow, TestFixture::MakeResult(0, UINT64_MAX - 19uLL));

    TypeParam overflow_big = UINT64_MAX;
    overflow_big += UINT64_MAX;
    EXPECT_EQ(overflow_big, TestFixture::MakeResult(1, UINT64_MAX - 1uLL));

    overflow_big += (UINT64_MAX - 3uLL);
    EXPECT_EQ(overflow_big, TestFixture::MakeResult(2, UINT64_MAX - 5uLL));

    overflow_big -= UINT64_MAX;
    EXPECT_EQ(overflow_big, TestFixture::MakeResult(1, UINT64_MAX - 4uLL));

    EXPECT_EQ(
        TestFixture::MakeResult(1, UINT64_MAX) + TestFixture::MakeResult(10, UINT64_MAX),
        TestFixture::MakeResult(12, UINT64_MAX - 1uLL));
    EXPECT_EQ(
        TestFixture::MakeResult(-1, UINT64_MAX) + TestFixture::MakeResult(-10, UINT64_MAX),
        TestFixture::MakeResult(-10, UINT64_MAX - 1uLL));

    EXPECT_EQ(TestFixture::MakeResult(1, UINT64_MAX) - TestFixture::MakeResult(1, 0), TestFixture::MakeResult(0, UINT64_MAX));
    EXPECT_EQ(
        TestFixture::MakeResult(1, UINT64_MAX) - TestFixture::MakeResult(2, 5), TestFixture::MakeResult(-1, UINT64_MAX - 5uLL));
}

TYPED_TEST(BigInt128Tests, negate)
{
    TypeParam positive = TestFixture::MakeResult(2, 45);
    EXPECT_EQ(-positive, TestFixture::MakeResult(-3, ~44uLL));

    TypeParam negative = TestFixture::MakeResult(-1234, 56);
    EXPECT_EQ(-negative, TestFixture::MakeResult(1233, ~55uLL));
}

TYPED_TEST(BigInt128Tests, add_sub_negative)
{
    TypeParam underflow = 0;
    underflow += -1;
    EXPECT_EQ(underflow, TestFixture::MakeResult(-1, UINT64_MAX));

    underflow -= -2;
    EXPECT_EQ(underflow, TestFixture::MakeResult(0, 1));

    TypeParam overflow_then_underflow = UINT64_MAX;
    overflow_then_underflow += 1;
    overflow_then_underflow += -2;

    EXPECT_EQ(overflow_then_underflow, TestFixture::MakeResult(0, UINT64_MAX - 1uLL));

    overflow_then_underflow -= -10;
    EXPECT_EQ(overflow_then_underflow, TestFixture::MakeResult(1, 8));

    TypeParam overflow = UINT64_MAX;
    overflow += UINT64_MAX;
    overflow += -2;

    EXPECT_EQ(overflow, TestFixture::MakeResult(1, UINT64_MAX - 3uLL));

    overflow -= -INT32_MAX;
    EXPECT_EQ(overflow, TestFixture::MakeResult(2, INT32_MAX - 4uLL));

    EXPECT_EQ(
        TestFixture::MakeResult(1, UINT64_MAX) + -TestFixture::MakeResult(10, UINT64_MAX), TestFixture::MakeResult(-9, 0));
    EXPECT_EQ(
        TestFixture::MakeResult(-1, UINT64_MAX) + -TestFixture::MakeResult(-10, UINT64_MAX - 2uLL),
        TestFixture::MakeResult(9, 2));

    EXPECT_EQ(TestFixture::MakeResult(1, UINT64_MAX) - -TestFixture::MakeResult(1, 0), TestFixture::MakeResult(2, UINT64_MAX));
    EXPECT_EQ(TestFixture::MakeResult(1, UINT64_MAX) - -TestFixture::MakeResult(2, 5), TestFixture::MakeResult(4, 4));
}

TYPED_TEST(BigInt128Tests, shift)
{
    TypeParam zero = 0;
    zero <<= 70u;
    EXPECT_EQ(zero, TestFixture::MakeResult(0, 0));

    zero >>= 40u;
    EXPECT_EQ(zero, TestFixture::MakeResult(0, 0));

    TypeParam small = UINT16_MAX;
    small <<= 48u;
    EXPECT_EQ(small, TestFixture::MakeResult(0, 0xFFFF000000000000uLL));

    small >>= 47u;
    EXPECT_EQ(small, TestFixture::MakeResult(0, 2 * UINT16_MAX));

    TypeParam big = TestFixture::MakeResult(1, 7);
    big <<= 16u;
    EXPECT_EQ(big, TestFixture::MakeResult(0x10000, 0x70000));

    big >>= 90u;
    EXPECT_EQ(big, TestFixture::MakeResult(0, 0));

    TypeParam overflow_left = 100;
    overflow_left <<= 64u;
    EXPECT_EQ(overflow_left, TestFixture::MakeResult(100, 0));
    overflow_left <<= 64u;
    EXPECT_EQ(overflow_left, TestFixture::MakeResult(0, 0));

    TypeParam overflow_right = TestFixture::MakeResult(5000, 4000);
    overflow_right >>= 64u;
    EXPECT_EQ(overflow_right, TestFixture::MakeResult(0, 5000));
    overflow_right >>= 64u;
    EXPECT_EQ(overflow_right, TestFixture::MakeResult(0, 0));

    // Test sign extending
    TypeParam negative = -2;
    negative >>= 1u;
    EXPECT_EQ(negative, TestFixture::MakeResult(-1, UINT64_MAX));

    negative >>= 100u;
    EXPECT_EQ(negative, TestFixture::MakeResult(-1, UINT64_MAX));
}

TYPED_TEST(BigInt128Tests, mul)
{
    TypeParam zero = 0;
    zero *= 865;
    EXPECT_EQ(zero, TestFixture::MakeResult(0, 0));

    TypeParam small = UINT16_MAX;
    small *= UINT16_MAX;
    EXPECT_EQ(small, TestFixture::MakeResult(0, uint64_t(UINT16_MAX) * UINT16_MAX));

    TypeParam mid = UINT64_MAX;
    mid *= UINT32_MAX;
    EXPECT_EQ(mid, TestFixture::MakeResult(0xFFFFFFFE, 0xFFFFFFFF00000001uLL));

    TypeParam big = TestFixture::MakeResult(1, 7);
    big *= INT32_MIN;
    EXPECT_EQ(big, TestFixture::MakeResult(-2147483649LL, 0xFFFFFFFC80000000uLL));

    TypeParam min = TestFixture::MakeResult(0, 7);
    min *= INT64_MIN;
    EXPECT_EQ(min, TestFixture::MakeResult(-4, 0x8000000000000000uLL));

    TypeParam negative = TestFixture::MakeResult(-1, UINT64_MAX - 6);
    negative *= 3;
    EXPECT_EQ(negative, TestFixture::MakeResult(-1, UINT64_MAX - 20));
}

TYPED_TEST(BigInt128Tests, mul_overflow)
{
    EXPECT_EQ(TestFixture::MakeResult(1, 7) * INT64_MIN, TestFixture::MakeResult(0x7FFFFFFFFFFFFFFCLL, 0x8000000000000000uLL));
    EXPECT_EQ(TestFixture::MakeResult(56, 7890123) * INT64_MAX, TestFixture::MakeResult(3945005, 0x7FFFFFFFFF879B35uLL));
}

TYPED_TEST(BigInt128Tests, div)
{
    TypeParam zero = 0;
    zero /= 53;
    EXPECT_EQ(zero, TestFixture::MakeResult(0, 0));

    TypeParam verysmall = INT64_MAX;
    verysmall /= UINT8_MAX;
    EXPECT_EQ(verysmall, TestFixture::MakeResult(0, 0x0080808080808080uLL));

    TypeParam negative_verysmall = INT64_MIN;
    negative_verysmall /= UINT8_MAX;
    EXPECT_EQ(negative_verysmall, TestFixture::MakeResult(-1, 0xFF7F7F7F7F7F7F80uLL));

    TypeParam small = UINT64_MAX;
    small /= UINT8_MAX;
    EXPECT_EQ(small, TestFixture::MakeResult(0, 0x0101010101010101uLL));

    TypeParam mid = TestFixture::MakeResult(5, 5000);
    mid /= UINT32_MAX;
    EXPECT_EQ(mid, TestFixture::MakeResult(0, 0x500000005uLL));

    EXPECT_EQ(TestFixture::MakeResult(5, 5000) / TestFixture::MakeResult(1, 23), 5);
    EXPECT_EQ(TestFixture::MakeResult(5, 5000) / TestFixture::MakeResult(-1, 23), -5);

    TypeParam negative_dividend = TestFixture::MakeResult(-100, 0);
    negative_dividend /= 237;
    EXPECT_EQ(negative_dividend, TestFixture::MakeResult(-1, 0x93FBADE83C7D4CB2uLL));

    TypeParam negative_divisor = TestFixture::MakeResult(100, 0);
    negative_divisor /= -237;
    EXPECT_EQ(negative_divisor, TestFixture::MakeResult(-1, 0x93FBADE83C7D4CB2uLL));

    TypeParam negative_both = TestFixture::MakeResult(-100, 0);
    negative_both /= -237;
    EXPECT_EQ(negative_both, TestFixture::MakeResult(0, 0x6C045217C382B34EuLL));
}

TYPED_TEST(BigInt128Tests, mod)
{
    // Most of these tests are duplicated to test the % operator returning integral values

    TypeParam zero = 0;
    EXPECT_EQ(zero % 53, 0);
    zero %= 53;
    EXPECT_EQ(zero, TestFixture::MakeResult(0, 0));

    TypeParam verysmall = INT64_MAX;
    EXPECT_EQ(verysmall % UINT8_MAX, 127);
    verysmall %= UINT8_MAX;
    EXPECT_EQ(verysmall, TestFixture::MakeResult(0, 127));

    TypeParam negative_verysmall = INT64_MIN;
    EXPECT_EQ(negative_verysmall % UINT8_MAX, -128);
    negative_verysmall %= UINT8_MAX;
    EXPECT_EQ(negative_verysmall, TestFixture::MakeResult(-1, UINT64_MAX - 127));

    TypeParam small = UINT64_MAX;
    EXPECT_EQ(small % UINT8_MAX, 0);
    small %= UINT8_MAX;
    EXPECT_EQ(small, TestFixture::MakeResult(0, 0));

    TypeParam mid = TestFixture::MakeResult(5, 5000);
    EXPECT_EQ(mid % UINT32_MAX, 5005);
    mid %= UINT32_MAX;
    EXPECT_EQ(mid, TestFixture::MakeResult(0, 5005));

    EXPECT_EQ(TestFixture::MakeResult(5, 5000) % TestFixture::MakeResult(1, 23), 4885);
    EXPECT_EQ(TestFixture::MakeResult(5, 5000) % TestFixture::MakeResult(-1, 23), 5115);

    TypeParam negative_dividend = TestFixture::MakeResult(-100, 0);
    EXPECT_EQ(negative_dividend % 237, -202);
    negative_dividend %= 237;
    EXPECT_EQ(negative_dividend, TestFixture::MakeResult(-1, UINT64_MAX - 201));

    TypeParam negative_divisor = TestFixture::MakeResult(100, 0);
    EXPECT_EQ(negative_divisor % -237, 202);
    negative_divisor %= -237;
    EXPECT_EQ(negative_divisor, TestFixture::MakeResult(0, 202));

    TypeParam negative_both = TestFixture::MakeResult(-100, 0);
    EXPECT_EQ(negative_both % -237, -202);
    negative_both %= -237;
    EXPECT_EQ(negative_both, TestFixture::MakeResult(-1, UINT64_MAX - 201));
}

TYPED_TEST(BigInt128Tests, divmod)
{
    // Same as above, but testing the DivMod operation, with div and mod simultaneously

    TypeParam zero = 0;
    EXPECT_EQ(zero.DivMod(53), 0);
    EXPECT_EQ(zero, 0);

    TypeParam verysmall = INT64_MAX;
    EXPECT_EQ(verysmall.DivMod(UINT8_MAX), 127);
    EXPECT_EQ(verysmall, TestFixture::MakeResult(0, 0x0080808080808080uLL));

    TypeParam negative_verysmall = INT64_MIN;
    EXPECT_EQ(negative_verysmall.DivMod(UINT8_MAX), -128);
    EXPECT_EQ(negative_verysmall, TestFixture::MakeResult(-1, 0xFF7F7F7F7F7F7F80uLL));

    TypeParam small = UINT64_MAX;
    EXPECT_EQ(small.DivMod(UINT8_MAX), 0);
    EXPECT_EQ(small, TestFixture::MakeResult(0, 0x0101010101010101uLL));

    TypeParam mid = TestFixture::MakeResult(5, 5000);
    EXPECT_EQ(mid.DivMod(UINT32_MAX), 5005);
    EXPECT_EQ(mid, TestFixture::MakeResult(0, 0x500000005uLL));

    auto divmod_a = DivMod(TestFixture::MakeResult(5, 5000), TestFixture::MakeResult(1, 23));
    EXPECT_EQ(divmod_a.quot, 5);
    EXPECT_EQ(divmod_a.rem, 4885);

    auto divmod_b = DivMod(TestFixture::MakeResult(5, 5000), TestFixture::MakeResult(-1, 23));
    EXPECT_EQ(divmod_b.quot, -5);
    EXPECT_EQ(divmod_b.rem, 5115);

    TypeParam negative_dividend = TestFixture::MakeResult(-100, 0);
    EXPECT_EQ(negative_dividend.DivMod(237), -202);
    EXPECT_EQ(negative_dividend, TestFixture::MakeResult(-1, 0x93FBADE83C7D4CB2uLL));

    TypeParam negative_divisor = TestFixture::MakeResult(100, 0);
    EXPECT_EQ(negative_divisor.DivMod(-237), 202);
    EXPECT_EQ(negative_divisor, TestFixture::MakeResult(-1, 0x93FBADE83C7D4CB2uLL));

    TypeParam negative_both = TestFixture::MakeResult(-100, 0);
    EXPECT_EQ(negative_both.DivMod(-237), -202);
    EXPECT_EQ(negative_both, TestFixture::MakeResult(0, 0x6C045217C382B34EuLL));
}

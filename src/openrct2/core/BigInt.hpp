/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define OPENRCT2_BIGINT_GENERIC 0
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define OPENRCT2_BIGINT_INT128 1
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define OPENRCT2_BIGINT_MSVC_X64 2

#ifndef OPENRCT2_BIGINT_IMPL
    #if defined(__SIZEOF_INT128__)
        #define OPENRCT2_BIGINT_IMPL OPENRCT2_BIGINT_INT128
    #elif defined(_MSC_VER) && defined(_M_X64) && !defined(_M_ARM64EC)
        #define OPENRCT2_BIGINT_IMPL OPENRCT2_BIGINT_MSVC_X64
    #else
        #define OPENRCT2_BIGINT_IMPL OPENRCT2_BIGINT_GENERIC
    #endif
#endif

#if OPENRCT2_BIGINT_IMPL == OPENRCT2_BIGINT_MSVC_X64
    #include <immintrin.h>
#endif

// Need to forward declare the test fixture so it can use private class members
template<typename U>
class BigInt128Tests;

// Basic 128-bit signed integer type, leveraging intrinsics where possible.

// For now, only the most basic operations needed for the current use cases are implemented:
// * Addition
// * Subtraction
// * Multiplication
// * Division
// * Modulo
// * DivMod method that divides in-place and returns the remainder
// * Free DivMod function that returns (quot, rem), like std::div
// * Negation
// * Bit shifts (no negative counts)
namespace OpenRCT2
{
    namespace Detail
    {
        // Helpers

        // Checks if U can fit in T without data loss
        template<typename SrcT, typename DestT>
        concept FitsIn = std::numeric_limits<SrcT>::is_integer
            && std::numeric_limits<SrcT>::digits <= std::numeric_limits<DestT>::digits;

        template<typename T, typename StorageT>
        constexpr bool StorageInRange(const StorageT& storage)
        {
            return storage >= std::numeric_limits<T>::min() && storage <= std::numeric_limits<T>::max();
        }

        // Storage types

        struct GenericStorage
        {
            constexpr GenericStorage() = default;
            constexpr GenericStorage(int64_t high, uint64_t low)
                : _high(high)
                , _low(low)
            {
            }

            template<std::integral T>
            constexpr GenericStorage(T value)
                : _high(value < 0 ? -1 : 0)
                , _low(uint64_t(value))
            {
            }

            constexpr auto operator<=>(const GenericStorage&) const = default;

            constexpr int64_t TruncateToInt64() const
            {
                return static_cast<int64_t>(_low);
            }

            constexpr uint64_t TruncateToUInt64() const
            {
                return _low;
            }

            int64_t _high;
            uint64_t _low;
        };

#if OPENRCT2_BIGINT_IMPL == OPENRCT2_BIGINT_INT128
        struct Int128Storage
        {
            constexpr Int128Storage() = default;
            constexpr Int128Storage(int64_t high, uint64_t low)
                : _value(__int128(high) << 64 | low)
            {
            }

            template<std::integral T>
            constexpr Int128Storage(T value)
                : _value(value)
            {
            }

            constexpr Int128Storage(__int128 value)
                : _value(value)
            {
            }

            constexpr auto operator<=>(const Int128Storage&) const = default;

            constexpr int64_t TruncateToInt64() const
            {
                return static_cast<int64_t>(_value);
            }

            constexpr uint64_t TruncateToUInt64() const
            {
                return static_cast<uint64_t>(_value);
            }

            __int128 _value;
        };
#endif

        // Implementations. Generic implementation is always available

        struct GenericImpl
        {
            using StorageT = GenericStorage;

            static void Add(StorageT& lhs, const StorageT& rhs)
            {
                lhs._low += rhs._low;
                if (lhs._low < rhs._low)
                {
                    ++lhs._high;
                }
                lhs._high += rhs._high;
            }

            static void Sub(StorageT& lhs, const StorageT& rhs)
            {
                const uint64_t old = lhs._low;
                lhs._low -= rhs._low;
                if (old < rhs._low)
                {
                    --lhs._high;
                }
                lhs._high -= rhs._high;
            }

            template<std::unsigned_integral T>
            static void Shl(StorageT& lhs, T rhs)
            {
                if (rhs >= 64u)
                {
                    lhs._high = static_cast<int64_t>(lhs._low << (rhs - 64));
                    lhs._low = 0;
                }
                else
                {
                    lhs._high = (lhs._high << rhs) | (lhs._low >> (64 - rhs));
                    lhs._low <<= rhs;
                }
            }

            template<std::unsigned_integral T>
            static void Shr(StorageT& lhs, T rhs)
            {
                if (rhs >= 64u)
                {
                    const int64_t sign = lhs._high < 0 ? -1 : 0;
                    lhs._low = static_cast<uint64_t>(lhs._high >> (rhs - 64));
                    lhs._high = sign;
                }
                else
                {
                    lhs._low = (lhs._low >> rhs) | (lhs._high << (64 - rhs));
                    lhs._high >>= rhs;
                }
            }

            static void Mul(StorageT& lhs, const StorageT& rhs)
            {
                // Each value is treated as four 32-bit values, and we calculate cross products of all parts that do not
                // overflow past 128 bits (sum of ranks is less than 4).
                const uint32_t a[4] = { static_cast<uint32_t>(lhs._low & 0xFFFFFFFFu), static_cast<uint32_t>(lhs._low >> 32),
                                        static_cast<uint32_t>(static_cast<uint64_t>(lhs._high) & 0xFFFFFFFFu),
                                        static_cast<uint32_t>(static_cast<uint64_t>(lhs._high) >> 32) };

                const uint32_t b[4] = { static_cast<uint32_t>(rhs._low & 0xFFFFFFFFu), static_cast<uint32_t>(rhs._low >> 32),
                                        static_cast<uint32_t>(static_cast<uint64_t>(rhs._high) & 0xFFFFFFFFu),
                                        static_cast<uint32_t>(static_cast<uint64_t>(rhs._high) >> 32) };

                uint32_t output[4]{};
                for (std::size_t i = 0; i < 4; ++i)
                {
                    uint64_t carry = 0;
                    for (std::size_t j = 0; i + j < 4; ++j)
                    {
                        const uint64_t cross = static_cast<uint64_t>(a[i]) * b[j] + output[i + j] + carry;
                        output[i + j] = static_cast<uint32_t>(cross & 0xFFFFFFFFu);
                        carry = (cross >> 32);
                    }
                }

                lhs._low = output[0] | (static_cast<uint64_t>(output[1]) << 32);
                lhs._high = static_cast<int64_t>(output[2] | (static_cast<uint64_t>(output[3]) << 32));
            }

            static std::pair<StorageT, StorageT> DivMod(StorageT dividend, StorageT divisor)
            {
                // Special case - if dividend and divisor both fit within 64 bits, just divide directly
                using IntegralT = decltype(dividend._high);
                if (StorageInRange<IntegralT>(dividend) && StorageInRange<IntegralT>(divisor))
                {
                    const IntegralT lhs = static_cast<IntegralT>(dividend._low);
                    const IntegralT rhs = static_cast<IntegralT>(divisor._low);
                    return { lhs / rhs, lhs % rhs };
                }

                // Remember the signs of both dividend and divisor, and do unsigned division.
                const bool dividendNegative = dividend._high < 0;
                const bool divisorNegative = divisor._high < 0;

                if (dividendNegative)
                {
                    StorageT tmp = 0;
                    Sub(tmp, dividend);
                    dividend = tmp;
                }

                if (divisorNegative)
                {
                    StorageT tmp = 0;
                    Sub(tmp, divisor);
                    divisor = tmp;
                }

                auto result = LongDiv(dividend, divisor);

                // Restore the correct signs
                if (dividendNegative != divisorNegative)
                {
                    StorageT tmp = 0;
                    Sub(tmp, result.first);
                    result.first = tmp;
                }

                if (dividendNegative)
                {
                    StorageT tmp = 0;
                    Sub(tmp, result.second);
                    result.second = tmp;
                }
                return result;
            }

            template<typename ShiftImpl = GenericImpl>
            static std::pair<StorageT, StorageT> LongDiv(const StorageT& dividend, const StorageT& divisor)
            {
                StorageT quotient = 0, remainder = 0;

                size_t i = 0;
                if (dividend._high != 0)
                {
                    i = 128u - std::countl_zero(static_cast<uint64_t>(dividend._high));
                }
                else if (dividend._low != 0)
                {
                    i = 64u - std::countl_zero(dividend._low);
                }

                for (; i > 0; --i)
                {
                    const std::size_t bitNum = i - 1;
                    ShiftImpl::Shl(remainder, 1u);

                    if (bitNum >= 64)
                    {
                        remainder._low |= (static_cast<uint64_t>(dividend._high) >> (bitNum - 64)) & 1;
                    }
                    else
                    {
                        remainder._low |= (dividend._low >> bitNum) & 1;
                    }

                    if (remainder >= divisor)
                    {
                        ShiftImpl::Sub(remainder, divisor);
                        if (bitNum >= 64)
                        {
                            quotient._high |= (1uLL << (bitNum - 64));
                        }
                        else
                        {
                            quotient._low |= (1uLL << bitNum);
                        }
                    }
                }
                return { quotient, remainder };
            }
        };

#if OPENRCT2_BIGINT_IMPL == OPENRCT2_BIGINT_INT128
        struct Int128Impl
        {
            using StorageT = Int128Storage;

            static void Add(StorageT& lhs, const StorageT& rhs)
            {
                lhs._value += rhs._value;
            }

            static void Sub(StorageT& lhs, const StorageT& rhs)
            {
                lhs._value -= rhs._value;
            }

            static void Neg(StorageT& lhs)
            {
                lhs._value = -lhs._value;
            }

            template<std::unsigned_integral T>
            static void Shl(StorageT& lhs, T rhs)
            {
                lhs._value <<= rhs;
            }

            template<std::unsigned_integral T>
            static void Shr(StorageT& lhs, T rhs)
            {
                lhs._value >>= rhs;
            }

            static void Mul(StorageT& lhs, const StorageT& rhs)
            {
                lhs._value *= rhs._value;
            }

            static void Div(StorageT& lhs, const StorageT& rhs)
            {
                lhs._value /= rhs._value;
            }

            static void Mod(StorageT& lhs, const StorageT& rhs)
            {
                lhs._value %= rhs._value;
            }

            static std::pair<StorageT, StorageT> DivMod(const StorageT& dividend, const StorageT& divisor)
            {
                return { dividend._value / divisor._value, dividend._value % divisor._value };
            }
        };
#endif

#if OPENRCT2_BIGINT_IMPL == OPENRCT2_BIGINT_MSVC_X64
        struct MSVC_X64Impl
        {
            using StorageT = GenericStorage;

            static void Add(StorageT& lhs, const StorageT& rhs)
            {
                unsigned char carry = _addcarry_u64(0, lhs._low, rhs._low, &lhs._low);

                unsigned long long high;
                _addcarry_u64(
                    carry, static_cast<unsigned long long>(lhs._high), static_cast<unsigned long long>(rhs._high), &high);
                lhs._high = static_cast<int64_t>(high);
            }

            static void Sub(StorageT& lhs, const StorageT& rhs)
            {
                unsigned char carry = _subborrow_u64(0, lhs._low, rhs._low, &lhs._low);

                unsigned long long high;
                _subborrow_u64(
                    carry, static_cast<unsigned long long>(lhs._high), static_cast<unsigned long long>(rhs._high), &high);
                lhs._high = static_cast<int64_t>(high);
            }

            template<std::unsigned_integral T>
            static void Shl(StorageT& lhs, T rhs)
            {
                if (rhs >= 64u)
                {
                    lhs._high = static_cast<int64_t>(lhs._low << (rhs - 64));
                    lhs._low = 0;
                }
                else
                {
                    const uint64_t low = lhs._low << rhs;
                    const uint64_t high = __shiftleft128(lhs._low, lhs._high, static_cast<unsigned char>(rhs));
                    lhs._low = low;
                    lhs._high = static_cast<int64_t>(high);
                }
            }

            template<std::unsigned_integral T>
            static void Shr(StorageT& lhs, T rhs)
            {
                if (rhs >= 64u)
                {
                    const int64_t sign = lhs._high < 0 ? -1 : 0;
                    lhs._low = static_cast<uint64_t>(lhs._high >> (rhs - 64));
                    lhs._high = sign;
                }
                else
                {
                    lhs._low = __shiftright128(lhs._low, lhs._high, static_cast<unsigned char>(rhs));
                    lhs._high >>= rhs;
                }
            }

            static void Mul(StorageT& lhs, const StorageT& rhs)
            {
                // a.low x b.low
                uint64_t p0_hi;
                uint64_t p0_low = _umul128(lhs._low, rhs._low, &p0_hi);

                // a.low x b.high
                uint64_t p1_hi;
                uint64_t p1_low = _umul128(lhs._low, static_cast<unsigned long long>(rhs._high), &p1_hi);

                // a.high x b.low
                uint64_t p2_hi;
                uint64_t p2_low = _umul128(static_cast<unsigned long long>(lhs._high), rhs._low, &p2_hi);

                // a.high x b.high overflows past 128 bits, so we don't need it

                lhs._low = p0_low;
                lhs._high = static_cast<int64_t>(p0_hi + p1_low + p2_low);
            }

            static std::pair<StorageT, StorageT> DivMod(StorageT dividend, const StorageT& divisor)
            {
                // For the intrinsics path, the divisor must fit in 64 bits, *not* including the sign (if any).
                // Therefore, its range is technically (-UINT64_MAX; UINT64_MAX);
                const bool divisorHas64bitMag = divisor > StorageT(-1, 0) && divisor < StorageT(1, 0);
                if (!divisorHas64bitMag)
                {
                    // Fall back to a generic implementation, but using our instrinsics for shifts.
                    return GenericImpl::LongDiv<MSVC_X64Impl>(dividend, divisor);
                }

                // Remember the signs of both dividend and divisor, and do unsigned division.
                const bool dividendNegative = dividend._high < 0;
                const bool divisorNegative = divisor._high < 0;

                if (dividendNegative)
                {
                    StorageT tmp = 0;
                    Sub(tmp, dividend);
                    dividend = tmp;
                }

                uint64_t unsignedDivisor;
                if (divisorNegative)
                {
                    StorageT tmp = 0;
                    Sub(tmp, divisor);
                    unsignedDivisor = static_cast<uint64_t>(tmp._low);
                }
                else
                {
                    unsignedDivisor = static_cast<uint64_t>(divisor._low);
                }

                const uint64_t quotientHigh = static_cast<uint64_t>(dividend._high) / unsignedDivisor;
                const uint64_t partRemainder = static_cast<uint64_t>(dividend._high) % unsignedDivisor;

                uint64_t remainder;
                const uint64_t quotientLow = _udiv128(partRemainder, dividend._low, unsignedDivisor, &remainder);

                StorageT quotient(quotientHigh, quotientLow);

                // Restore the correct signs
                if (dividendNegative != divisorNegative)
                {
                    StorageT tmp = 0;
                    Sub(tmp, quotient);
                    quotient = tmp;
                }

                int64_t signedRemainder;
                if (dividendNegative)
                {
                    signedRemainder = -static_cast<int64_t>(remainder);
                }
                else
                {
                    signedRemainder = static_cast<int64_t>(remainder);
                }
                return { quotient, signedRemainder };
            }
        };
#endif

    } // namespace Detail

    template<typename Impl>
    class BigInt128Base
    {
    public:
        using ImplT = Impl;
        using StorageT = typename ImplT::StorageT;

        constexpr BigInt128Base() = default;

        template<std::integral T>
        constexpr BigInt128Base(T value)
            : _storage(value)
        {
        }

        constexpr auto operator<=>(const BigInt128Base&) const = default;

        BigInt128Base& operator+=(const BigInt128Base& rhs)
        {
            ImplT::Add(_storage, rhs._storage);
            return *this;
        }

        friend BigInt128Base operator+(BigInt128Base lhs, const BigInt128Base& rhs)
        {
            lhs += rhs;
            return lhs;
        }

        BigInt128Base& operator-=(const BigInt128Base& rhs)
        {
            ImplT::Sub(_storage, rhs._storage);
            return *this;
        }

        BigInt128Base operator-() const
        {
            if constexpr (requires { ImplT::Neg(_storage); })
            {
                BigInt128Base result = *this;
                ImplT::Neg(result._storage);
                return result;
            }
            else
            {
                return 0 - *this;
            }
        }

        friend BigInt128Base operator-(BigInt128Base lhs, const BigInt128Base& rhs)
        {
            lhs -= rhs;
            return lhs;
        }

        BigInt128Base& operator*=(const BigInt128Base& rhs)
        {
            ImplT::Mul(_storage, rhs._storage);
            return *this;
        }

        friend BigInt128Base operator*(BigInt128Base lhs, const BigInt128Base& rhs)
        {
            lhs *= rhs;
            return lhs;
        }

        BigInt128Base& operator/=(const BigInt128Base& rhs)
        {
            if constexpr (requires { ImplT::Div(_storage, rhs._storage); })
            {
                ImplT::Div(_storage, rhs._storage);
            }
            else
            {
                this->_storage = ImplT::DivMod(_storage, rhs._storage).first;
            }
            return *this;
        }

        friend BigInt128Base operator/(BigInt128Base lhs, const BigInt128Base& rhs)
        {
            lhs /= rhs;
            return lhs;
        }

        BigInt128Base& operator%=(const BigInt128Base& rhs)
        {
            if constexpr (requires { ImplT::Mod(_storage, rhs._storage); })
            {
                ImplT::Mod(_storage, rhs._storage);
            }
            else
            {
                this->_storage = ImplT::DivMod(_storage, rhs._storage).second;
            }
            return *this;
        }

        template<Detail::FitsIn<int64_t> T>
        friend int64_t operator%(BigInt128Base lhs, T rhs)
        {
            lhs %= rhs;
            return lhs.TruncateToInt64();
        }

        friend BigInt128Base operator%(BigInt128Base lhs, const BigInt128Base& rhs)
        {
            lhs %= rhs;
            return lhs;
        }

        BigInt128Base DivMod(const BigInt128Base& rhs)
        {
            auto result = ImplT::DivMod(_storage, rhs._storage);
            _storage = result.first;
            return BigInt128Base(result.second);
        }

        template<Detail::FitsIn<int64_t> T>
        int64_t DivMod(T rhs)
        {
            auto result = ImplT::DivMod(_storage, rhs);
            _storage = result.first;
            return result.second.TruncateToInt64();
        }

        friend auto DivMod(const BigInt128Base& lhs, const BigInt128Base& rhs)
        {
            struct DivT
            {
                BigInt128Base quot;
                BigInt128Base rem;
            } result;
            result.quot = lhs;
            result.rem = result.quot.DivMod(rhs);
            return result;
        }

        template<Detail::FitsIn<int64_t> T>
        friend auto DivMod(const BigInt128Base& lhs, T rhs)
        {
            struct DivT
            {
                BigInt128Base quot;
                int64_t rem;
            } result;
            result.quot = lhs;
            result.rem = result.quot.DivMod(rhs);
            return result;
        }

        template<std::unsigned_integral T>
        BigInt128Base& operator<<=(T rhs)
        {
            ImplT::Shl(_storage, rhs);
            return *this;
        }

        template<std::unsigned_integral T>
        friend BigInt128Base operator<<(BigInt128Base lhs, T rhs)
        {
            lhs <<= rhs;
            return lhs;
        }

        template<std::unsigned_integral T>
        BigInt128Base& operator>>=(T rhs)
        {
            ImplT::Shr(_storage, rhs);
            return *this;
        }

        template<std::unsigned_integral T>
        friend BigInt128Base operator>>(BigInt128Base lhs, T rhs)
        {
            lhs >>= rhs;
            return lhs;
        }

        constexpr int64_t TruncateToInt64() const
        {
            return _storage.TruncateToInt64();
        }

        constexpr uint64_t TruncateToUInt64() const
        {
            return _storage.TruncateToUInt64();
        }

        // Gets the value as int64_t if it wouldn't truncate, otherwise empty
        constexpr std::optional<int64_t> TryGetInt64() const
        {
            return StorageInRange<int64_t>(_storage) ? std::make_optional(_storage.TruncateToInt64()) : std::nullopt;
        }

        constexpr std::optional<uint64_t> TryGetUInt64() const
        {
            return StorageInRange<uint64_t>(_storage) ? std::make_optional(_storage.TruncateToUInt64()) : std::nullopt;
        }

    private:
        StorageT _storage;

        constexpr explicit BigInt128Base(const StorageT& storage)
            : _storage(storage)
        {
        }

        // Helpers for tests
        template<typename U>
        friend class ::BigInt128Tests;

        constexpr BigInt128Base(int64_t high, uint64_t low)
            : _storage(high, low)
        {
        }
    };

#if OPENRCT2_BIGINT_IMPL == OPENRCT2_BIGINT_INT128
    using BigInt128 = BigInt128Base<Detail::Int128Impl>;
#elif OPENRCT2_BIGINT_IMPL == OPENRCT2_BIGINT_MSVC_X64
    using BigInt128 = BigInt128Base<Detail::MSVC_X64Impl>;
#else
    using BigInt128 = BigInt128Base<Detail::GenericImpl>;
#endif

} // namespace OpenRCT2

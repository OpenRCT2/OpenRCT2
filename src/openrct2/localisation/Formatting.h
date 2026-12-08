/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../core/StringTypes.h"
#include "FormatCodes.h"
#include "StringIdType.h"

#include <concepts>
#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace OpenRCT2
{
    // TODO: find a better spot for this (RCT12.h?)
    constexpr size_t kUserStringMaxLength = 32;

    template<typename T, size_t StackSize = 256, typename TTraits = std::char_traits<T>>
    class FormatBufferBase
    {
        T _storage[StackSize];
        T* _buffer;
        size_t _size;
        // NOTE: Capacity is on purpose uint32_t to have a fixed position for the flag on each architecture.
        uint32_t _capacity;
        TTraits _traits;

        static constexpr uint32_t FlagLocalStorage = (1u << 31);

    public:
        explicit FormatBufferBase()
            : _storage{}
            , _buffer(_storage)
            , _size{}
            , _capacity(FlagLocalStorage | static_cast<uint32_t>(StackSize))
        {
        }

        ~FormatBufferBase()
        {
            if (_capacity & FlagLocalStorage)
                return;
            delete[] _buffer;
        }

        size_t size() const
        {
            return _size;
        }

        size_t capacity() const
        {
            return _capacity & ~FlagLocalStorage;
        }

        void clear()
        {
            _size = 0;
            _buffer[0] = T{};
        }

        const T* data() const
        {
            return _buffer;
        }

        T* data()
        {
            return _buffer;
        }

        template<size_t N>
        auto& operator<<(T const (&v)[N])
        {
            append(v, N);
            return *this;
        }

        auto& operator<<(const T v)
        {
            append(&v, 1);
            return *this;
        }

        auto& operator<<(const T* v)
        {
            if (!v)
                return *this;

            append(v, _traits.length(v));
            return *this;
        }

        auto& operator<<(const std::basic_string_view<T> v)
        {
            append(v.data(), v.size());
            return *this;
        }

        auto& operator<<(const std::basic_string<T>& v)
        {
            append(v.data(), v.size());
            return *this;
        }

        void append(const T* buf, size_t len)
        {
            ensure_capacity(len);

            std::copy(buf, buf + len, _buffer + _size);

            _size += len;
            _buffer[_size] = T{};
        }

    private:
        void ensure_capacity(size_t additionalSize)
        {
            const size_t curSize = size();
            const size_t curCapacity = capacity();
            const bool isLocalStorage = _capacity & FlagLocalStorage;

            if (curSize + additionalSize < curCapacity)
                return;

            const size_t newCapacity = (curCapacity + additionalSize + 1) << 1;

            T* newBuf = new T[newCapacity];
            std::copy(_buffer, _buffer + curSize, newBuf);

            if (!isLocalStorage)
                delete[] _buffer;

            _capacity = static_cast<uint32_t>(newCapacity);
            _buffer = newBuf;
        }
    };

    using FormatBuffer = FormatBufferBase<char>;

    using FormatArg_t = std::variant<int64_t, const char*, std::string>;

    class FmtString
    {
    private:
        std::string _strOwned; // _str may point at _strOwned, so order matters
        std::string_view _str;

    public:
        struct Token
        {
            std::string_view text;
            uint32_t parameter{};
            FormatToken kind{};

            Token() = default;
            Token(FormatToken k, std::string_view s, uint32_t p = 0);
            bool IsLiteral() const;
            bool IsCodepoint() const;
            codepoint_t GetCodepoint() const;
        };

        struct iterator
        {
        private:
            std::string_view str;
            size_t index;
            Token current;

            void update();

        public:
            iterator(std::string_view s, size_t i);
            bool operator==(const iterator& rhs) const;
            bool operator!=(const iterator& rhs) const;
            Token CreateToken(size_t len) const;
            const Token* operator->() const;
            const Token& operator*() const;
            iterator& operator++();
            iterator operator++(int);
        };

        FmtString(std::string&& s);
        FmtString(std::string_view s);
        FmtString(const char* s);
        iterator begin() const;
        iterator end() const;

        std::string WithoutFormatTokens() const;
    };

    void FormatInteger(FormatBuffer& ss, FormatToken token, int64_t arg);
    void FormatInteger(FormatBuffer& ss, FormatToken token, uint64_t arg);
    void FormatArgument(FormatBuffer& ss, FormatToken token, std::string_view arg);

    template<std::integral T>
    inline void FormatArgument(FormatBuffer& ss, FormatToken token, T arg)
    {
        static_assert(!std::same_as<T, bool>, "Unsupported format argument type");
        if constexpr (std::is_signed_v<T>)
        {
            FormatInteger(ss, token, static_cast<int64_t>(arg));
        }
        else
        {
            FormatInteger(ss, token, static_cast<uint64_t>(arg));
        }
    }

    bool IsRealNameStringId(StringId id);
    void FormatRealName(FormatBuffer& ss, StringId id);
    FmtString GetFmtStringById(StringId id);
    FormatBuffer& GetThreadFormatStream();
    size_t CopyStringStreamToBuffer(char* buffer, size_t bufferLen, FormatBuffer& ss);

    void VFormatString(FormatBuffer& ss, const FmtString& fmt, std::format_args args);
    inline std::string VFormatString(const FmtString& fmt, std::format_args args)
    {
        auto& ss = GetThreadFormatStream();
        VFormatString(ss, fmt, std::move(args));
        return ss.data();
    }

    template<typename T>
    concept FormatArgumentTypeImpl = (std::integral<T> && !std::same_as<T, bool>) || std::convertible_to<T, std::string_view>;

    template<typename T>
    concept FormatArgumentType = FormatArgumentTypeImpl<std::remove_cvref_t<T>>;

    template<typename... TArgs>
    inline void FormatString(FormatBuffer& ss, const FmtString& fmt, TArgs&&... argN)
    {
        static_assert((FormatArgumentType<TArgs> && ...), "Unsupported format argument type");
        VFormatString(ss, fmt, std::make_format_args(argN...));
    }

    template<typename... TArgs>
    inline std::string FormatString(const FmtString& fmt, TArgs&&... argN)
    {
        static_assert((FormatArgumentType<TArgs> && ...), "Unsupported format argument type");
        auto& ss = GetThreadFormatStream();
        VFormatString(ss, fmt, std::make_format_args(argN...));
        return ss.data();
    }

    template<typename... TArgs>
    inline size_t FormatStringToBuffer(char* buffer, size_t bufferLen, const FmtString& fmt, TArgs&&... argN)
    {
        static_assert((FormatArgumentType<TArgs> && ...), "Unsupported format argument type");
        auto& ss = GetThreadFormatStream();
        VFormatString(ss, fmt, std::make_format_args(argN...));
        return CopyStringStreamToBuffer(buffer, bufferLen, ss);
    }

    template<typename... TArgs>
    inline void FormatStringID(FormatBuffer& ss, StringId id, TArgs&&... argN)
    {
        static_assert((FormatArgumentType<TArgs> && ...), "Unsupported format argument type");
        auto fmt = GetFmtStringById(id);
        VFormatString(ss, fmt, std::make_format_args(argN...));
    }

    template<typename... TArgs>
    inline std::string FormatStringID(StringId id, TArgs&&... argN)
    {
        static_assert((FormatArgumentType<TArgs> && ...), "Unsupported format argument type");
        return VFormatString(GetFmtStringById(id), std::make_format_args(argN...));
    }

    template<typename... TArgs>
    inline size_t FormatStringID(char* buffer, size_t bufferLen, StringId id, TArgs&&... argN)
    {
        static_assert((FormatArgumentType<TArgs> && ...), "Unsupported format argument type");
        auto& ss = GetThreadFormatStream();
        VFormatString(ss, GetFmtStringById(id), std::make_format_args(argN...));
        return CopyStringStreamToBuffer(buffer, bufferLen, ss);
    }

    std::string FormatStringAny(const FmtString& fmt, const std::vector<FormatArg_t>& args);
    size_t FormatStringAny(char* buffer, size_t bufferLen, const FmtString& fmt, const std::vector<FormatArg_t>& args);

    // TODO: the following three functions should not be used in new code.
    size_t FormatStringLegacy(char* buffer, size_t bufferLen, StringId id, const void* args);
    std::string FormatStringIDLegacy(StringId format, const void* args);
} // namespace OpenRCT2

/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <istream>
#include <span>
#include <streambuf>

template<typename T>
class ISpanStream : public std::istream
{
private:
    class SpanStreambuf : public std::streambuf
    {
    public:
        explicit SpanStreambuf(std::span<const T> data)
        {
            auto* begin = const_cast<char*>(reinterpret_cast<const char*>(data.data()));
            setg(begin, begin, begin + data.size_bytes());
        }
    };

    SpanStreambuf _streambuf;

public:
    ISpanStream(std::span<const T> data)
        : std::istream(&_streambuf)
        , _streambuf(data)
    {
    }
};

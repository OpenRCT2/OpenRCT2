/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "MemoryStream.h"

#include "Guard.hpp"
#include "Memory.hpp"

#include <cinttypes>
#include <utility>

namespace OpenRCT2
{
    MemoryStream::MemoryStream(size_t capacity)
        : _dataCapacity(capacity)
        , _data(Memory::Allocate<uint8_t>(capacity))
    {
    }

    MemoryStream::MemoryStream(void* data, size_t dataSize, AccessFlags access) noexcept
        : _access(access)
        , _dataCapacity(dataSize)
        , _dataSize(dataSize)
        , _data(static_cast<uint8_t*>(data))
    {
    }

    MemoryStream::MemoryStream(MemoryStream&& mv) noexcept
        : _access(mv._access)
        , _dataCapacity(std::exchange(mv._dataCapacity, 0))
        , _dataSize(std::exchange(mv._dataSize, 0))
        , _data(std::exchange(mv._data, nullptr))
        , _position(std::exchange(mv._position, 0))
    {
    }

    MemoryStream::~MemoryStream()
    {
        if (_access.has(MemoryAccess::owner))
            Memory::Free(_data);
    }

    MemoryStream MemoryStream::createCopy(std::span<const uint8_t> data)
    {
        MemoryStream result(data.size());
        if (!data.empty())
        {
            std::memcpy(result._data, data.data(), data.size());
            result._dataSize = data.size();
        }
        return result;
    }

    MemoryStream& MemoryStream::operator=(MemoryStream&& mv) noexcept
    {
        MemoryStream tmp(std::move(mv));

        using std::swap;
        swap(_access, tmp._access);
        swap(_dataCapacity, tmp._dataCapacity);
        swap(_dataSize, tmp._dataSize);
        swap(_data, tmp._data);
        swap(_position, tmp._position);

        return *this;
    }

    void MemoryStream::SetPosition(uint64_t position)
    {
        if (position > _dataSize)
        {
            char msg[256];
            std::snprintf(
                msg, sizeof(msg), "Attempted to set position to %" PRIu64 ", stream length %zu.", position, _dataSize);
            throw IOException(msg);
        }
        _position = static_cast<size_t>(position);
    }

    void MemoryStream::Seek(int64_t offset, StreamSeekOrigin origin)
    {
        switch (origin)
        {
            default:
            case StreamSeekOrigin::begin:
                SetPosition(offset);
                break;
            case StreamSeekOrigin::current:
                SetPosition(_position + offset);
                break;
            case StreamSeekOrigin::end:
                SetPosition(_dataSize + offset);
                break;
        }
    }

    void MemoryStream::Read(void* buffer, uint64_t length)
    {
        if (_position + length > _dataSize)
        {
            char msg[256];
            std::snprintf(
                msg, sizeof(msg), "Attempted to read past end of stream. Position: %zu, Length: %" PRIu64 ", DataSize: %zu.",
                _position, length, _dataSize);
            throw IOException(msg);
        }

        std::memcpy(buffer, _data + _position, length);
        _position += static_cast<size_t>(length);
    }

    uint64_t MemoryStream::TryRead(void* buffer, uint64_t length)
    {
        uint64_t bytesToRead = std::min(length, static_cast<uint64_t>(_dataSize - _position));
        std::memcpy(buffer, _data + _position, static_cast<size_t>(bytesToRead));
        _position += static_cast<size_t>(bytesToRead);
        return bytesToRead;
    }

    void MemoryStream::Write(const void* buffer, uint64_t length)
    {
        EnsureWriteCapacity(length);
        std::memcpy(_data + _position, buffer, length);
        _position += static_cast<size_t>(length);
        _dataSize = std::max(_dataSize, _position);
    }

    void MemoryStream::Clear()
    {
        _dataSize = 0;
        _position = 0;
    }

    const void* MemoryStream::ReadDirect(size_t length)
    {
        if (_position + length > _dataSize)
        {
            char msg[256];
            std::snprintf(
                msg, sizeof(msg), "Attempted to read past end of stream. Position: %zu, Length: %zu, DataSize: %zu.", _position,
                length, _dataSize);
            throw IOException(msg);
        }

        const void* readPosition = _data + _position;
        _position += length;
        return readPosition;
    }

    void* MemoryStream::WriteDirectStart(size_t maxLength)
    {
        EnsureWriteCapacity(maxLength);
        return _data + _position;
    }

    void MemoryStream::WriteDirectCommit(size_t length)
    {
        Guard::Assert(_dataCapacity >= _position + length);
        _position += length;
        _dataSize = std::max(_dataSize, _position);
    }

    void MemoryStream::CopyFromStream(IStream& stream, uint64_t length)
    {
        EnsureWriteCapacity(length);
        // Copy directly into storage to avoid intermediate buffer
        stream.Read(_data + _position, length);
        _position += static_cast<size_t>(length);
        _dataSize = std::max(_dataSize, _position);
    }

    void MemoryStream::EnsureWriteCapacity(uint64_t length)
    {
        if (_position + static_cast<size_t>(length) > _dataCapacity)
        {
            if (_access.has(MemoryAccess::owner))
            {
                // resize to the larger of the requested capacity and double the current capacity, with a minimum of 8.
                size_t newCapacity = std::max(_position + static_cast<size_t>(length), _dataCapacity * 2);
                newCapacity = std::max<size_t>(newCapacity, 8);

                _dataCapacity = newCapacity;
                _data = Memory::Reallocate(_data, _dataCapacity);
            }
            else
            {
                throw IOException("Attempted to write past end of stream.");
            }
        }
    }

} // namespace OpenRCT2

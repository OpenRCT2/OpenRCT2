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

#include <vector>

namespace OpenRCT2::File
{
    bool Exists(u8string_view path);
    bool Copy(u8string_view srcPath, u8string_view dstPath, bool overwrite);
    bool Delete(u8string_view path);
    bool Move(u8string_view srcPath, u8string_view dstPath);
    std::vector<uint8_t> ReadAllBytes(u8string_view path);
    u8string ReadAllText(u8string_view path);
    std::vector<u8string> ReadAllLines(u8string_view path);
    void WriteAllBytes(u8string_view path, const void* buffer, size_t length);
    /**
     * Like WriteAllBytes, but an existing file is kept until the new one is completely written.
     */
    void ReplaceAllBytes(u8string_view path, const void* buffer, size_t length);
    uint64_t GetLastModified(u8string_view path);
    uint64_t GetSize(u8string_view path);
} // namespace OpenRCT2::File

/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#else
    #include <sys/stat.h>
#endif

#include "../Diagnostic.h"
#include "../platform/Platform.h"
#include "File.h"
#include "FileStream.h"
#include "String.hpp"

namespace OpenRCT2::File
{
    bool Exists(u8string_view path)
    {
        LOG_VERBOSE("Checking if file exists: %s", u8string(path).c_str());
        auto assetCheckResult = Platform::CheckAssetExists(path);
        switch (assetCheckResult)
        {
            case Platform::AssetCheckResult::found:
                return true;
            case Platform::AssetCheckResult::notFound:
                return false;
            case Platform::AssetCheckResult::notApplicable:
            default:
                break;
        }

        fs::path file = fs::u8path(path);
        std::error_code ec;
        const auto result = fs::exists(file, ec);
        return result && ec.value() == 0;
    }

    bool Copy(u8string_view srcPath, u8string_view dstPath, bool overwrite)
    {
        if (!overwrite && Exists(dstPath))
        {
            LOG_WARNING("File::Copy(): Not overwriting %s, because overwrite flag == false", u8string(dstPath).c_str());
            return false;
        }

        std::error_code ec;
        const auto result = fs::copy_file(fs::u8path(srcPath), fs::u8path(dstPath), ec);
        return result && ec.value() == 0;
    }

    bool Delete(u8string_view path)
    {
        std::error_code ec;
        const auto result = fs::remove(fs::u8path(path), ec);
        return result && ec.value() == 0;
    }

    bool Move(u8string_view srcPath, u8string_view dstPath)
    {
        std::error_code ec;
        fs::rename(fs::u8path(srcPath), fs::u8path(dstPath), ec);
        return ec.value() == 0;
    }

    std::vector<uint8_t> ReadAllBytes(u8string_view path)
    {
        FileStream fstream(path, FileMode::open);
        std::vector<uint8_t> result;
        auto fsize = fstream.GetLength();
        if (fsize > SIZE_MAX)
        {
            u8string message = String::stdFormat(
                "'%s' exceeds maximum length of %lld bytes.", u8string(path).c_str(), SIZE_MAX);
            throw IOException(message);
        }
        else
        {
            // Reserve capacity for fsize + 1 to support the caller adding a null terminator if they want (needed for quickjs)
            result.reserve(fsize + 1);
            result.resize(static_cast<size_t>(fsize));
            fstream.Read(result.data(), result.size());
        }
        return result;
    }

    u8string ReadAllText(u8string_view path)
    {
        auto bytes = ReadAllBytes(path);
        // TODO skip BOM
        u8string result(bytes.size(), 0);
        std::copy(bytes.begin(), bytes.end(), result.begin());
        return result;
    }

    std::vector<u8string> ReadAllLines(u8string_view path)
    {
        std::vector<u8string> lines;
        auto data = ReadAllBytes(path);
        auto lineStart = reinterpret_cast<const char*>(data.data());
        auto ch = lineStart;
        char lastC = 0;
        for (size_t i = 0; i < data.size(); i++)
        {
            char c = *ch;
            if (c == '\n' && lastC == '\r')
            {
                // Ignore \r\n
                lineStart = ch + 1;
            }
            else if (c == '\n' || c == '\r')
            {
                lines.emplace_back(lineStart, ch - lineStart);
                lineStart = ch + 1;
            }
            lastC = c;
            ch++;
        }

        // Last line
        lines.emplace_back(lineStart, ch - lineStart);
        return lines;
    }

    void WriteAllBytes(u8string_view path, const void* buffer, size_t length)
    {
        auto fstream = FileStream(path, FileMode::write);
        fstream.Write(buffer, length);
    }

    static void WriteAllBytesAndClose(u8string_view path, const void* buffer, size_t length)
    {
        auto fstream = FileStream(path, FileMode::write);
        fstream.Write(buffer, length);
        fstream.Close();
    }

    void ReplaceAllBytes(u8string_view path, const void* buffer, size_t length)
    {
        auto target = u8string(path);
        const bool targetExists = Exists(target);
        if (targetExists)
        {
            // Replace the file behind a link rather than the link, and fail if it is write-protected.
            if (fs::is_symlink(fs::u8path(target)))
            {
                target = fs::canonical(fs::u8path(target)).u8string();
            }
            FileStream(target, FileMode::append);
        }

        // Replacing the extension keeps the name within the length limit.
        const auto tempPath = fs::u8path(target).replace_extension(".tmp").u8string();
        try
        {
            WriteAllBytesAndClose(tempPath, buffer, length);
        }
        catch (const std::exception&)
        {
            Delete(tempPath);
            throw;
        }

        if (targetExists)
        {
            std::error_code ec;
            fs::permissions(fs::u8path(tempPath), fs::status(fs::u8path(target), ec).permissions(), ec);
        }

        if (!Move(tempPath, target))
        {
            // Windows refuses this while another program has the file open, but there is enough space for it by now.
            Delete(tempPath);
            WriteAllBytesAndClose(target, buffer, length);
        }
    }

    uint64_t GetLastModified(u8string_view path)
    {
        return Platform::GetLastModified(path);
    }

    uint64_t GetSize(u8string_view path)
    {
        return Platform::GetFileSize(path);
    }
} // namespace OpenRCT2::File

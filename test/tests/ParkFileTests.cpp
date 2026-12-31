/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)

    #include <csignal>
    #include <gtest/gtest.h>
    #include <openrct2/Context.h>
    #include <openrct2/GameState.h>
    #include <openrct2/OpenRCT2.h>
    #include <openrct2/core/File.h>
    #include <openrct2/core/FileSystem.hpp>
    #include <openrct2/scenario/Scenario.h>
    #include <openrct2/world/Map.h>
    #include <sys/resource.h>
    #include <unistd.h>

using namespace OpenRCT2;

class ParkFileTests : public testing::Test
{
protected:
    const fs::path _directory = fs::temp_directory_path() / ("openrct2-park-file-" + std::to_string(getpid()));
    const fs::path _park = _directory / "my.park";
    std::unique_ptr<IContext> _context;

    void SetUp() override
    {
        gOpenRCT2Headless = true;
        gOpenRCT2NoGraphics = true;
        _context = CreateContext();
        ASSERT_TRUE(_context->Initialise());
        gameStateInitAll(getGameState(), kDefaultMapSize);

        fs::create_directories(_directory);
        ASSERT_TRUE(Save(_park));
    }

    void TearDown() override
    {
        fs::remove_all(_directory);
    }

    static bool Save(const fs::path& path)
    {
        return ScenarioSave(getGameState(), path.u8string(), {});
    }

    // Writing more than this many bytes to a file fails, like on a full disk.
    static bool SaveWithFileSizeLimit(const fs::path& path, rlim_t limit)
    {
        const auto oldHandler = std::signal(SIGXFSZ, SIG_IGN);
        rlimit oldLimit{};
        getrlimit(RLIMIT_FSIZE, &oldLimit);
        const rlimit newLimit{ limit, oldLimit.rlim_max };
        setrlimit(RLIMIT_FSIZE, &newLimit);
        const bool result = Save(path);
        setrlimit(RLIMIT_FSIZE, &oldLimit);
        std::signal(SIGXFSZ, oldHandler);
        return result;
    }

    size_t NumFiles() const
    {
        return std::distance(fs::directory_iterator(_directory), fs::directory_iterator());
    }
};

TEST_F(ParkFileTests, FailedSaveKeepsOldFile)
{
    const auto oldPark = File::ReadAllBytes(_park.u8string());

    EXPECT_FALSE(SaveWithFileSizeLimit(_park, oldPark.size() / 2));

    EXPECT_EQ(File::ReadAllBytes(_park.u8string()), oldPark);
    EXPECT_EQ(NumFiles(), 1u);
}

TEST_F(ParkFileTests, FailedSaveLeavesNoNewFile)
{
    // Only the last bytes do not fit, which shows when the file is closed.
    EXPECT_FALSE(SaveWithFileSizeLimit(_directory / "new.park", fs::file_size(_park) - 64));

    EXPECT_EQ(NumFiles(), 1u);
}

#endif

/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include <gtest/gtest.h>
#include <openrct2/Context.h>
#include <openrct2/OpenRCT2.h>
#include <openrct2/core/File.h>
#include <openrct2/core/Path.hpp>
#include <openrct2/network/NetworkAction.h>
#include <openrct2/network/NetworkBase.h>
#include <openrct2/network/NetworkConnection.h>
#include <openrct2/network/NetworkPacket.h>
#include <openrct2/network/Socket.h>

using namespace OpenRCT2;
using namespace OpenRCT2::Network;

class MockTcpSocket final : public ITcpSocket
{
public:
    SocketStatus GetStatus() const override
    {
        return _status;
    }
    const char* GetError() const override
    {
        return nullptr;
    }
    const char* GetHostName() const override
    {
        return "127.0.0.1";
    }
    std::string GetIpAddress() const override
    {
        return "127.0.0.1";
    }

    void Listen(uint16_t) override
    {
        _status = SocketStatus::listening;
    }
    void Listen(const std::string&, uint16_t) override
    {
        _status = SocketStatus::listening;
    }
    std::unique_ptr<ITcpSocket> Accept() override
    {
        return nullptr;
    }

    void Connect(const std::string&, uint16_t) override
    {
        _status = SocketStatus::connected;
    }
    void ConnectAsync(const std::string&, uint16_t) override
    {
        _status = SocketStatus::connecting;
    }

    void SetInboundData(const std::vector<uint8_t>& data)
    {
        _inboundData = data;
        _inboundOffset = 0;
    }

    size_t SendData(const void*, size_t size) override
    {
        return size;
    }
    ReadPacket ReceiveData(void* buffer, size_t size, size_t* sizeReceived) override
    {
        if (_inboundOffset >= _inboundData.size())
        {
            *sizeReceived = 0;
            return ReadPacket::noData;
        }
        size_t available = _inboundData.size() - _inboundOffset;
        size_t toCopy = std::min(size, available);
        std::memcpy(buffer, _inboundData.data() + _inboundOffset, toCopy);
        _inboundOffset += toCopy;
        *sizeReceived = toCopy;
        return ReadPacket::success;
    }

    void SetNoDelay(bool) override
    {
    }

    void Finish() override
    {
    }
    void Disconnect() override
    {
        _status = SocketStatus::closed;
    }
    void Close() override
    {
        _status = SocketStatus::closed;
    }

private:
    SocketStatus _status = SocketStatus::connected;
    std::vector<uint8_t> _inboundData;
    size_t _inboundOffset = 0;
};

class NetworkTests : public testing::Test
{
protected:
    void SetUp() override
    {
        gOpenRCT2Headless = true;
        gOpenRCT2NoGraphics = true;
        _context = CreateContext();
        try
        {
            _context->Initialise();
        }
        catch (...)
        {
        }
    }

    std::unique_ptr<IContext> _context;
};

TEST_F(NetworkTests, MapRequestWithoutPlayerDisconnectsAndDoesNotCrash)
{
    NetworkBase network(*_context);

    Connection connection;
    auto mockSocket = std::make_unique<MockTcpSocket>();
    connection.socket = std::move(mockSocket);
    connection.authStatus = Auth::none;
    connection.player = nullptr;

    Packet packet(Command::mapRequest);
    packet << static_cast<uint32_t>(0); // 0 objects

    // Before the fix, this would crash because it accesses connection.player->Name
    // After the fix, it should detect connection.player == nullptr and disconnect.
    network.ServerHandleMapRequest(connection, packet);

    EXPECT_TRUE(connection.shouldDisconnect);
}

class NetworkGroupsTests : public NetworkTests
{
protected:
    void SetUp() override
    {
        Path::CreateDirectory(_userDir);
        auto groupsJson = std::string_view(R"({ "default_group": 0, "groups": [] })");
        File::WriteAllBytes(Path::Combine(_userDir, u8"groups.json"), groupsJson.data(), groupsJson.size());

        gCustomUserDataPath = _userDir;
        NetworkTests::SetUp();
    }

    void TearDown() override
    {
        _context.reset();
        gCustomUserDataPath = {};
        Path::DeleteDirectory(_userDir);
    }

    u8string _userDir = u8"test-empty-groups";
};

TEST_F(NetworkGroupsTests, LoadGroupsWithEmptyGroupsArraySetsUpDefaultGroups)
{
    NetworkBase network(*_context);

    // Before the fix, this aborted with std::out_of_range as there was no host group.
    network.LoadGroups();

    EXPECT_EQ(network.group_list.size(), 3u);
}

TEST_F(NetworkGroupsTests, DefaultUserGroupPermissions)
{
    NetworkBase network(*_context);
    network.LoadGroups();

    const auto* user = network.GetGroupByID(2);
    ASSERT_NE(user, nullptr);

    for (auto permission : {
             Permission::chat,
             Permission::terraform,
             Permission::setWaterLevel,
             Permission::togglePause,
             Permission::createRide,
             Permission::removeRide,
             Permission::buildRide,
             Permission::rideProperties,
             Permission::scenery,
             Permission::path,
             Permission::clearLandscape,
             Permission::guest,
             Permission::staff,
             Permission::parkProperties,
             Permission::parkFunding,
             Permission::toggleSceneryCluster,
             Permission::dragPathArea,
         })
    {
        EXPECT_TRUE(user->canPerformAction(permission));
    }

    for (auto permission : {
             Permission::kickPlayer,
             Permission::modifyGroups,
             Permission::setPlayerGroup,
             Permission::cheat,
             Permission::passwordlessLogin,
             Permission::modifyTile,
             Permission::editScenarioOptions,
         })
    {
        EXPECT_FALSE(user->canPerformAction(permission));
    }
}

TEST(SocketTests, ConnectToClosedPortThrows)
{
    // Nothing listens on port 1 on loopback, so the connection is refused.
    auto socket = CreateTcpSocket();
    EXPECT_ANY_THROW(socket->Connect("127.0.0.1", 1));
    EXPECT_NE(socket->GetStatus(), SocketStatus::connected);
}

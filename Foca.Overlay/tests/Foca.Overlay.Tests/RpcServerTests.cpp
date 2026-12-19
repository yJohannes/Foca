#include "pch.h"

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>

#include <gtest/gtest.h>

#include "Ipc/RpcServer.h"
#include "RpcClient.h"

using Foca::Ipc::RpcServer;
using Json = RpcServer::Json;
using Foca::Tests::Client;
using Foca::Tests::Frame;

namespace
{
    class RpcServerTest : public testing::Test
    {
    protected:
        // Not "Foca", so a running overlay isn't disturbed.
        const std::wstring name_ = L"Foca.Overlay.Tests." + std::to_wstring(::GetCurrentProcessId());
        RpcServer server_{ name_ };
    };
}


TEST_F(RpcServerTest, ReturnsTheResultOfAMethod)
{
    server_.Register("echo", [](const Json& params) { return params.at(0); });
    server_.Start();
    Client client(name_);

    const auto reply = client.Call("echo", { "hello" });

    EXPECT_EQ(reply.at("id"), 1);
    EXPECT_EQ(reply.at("result"), "hello");
}

TEST_F(RpcServerTest, KeepsWorkingAfterErrors)
{
    server_.Register("ping", [](const Json&) { return "pong"; });
    server_.Register("throw", [](const Json&) -> Json { throw std::runtime_error("broken"); });
    server_.Start();
    Client client(name_);

    EXPECT_EQ(client.Call("missing").at("error").at("code"), -32601);
    EXPECT_EQ(client.Call("throw").at("error").at("message"), "broken");

    client.Send(Frame("{not json"));
    EXPECT_EQ(client.Receive().at("error").at("code"), -32700);

    EXPECT_EQ(client.Call("ping").at("result"), "pong");
}

TEST_F(RpcServerTest, HandlesSplitAndCombinedMessages)
{
    server_.Register("echo", [](const Json& params) { return params.at(0); });
    server_.Start();
    Client client(name_);

    const auto first = Frame(R"({"id": 1, "method": "echo", "params": ["a"]})");
    const auto second = Frame(R"({"id": 2, "method": "echo", "params": ["b"]})");

    client.Send(first.substr(0, 10));
    client.Send(first.substr(10) + second);

    EXPECT_EQ(client.Receive().at("result"), "a");
    EXPECT_EQ(client.Receive().at("result"), "b");
}

TEST_F(RpcServerTest, NotifiesTheConnectedClientOnly)
{
    EXPECT_FALSE(server_.Notify("layers.changed", Json::array())) << "Nobody is connected.";

    server_.Register("ping", [](const Json&) { return "pong"; });
    server_.Start();
    Client client(name_);
    client.Call("ping"); // The session has started once this returns.

    EXPECT_TRUE(server_.Notify("layers.changed", Json::array({ 5 })));

    const auto message = client.Receive();
    EXPECT_EQ(message.at("method"), "layers.changed");
    EXPECT_EQ(message.at("params"), Json::array({ 5 }));
    EXPECT_FALSE(message.contains("id"));
}

TEST_F(RpcServerTest, AClientCanReadTheLastMessageAfterTheServerStopped)
{
    server_.Register("ping", [](const Json&) { return "pong"; });
    server_.Start();
    Client client(name_);
    client.Call("ping");

    EXPECT_TRUE(server_.Notify("app.quit", Json::array()));
    server_.Stop();

    EXPECT_EQ(client.Receive().at("method"), "app.quit");
    EXPECT_THROW(client.Receive(), std::runtime_error) << "The pipe is closed.";
}

// OverlayWindow destroys what the handlers use right after Stop().
TEST_F(RpcServerTest, StopWaitsForARunningMethod)
{
    std::atomic<bool> started = false;
    std::atomic<bool> finished = false;

    server_.Register("slow", [&](const Json&)
    {
        started = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        finished = true;
        return true;
    });
    server_.Start();
    Client client(name_);
    client.Send(Frame(R"({"method": "slow"})"));

    for (int i = 0; i < 500 && !started; ++i)
        ::Sleep(10);
    ASSERT_TRUE(started);

    server_.Stop();

    EXPECT_TRUE(finished);
}

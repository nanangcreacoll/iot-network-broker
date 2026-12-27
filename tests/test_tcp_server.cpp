#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <thread>
#include <vector>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <gtest/gtest.h>

#include "core/protocol.hpp"
#include "network/tcp_server.hpp"

namespace
{
	template <typename T>
	void writeBigEndian(std::byte *dst, T value)
	{
		if constexpr (std::endian::native == std::endian::little)
		{
			value = std::byteswap(value);
		}
		std::memcpy(dst, &value, sizeof(T));
	}

	std::vector<std::byte> buildFrame(uint64_t deviceId, uint32_t sequenceId, std::string_view payload)
	{
		std::vector<std::byte> frame(iot::core::ProtocolHeaderSize + payload.size());
		writeBigEndian<uint16_t>(frame.data(), static_cast<uint16_t>(payload.size()));
		writeBigEndian<uint64_t>(frame.data() + 2, deviceId);
		writeBigEndian<uint32_t>(frame.data() + 10, sequenceId);
		std::memcpy(frame.data() + iot::core::ProtocolHeaderSize, payload.data(), payload.size());
		return frame;
	}

	sockaddr_in reserveLoopbackPort()
	{
		int reservation = socket(AF_INET, SOCK_STREAM, 0);
		EXPECT_GE(reservation, 0);
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		EXPECT_EQ(bind(reservation, reinterpret_cast<sockaddr *>(&address), sizeof(address)), 0);
		socklen_t addressLength = sizeof(address);
		EXPECT_EQ(getsockname(reservation, reinterpret_cast<sockaddr *>(&address), &addressLength), 0);
		close(reservation);
		return address;
	}

	std::optional<std::vector<std::byte>> popWithTimeout(
		iot::core::SPSCQueue<std::vector<std::byte>, 1024> &queue,
		std::chrono::milliseconds timeout = std::chrono::seconds(2))
	{
		const auto deadline = std::chrono::steady_clock::now() + timeout;
		while (std::chrono::steady_clock::now() < deadline)
		{
			if (auto frame = queue.pop())
				return frame;
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		return std::nullopt;
	}
} // namespace

TEST(TCPServer, FramesCompletePacket)
{
	const sockaddr_in address = reserveLoopbackPort();

	iot::core::SPSCQueue<std::vector<std::byte>, 1024> queue;
	iot::core::ServerConfig config;
	config.port = ntohs(address.sin_port);
	iot::network::TCPServer server(config, queue);
	server.start();

	int client = socket(AF_INET, SOCK_STREAM, 0);
	ASSERT_GE(client, 0);
	ASSERT_EQ(connect(client, reinterpret_cast<const sockaddr *>(&address), sizeof(address)), 0);

	const auto expected = buildFrame(0x123456789ABCDEF0, 1, "hello");
	ASSERT_EQ(send(client, expected.data(), expected.size(), 0), static_cast<ssize_t>(expected.size()));

	const auto received = popWithTimeout(queue);

	close(client);
	server.stop();
	ASSERT_TRUE(received.has_value());
	ASSERT_EQ(*received, expected);
}

TEST(TCPServer, ReassemblesFragmentedPacket)
{
	const sockaddr_in address = reserveLoopbackPort();

	iot::core::SPSCQueue<std::vector<std::byte>, 1024> queue;
	iot::core::ServerConfig config;
	config.port = ntohs(address.sin_port);
	iot::network::TCPServer server(config, queue);
	server.start();

	int client = socket(AF_INET, SOCK_STREAM, 0);
	ASSERT_GE(client, 0);
	ASSERT_EQ(connect(client, reinterpret_cast<const sockaddr *>(&address), sizeof(address)), 0);

	const auto expected = buildFrame(0xAABBCCDDEEFF0011, 7, "fragmented");
	const std::size_t split = 5; // split inside header
	ASSERT_EQ(send(client, expected.data(), split, 0), static_cast<ssize_t>(split));
	std::this_thread::sleep_for(std::chrono::milliseconds(10));
	ASSERT_EQ(send(client, expected.data() + split, expected.size() - split, 0),
		static_cast<ssize_t>(expected.size() - split));

	const auto received = popWithTimeout(queue);

	close(client);
	server.stop();
	ASSERT_TRUE(received.has_value());
	ASSERT_EQ(*received, expected);
	const auto parsed = iot::core::ProtocolParser::parse(*received);
	ASSERT_TRUE(parsed.has_value());
	EXPECT_EQ(parsed->deviceId, 0xAABBCCDDEEFF0011);
	EXPECT_EQ(parsed->sequenceId, 7u);
	EXPECT_EQ(parsed->payloadAsString(), "fragmented");
}

TEST(TCPServer, SplitsCoalescedPackets)
{
	const sockaddr_in address = reserveLoopbackPort();

	iot::core::SPSCQueue<std::vector<std::byte>, 1024> queue;
	iot::core::ServerConfig config;
	config.port = ntohs(address.sin_port);
	iot::network::TCPServer server(config, queue);
	server.start();

	int client = socket(AF_INET, SOCK_STREAM, 0);
	ASSERT_GE(client, 0);
	ASSERT_EQ(connect(client, reinterpret_cast<const sockaddr *>(&address), sizeof(address)), 0);

	const auto frame1 = buildFrame(1, 10, "first");
	const auto frame2 = buildFrame(2, 11, "second");
	std::vector<std::byte> combined = frame1;
	combined.insert(combined.end(), frame2.begin(), frame2.end());

	ASSERT_EQ(send(client, combined.data(), combined.size(), 0), static_cast<ssize_t>(combined.size()));

	const auto received1 = popWithTimeout(queue);
	const auto received2 = popWithTimeout(queue);

	close(client);
	server.stop();
	ASSERT_TRUE(received1.has_value());
	ASSERT_TRUE(received2.has_value());
	EXPECT_EQ(*received1, frame1);
	EXPECT_EQ(*received2, frame2);
}

TEST(TCPServer, DisconnectsOnInvalidLength)
{
	const sockaddr_in address = reserveLoopbackPort();

	iot::core::SPSCQueue<std::vector<std::byte>, 1024> queue;
	iot::core::ServerConfig config;
	config.port = ntohs(address.sin_port);
	iot::network::TCPServer server(config, queue);
	server.start();

	int client = socket(AF_INET, SOCK_STREAM, 0);
	ASSERT_GE(client, 0);
	ASSERT_EQ(connect(client, reinterpret_cast<const sockaddr *>(&address), sizeof(address)), 0);

	// Stray HTTP request looks like length 0x4745 (18245 > MaxPayloadSize)
	const char badRequest[] = "GET / HTTP/1.1\r\n\r\n";
	ASSERT_EQ(send(client, badRequest, sizeof(badRequest) - 1, 0), static_cast<ssize_t>(sizeof(badRequest) - 1));

	timeval tv{.tv_sec = 2, .tv_usec = 0};
	ASSERT_EQ(setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)), 0);
	char buf[16];
	const ssize_t n = recv(client, buf, sizeof(buf), 0);

	close(client);
	server.stop();
	EXPECT_EQ(n, 0);
	EXPECT_FALSE(queue.pop().has_value());
}

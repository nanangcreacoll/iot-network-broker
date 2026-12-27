#include <chrono>
#include <cstddef>
#include <cstring>
#include <thread>
#include <vector>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <gtest/gtest.h>

#include "network/tcp_server.hpp"

TEST(TCPServer, ForwardsReceivedBytes)
{
	int reservation = socket(AF_INET, SOCK_STREAM, 0);
	ASSERT_GE(reservation, 0);
	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	ASSERT_EQ(bind(reservation, reinterpret_cast<sockaddr *>(&address), sizeof(address)), 0);
	socklen_t addressLength = sizeof(address);
	ASSERT_EQ(getsockname(reservation, reinterpret_cast<sockaddr *>(&address), &addressLength), 0);
	close(reservation);

	iot::core::SPSCQueue<std::vector<std::byte>, 1024> queue;
	iot::core::ServerConfig config;
	config.port = ntohs(address.sin_port);
	iot::network::TCPServer server(config, queue);
	server.start();

	int client = socket(AF_INET, SOCK_STREAM, 0);
	ASSERT_GE(client, 0);
	ASSERT_EQ(connect(client, reinterpret_cast<sockaddr *>(&address), sizeof(address)), 0);
	const char message[] = "hello";
	ASSERT_EQ(send(client, message, sizeof(message), 0), static_cast<ssize_t>(sizeof(message)));

	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
	std::vector<std::byte> received;
	while (received.size() < sizeof(message) && std::chrono::steady_clock::now() < deadline)
	{
		if (auto chunk = queue.pop())
			received.insert(received.end(), chunk->begin(), chunk->end());
		else
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}

	close(client);
	server.stop();
	ASSERT_EQ(received.size(), sizeof(message));
	EXPECT_EQ(std::memcmp(received.data(), message, sizeof(message)), 0);
}

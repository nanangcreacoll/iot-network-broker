#pragma once

#include <cstddef>
#include <cstdint>
#include <thread>
#include <unordered_map>
#include <vector>
#include "core/spsc_queue.hpp"
#include "config.hpp"

namespace iot::network
{
	class TCPServer
	{
	public:
		TCPServer(const iot::core::ServerConfig &config, iot::core::SPSCQueue<std::vector<std::byte>, 1024> &queue);
		~TCPServer();

		TCPServer(const TCPServer &) = delete;
		TCPServer &operator=(const TCPServer &) = delete;

		void start();
		void stop();
	
	private:
		iot::core::ServerConfig cfg;
		int serverFd{-1};
		int epollFd{-1};
		std::atomic<bool> running{false};
		std::thread serverThread;
		iot::core::SPSCQueue<std::vector<std::byte>, 1024> &que;
		std::unordered_map<int, std::vector<std::byte>> clientBuffers;

		void eventLoop();
		bool setNonBlocking(int fd);
		void handleAccept();
		void handleRead(int clientFd);
		void closeClient(int clientFd);
	};
}
#include "tcp_server.hpp"

#include <array>
#include <span>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include "core/protocol.hpp"

namespace iot::network
{
	constexpr std::size_t ReadBufferSize = 4096;
	constexpr int EpollTimeoutMs = 100;

	TCPServer::TCPServer(const iot::core::ServerConfig &config, iot::core::SPSCQueue<std::vector<std::byte>, 1024> &queue)
		: cfg(config), que(queue) {}

	TCPServer::~TCPServer()
	{
		this->stop();
	}

	bool TCPServer::setNonBlocking(int fd)
	{
		auto flags = fcntl(fd, F_GETFL, 0);
		if (flags == -1) return false;
		return fcntl(fd, F_SETFL, flags | O_NONBLOCK) != -1;
	}

	void TCPServer::start()
	{
		this->serverFd = socket(AF_INET, SOCK_STREAM, 0);
		if (this->serverFd < 0)
		{
			throw std::runtime_error("Failed to create socket");
		}

		auto opt = 1;
		setsockopt(this->serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
		
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = INADDR_ANY;
		address.sin_port = htons(this->cfg.port);

		if (bind(this->serverFd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0)
		{
			throw std::runtime_error("Failed to bind socket");
		}

		if (listen(this->serverFd, SOMAXCONN) < 0)
		{
			throw std::runtime_error("Failed to listen on socket");
		}

		this->setNonBlocking(this->serverFd);

		this->epollFd = epoll_create1(0);
		if (this->epollFd < 0)
		{
			throw std::runtime_error("Failed to create epoll instance");
		}

		epoll_event event{};
		event.events = EPOLLIN | EPOLLET; // Edge-triggered non-blocking socket
		event.data.fd = this->serverFd;
		epoll_ctl(this->epollFd, EPOLL_CTL_ADD, this->serverFd, &event);

		this->running.store(true);
		this->serverThread = std::thread(&TCPServer::eventLoop, this);
	}

	void TCPServer::eventLoop()
	{
		std::vector<epoll_event> events(this->cfg.max_epoll_events);

		while (this->running.load())
		{
			auto nfds = epoll_wait(this->epollFd, events.data(), this->cfg.max_epoll_events, EpollTimeoutMs);
			for (int i = 0; i < nfds; ++i)
			{
				if (events[i].data.fd == this->serverFd)
				{
					this->handleAccept();
				}
				else
				{
					this->handleRead(events[i].data.fd);
				}
			}
		}
	}

	void TCPServer::handleAccept()
	{
		while (true)
		{
			sockaddr_in clientAddr{};
			socklen_t clientLen = sizeof(clientAddr);
			auto clientFd = accept(this->serverFd, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
			if (clientFd < 0)
			{
				if (errno == EAGAIN || errno == EWOULDBLOCK) break;
				break;
			}

			this->setNonBlocking(clientFd);
			epoll_event event{};
			event.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
			event.data.fd = clientFd;
			epoll_ctl(this->epollFd, EPOLL_CTL_ADD, clientFd, &event);
		}
	}

	void TCPServer::closeClient(int clientFd)
	{
		epoll_ctl(this->epollFd, EPOLL_CTL_DEL, clientFd, nullptr);
		this->clientBuffers.erase(clientFd);
		close(clientFd);
	}

	void TCPServer::handleRead(int clientFd)
	{
		std::array<std::byte, ReadBufferSize> readBuffer{};
		while (true)
		{
			auto bytesRead = read(clientFd, readBuffer.data(), readBuffer.size());
			if (bytesRead > 0)
			{
				auto &clientBuffer = this->clientBuffers[clientFd];
				const auto count = static_cast<std::ptrdiff_t>(bytesRead);
				clientBuffer.insert(clientBuffer.end(), readBuffer.begin(), readBuffer.begin() + count);

				std::size_t consumed = 0;
				while (consumed < clientBuffer.size())
				{
					const std::span<const std::byte> remaining(
						clientBuffer.data() + consumed,
						clientBuffer.size() - consumed);
					const auto result = iot::core::ProtocolParser::parseFrame(remaining);
					if (result.status == iot::core::ParseStatus::Incomplete)
					{
						break;
					}
					if (result.status == iot::core::ParseStatus::InvalidLength)
					{
						this->closeClient(clientFd);
						return;
					}

					std::vector<std::byte> frame(
						remaining.begin(),
						remaining.begin() + static_cast<std::ptrdiff_t>(result.bytesConsumed));
					while (!this->que.push(frame))
					{
						if (!this->running.load()) return;
						std::this_thread::yield();
					}
					consumed += result.bytesConsumed;
				}

				if (consumed > 0)
				{
					clientBuffer.erase(
						clientBuffer.begin(),
						clientBuffer.begin() + static_cast<std::ptrdiff_t>(consumed));
				}
			}
			else if (bytesRead == 0 || (bytesRead < 0 && errno != EAGAIN && errno != EWOULDBLOCK))
			{
				this->closeClient(clientFd);
				break;
			}
			else
			{
				break;
			}
		}
	}

	void TCPServer::stop()
	{
		if (this->running.exchange(false))
		{
			if (this->serverThread.joinable()) this->serverThread.join();
			for (const auto &[fd, buffer] : this->clientBuffers)
			{
				(void)buffer;
				close(fd);
			}
			this->clientBuffers.clear();
			if (this->epollFd >= 0) close(this->epollFd);
			if (this->serverFd >= 0) close(this->serverFd);
		}
	}
}
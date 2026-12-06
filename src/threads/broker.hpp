#pragma once

#include <atomic>
#include <thread>
#include "core/spsc_queue.hpp"

namespace iot::threads
{
	class Broker
	{
	public:
		Broker(iot::core::SPSCQueue<std::vector<std::byte>, 1024> &queue);

		void start();
		void stop();

	private:
		iot::core::SPSCQueue<std::vector<std::byte>, 1024> &queue;
		std::atomic<bool> running{false};
		std::thread brokerThread;

		void handle();
	};

} // namespace iot::threads
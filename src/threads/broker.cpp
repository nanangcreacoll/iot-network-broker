#include "broker.hpp"

#include <iostream>
#include <atomic>
#include "core/protocol.hpp"

namespace iot::threads
{
	Broker::Broker(iot::core::SPSCQueue<std::vector<std::byte>, 1024> &queue)
		: queue(queue) {}

	void Broker::handle()
	{
		uint64_t processedPackets = 0;
		while (this->running.load()) {
			auto data = this->queue.pop();
			if (!data) {
				std::this_thread::yield();
				continue;
			}

			auto packet = iot::core::ProtocolParser::parse(*data);
			if (packet) {
				processedPackets++;
				std::cout << "Processed Packet #" << processedPackets
						  << " from Device ID: 0x" << std::hex << packet->deviceId
						  << " payload: " << packet->payloadAsString() << std::dec << std::endl;
			}
		}
	}

	void Broker::start()
	{
		this->running.store(true);
		this->brokerThread = std::thread(&Broker::handle, this);
	}

	void Broker::stop()
	{
		this->running.store(false);
		if (this->brokerThread.joinable())
			this->brokerThread.join();
	}
}
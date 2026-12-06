#include <iostream>
#include <csignal>
#include <cstring>
#include "core/spsc_queue.hpp"
#include "core/protocol.hpp"
#include "network/tcp_server.hpp"
#include "threads/broker.hpp"

int main()
{
  std::cout << "Starting IoT Network Broker..." << std::endl;

  constexpr std::size_t QueueSize = 1024;
  constexpr int Port = 8080;

  sigset_t signals;
  sigemptyset(&signals);
  sigaddset(&signals, SIGINT);
  sigaddset(&signals, SIGTERM);
  const int maskResult = pthread_sigmask(SIG_BLOCK, &signals, nullptr);
  if (maskResult != 0)
  {
    std::cerr << "Failed to block shutdown signals: " << std::strerror(maskResult) << std::endl;
    return 1;
  }

  iot::core::SPSCQueue<std::vector<std::byte>, QueueSize> networkToBrokerQueue;
  iot::network::TCPServer server(Port, networkToBrokerQueue);
  iot::threads::Broker broker(networkToBrokerQueue);

  server.start();
  std::cout << "TCP Server started on port " << Port << "." << std::endl;

  broker.start();

  int signal = 0;
  const int waitResult = sigwait(&signals, &signal);
  if (waitResult != 0)
    std::cerr << "Failed to wait for shutdown signal: " << std::strerror(waitResult) << std::endl;

  server.stop();
  broker.stop();

  std::cout << "IoT Network Broker stopped." << std::endl;

  return waitResult == 0 ? 0 : 1;
}

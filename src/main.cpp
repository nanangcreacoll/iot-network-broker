#include <iostream>
#include <csignal>
#include <cstring>
#include <string>
#include "core/spsc_queue.hpp"
#include "core/protocol.hpp"
#include "network/tcp_server.hpp"
#include "network/config.hpp"
#include "threads/broker.hpp"
#include "network/config.hpp"

int main(int argc, char* argv[])
{
  (void)argc;
  (void)argv;

  std::cout << "Starting IoT Network Broker..." << std::endl;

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

  const iot::core::ServerConfig config = iot::core::ConfigLoader::load(iot::core::ConfigLoader::findConfigFile(CONFIG_PATH));

  iot::core::SPSCQueue<std::vector<std::byte>, 1024> networkToBrokerQueue;
  iot::network::TCPServer server(config, networkToBrokerQueue);
  iot::threads::Broker broker(networkToBrokerQueue);

  server.start();
  std::cout << "TCP Server started on port " << config.port << "." << std::endl;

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

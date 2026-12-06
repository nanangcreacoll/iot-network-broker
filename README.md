# IoT Network Broker

This project implements an IoT network broker that processes incoming packets from IoT devices using a custom protocol. The broker uses a single-producer single-consumer (SPSC) queue for efficient inter-thread communication and handles packets in a separate thread.

## Features

- Custom protocol parsing with zero-copy packet views.
- Efficient inter-thread communication using SPSC queue.
- Multi-threaded packet handling.

## Usage

1. Build the project using CMake.
2. Run the broker executable.
3. Connect IoT devices or test clients to send packets to the broker.

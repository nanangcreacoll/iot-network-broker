# IoT Network Broker

This project implements an IoT network broker that processes incoming packets from IoT devices using a custom protocol. The broker uses a single-producer single-consumer (SPSC) queue for efficient inter-thread communication and handles packets in a separate thread.

## Features

- Custom protocol parsing with zero-copy packet views.
- Efficient inter-thread communication using SPSC queue.
- Multi-threaded packet handling.

## Usage

Configure and build the broker with the Release preset, then install it under
`$HOME/.local`:

```sh
cmake --preset Release
cmake --build --preset Release --target iot-network-broker
cmake --install build/Release --prefix "$HOME/.local"
```

Run the installed executable:

```sh
"$HOME/.local/bin/iot-network-broker"
```

Connect IoT devices or test clients to send packets to the broker. To install system-wide instead, use a prefix such as `/usr/local` and run the install command with the permissions required for that directory.

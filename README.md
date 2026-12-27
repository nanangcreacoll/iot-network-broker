# IoT Network Broker

This project implements a C++23 IoT network broker that receives length-prefixed binary frames over TCP, passes complete frames through a single-producer single-consumer (SPSC) queue, and parses them in a dedicated broker thread.

## Features

- **Length-prefixed binary protocol** with zero-copy packet views (`std::span`) and endian-safe decoding.
- **Non-blocking `epoll` TCP server** (edge-triggered) with per-connection stream reassembly for fragmented and coalesced packets.
- **Oversized-frame protection** that closes connections advertising a payload larger than `4096` bytes.
- **Lock-free inter-thread communication** using a fixed-capacity SPSC ring buffer between the network and broker threads.
- **Runtime configuration** loaded from `config.ini`.

## Protocol

Every frame uses a 14-byte big-endian header followed by the payload:

| Offset | Size | Field | Type | Description |
| --- | --- | --- | --- | --- |
| `0` | `2` | `payloadLength` | `uint16` | Payload length in bytes (max `4096`) |
| `2` | `8` | `deviceId` | `uint64` | Device identifier |
| `10` | `4` | `sequenceId` | `uint32` | Packet sequence number |
| `14` | `N` | `payload` | bytes | Packet payload (`N = payloadLength`) |

Because TCP is a byte stream, the server buffers data per connection until a full `14 + payloadLength` byte frame is available, handles multiple frames arriving in a single read, and disconnects clients that send `payloadLength > 4096`.

## Configuration

`config.ini`:

```ini
[network]
port = 8080
max_epoll_events = 64
```

| Key | Default | Description |
| --- | --- | --- |
| `port` | `8080` | TCP port the broker listens on |
| `max_epoll_events` | `64` | Maximum events returned per `epoll_wait` call |

The read buffer size (`4096` bytes), maximum payload size (`4096` bytes), and SPSC queue capacity (`1024` frames) are currently compile-time constants.

The installed executable looks for `config.ini` in the installed data directory, then falls back to `config.ini` in the current working directory. With relative `CMAKE_INSTALL_BINDIR` and `CMAKE_INSTALL_DATADIR` values, lookup also works when the install prefix is changed with `--prefix`. An absolute data directory is used as configured. If only the binary directory is absolute, changing the prefix at install time cannot relocate the data lookup.

## Usage

Configure and build the broker using the `default` preset, then install it under `$HOME/.local` (`CMakePresets.json` defines `default` and `Debug` presets):

```sh
cmake --preset default
cmake --build --preset default --target iot-network-broker
cmake --install build/default --prefix "$HOME/.local"
```

Run the installed executable:

```sh
"$HOME/.local/bin/iot-network-broker"
```

To install system-wide instead, use a prefix such as `/usr/local` and run the install command with the permissions required for that directory.

## Testing

Build and run the unit test suite with the `Debug` preset (enables AddressSanitizer and UndefinedBehaviorSanitizer):

```sh
cmake --preset Debug
cmake --build --preset Debug
ctest --preset Debug --output-on-failure
```

To send sample packets to a running broker on `127.0.0.1:8080`:

```sh
python3 scripts/tests/test_client.py
```

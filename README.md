# Telemetry Pipeline

A C++20/Linux learning project that moves simulated telemetry through a
validated binary protocol, a bounded concurrent queue, and a TCP connection to
a CSV-writing server.

## Current architecture

```text
FakeSensor
  -> Telemetry
  -> 22-byte packet (versioned payload + CRC-16/CCITT-FALSE)
  -> bounded queue
  -> producer/worker threads
  -> TCP client on 127.0.0.1:9000
  -> TCP server validates packet and appends CSV
  -> TCP control commands query status or toggle console logging
```

The sensor is simulated; this project does not yet access Raspberry Pi GPIO,
I2C, SPI, or UART hardware. The TCP server binds only to loopback and handles
one client at a time, but accepts new clients until it receives `SIGINT` or
`SIGTERM`. The packet CRC detects accidental corruption; it is not encryption
or authentication.

## Requirements

- Linux
- C++20 compiler (GCC or Clang)
- CMake 3.16 or newer
- Make or another CMake-supported build tool

On Ubuntu, install the compiler and build tools with:

```sh
sudo apt update
sudo apt install build-essential cmake
```

## Build and test

From the repository root:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Enable AddressSanitizer and UndefinedBehaviorSanitizer in a separate build
directory:

```sh
cmake -S . -B build-sanitize -DTELEMETRY_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

The sanitizers help detect memory errors and undefined behavior during test
runs; they do not prove that a program is free of bugs.

## Run the local TCP demo

Start the server in one terminal:

```sh
./build/telemetry_server
```

By default, the server appends readings to `telemetry.csv` in its working
directory. You can supply a different file:

```sh
./build/telemetry_server /tmp/telemetry.csv
```

Start the client in another terminal:

```sh
./build/telemetry
```

The client produces 12 simulated readings and disconnects. The server prints
valid decoded readings and stores them as CSV, then continues waiting for
another client. Stop the server with Ctrl+C (SIGINT) or `kill -TERM <pid>`
(SIGTERM). It prints a final summary with stored records, invalid sensor
readings, and elapsed run time.

While the server is running, use another terminal for control commands:

```sh
./build/telemetry_control status
./build/telemetry_control logging off
./build/telemetry_control logging on
```

`status` reports the logging state and current storage counters. Logging
commands only change whether validated readings are printed; CSV persistence
continues. The control protocol is versioned and validates command arguments.
It is unauthenticated and safe only for the current loopback-only demo.

In VS Code, **Ctrl+Shift+B** builds the project. The `Run telemetry TCP server`,
`Run telemetry`, `Telemetry status`, `Disable server reading logs`, and
`Run tests` tasks are available through **Tasks: Run Task**.

## Tests and CI

CTest runs focused tests for telemetry packet encoding/decoding, control
protocol validation, queue synchronization, TCP framing/commands, and CSV
append behavior. GitHub Actions builds and runs the tests both normally and
with AddressSanitizer/UndefinedBehaviorSanitizer enabled.

## Protocol summary

Each packet is exactly 22 bytes:

| Offset | Size | Field |
| --- | ---: | --- |
| 0 | 2 | Magic bytes `TL` |
| 2 | 1 | Version (`2`) |
| 3 | 8 | Sequence, unsigned little-endian |
| 11 | 4 | Temperature, IEEE 754 binary32 little-endian |
| 15 | 4 | Voltage, IEEE 754 binary32 little-endian |
| 19 | 1 | Valid flag (`0` or `1`) |
| 20 | 2 | CRC-16/CCITT-FALSE, little-endian |

TCP is a byte stream, so the receiver accumulates exactly 22 bytes per frame;
individual `send()` and `recv()` calls are not assumed to correspond.

Control requests use an 8-byte frame: `TC` magic, version, command byte, and a
32-bit little-endian argument. Status is command `1` with argument `0`; logging
is command `2` with argument `0` (off) or `1` (on). Responses are fixed-size
28-byte `TR` frames containing status, result, stored count, and invalid count.

## Current limitations and next steps

- The server handles one client at a time; a slow client occupies that server
  connection until it disconnects or reaches the five-second packet timeout.
- Service packaging, authentication, encryption, and remote binding are not
  implemented.
- CSV is simple append-only storage, not a database or a multi-writer format.
- The command protocol has no authentication or encryption and is only bound
  to loopback.
- Hardware input is simulated.

Good next improvements are stronger operational testing and, if useful for the
target role, a Raspberry Pi sensor adapter. The adapter should remain separate
so the network, queue, packet, and storage layers are hardware-independent.

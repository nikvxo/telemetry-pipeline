#pragma once

#include "telemetry.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>

inline constexpr std::size_t telemetry_payload_size = 20;
inline constexpr std::size_t telemetry_packet_size =
    telemetry_payload_size + sizeof(std::uint16_t);

// CRC-16/CCITT-FALSE covers the payload and is appended little-endian.
// Parameters: polynomial 0x1021, initial value 0xffff, no reflection, xorout 0.

enum class PacketDecodeError {
    invalid_size,
    invalid_magic,
    unsupported_version,
    invalid_valid_flag,
    checksum_mismatch
};

using PacketDecodeResult = std::variant<Telemetry, PacketDecodeError>;

std::array<std::uint8_t, telemetry_packet_size> encodeTelemetry(
    const Telemetry& telemetry);
PacketDecodeResult decodeTelemetry(std::span<const std::uint8_t> packet);

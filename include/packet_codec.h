#pragma once

#include "telemetry.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>

inline constexpr std::size_t telemetry_packet_size = 20;

enum class PacketDecodeError {
    invalid_size,
    invalid_magic,
    unsupported_version,
    invalid_valid_flag
};

using PacketDecodeResult = std::variant<Telemetry, PacketDecodeError>;

std::array<std::uint8_t, telemetry_packet_size> encodeTelemetry(
    const Telemetry& telemetry);
PacketDecodeResult decodeTelemetry(std::span<const std::uint8_t> packet);

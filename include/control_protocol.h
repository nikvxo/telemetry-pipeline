#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>

inline constexpr std::size_t control_request_size = 8;
inline constexpr std::size_t control_response_size = 28;

enum class ControlCommand : std::uint8_t {
    get_status = 1,
    set_logging = 2
};

enum class ControlError {
    invalid_size,
    invalid_magic,
    unsupported_version,
    unknown_command,
    invalid_argument
};

struct ControlRequest {
    ControlCommand command;
    std::uint32_t argument;
};

struct ControlResponse {
    std::uint8_t status;
    std::uint64_t result;
    std::uint64_t records_stored;
    std::uint64_t invalid_readings;
};

using ControlDecodeResult = std::variant<ControlRequest, ControlError>;

std::array<std::uint8_t, control_request_size> encodeControlRequest(
    ControlCommand command,
    std::uint32_t argument = 0);
ControlDecodeResult decodeControlRequest(std::span<const std::uint8_t> bytes);
std::array<std::uint8_t, control_response_size> encodeControlResponse(
    const ControlResponse& response);
bool decodeControlResponse(std::span<const std::uint8_t> bytes,
                           ControlResponse& response);

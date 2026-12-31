#include "control_protocol.h"

namespace {

constexpr std::uint8_t request_magic_first = 0x54;
constexpr std::uint8_t request_magic_second = 0x43;
constexpr std::uint8_t response_magic_first = 0x54;
constexpr std::uint8_t response_magic_second = 0x52;
constexpr std::uint8_t protocol_version = 1;

void writeLittleEndian(std::span<std::uint8_t> bytes,
                       std::size_t offset,
                       std::uint64_t value,
                       std::size_t count) {
    for (std::size_t index = 0; index < count; ++index) {
        bytes[offset + index] =
            static_cast<std::uint8_t>((value >> (index * 8)) & 0xffU);
    }
}

std::uint64_t readLittleEndian(std::span<const std::uint8_t> bytes,
                               std::size_t offset,
                               std::size_t count) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < count; ++index) {
        value |= static_cast<std::uint64_t>(bytes[offset + index])
                 << (index * 8);
    }
    return value;
}

}  // namespace

std::array<std::uint8_t, control_request_size> encodeControlRequest(
    ControlCommand command,
    std::uint32_t argument) {
    std::array<std::uint8_t, control_request_size> bytes{
        request_magic_first, request_magic_second, protocol_version,
        static_cast<std::uint8_t>(command), 0, 0, 0, 0
    };
    writeLittleEndian(bytes, 4, argument, 4);
    return bytes;
}

ControlDecodeResult decodeControlRequest(
    std::span<const std::uint8_t> bytes) {
    if (bytes.size() != control_request_size) {
        return ControlError::invalid_size;
    }
    if (bytes[0] != request_magic_first ||
        bytes[1] != request_magic_second) {
        return ControlError::invalid_magic;
    }
    if (bytes[2] != protocol_version) {
        return ControlError::unsupported_version;
    }

    const auto command = static_cast<ControlCommand>(bytes[3]);
    const std::uint32_t argument =
        static_cast<std::uint32_t>(readLittleEndian(bytes, 4, 4));
    if (command == ControlCommand::get_status) {
        if (argument != 0) {
            return ControlError::invalid_argument;
        }
        return ControlRequest{command, argument};
    }
    if (command == ControlCommand::set_logging) {
        if (argument > 1) {
            return ControlError::invalid_argument;
        }
        return ControlRequest{command, argument};
    }
    return ControlError::unknown_command;
}

std::array<std::uint8_t, control_response_size> encodeControlResponse(
    const ControlResponse& response) {
    std::array<std::uint8_t, control_response_size> bytes{
        response_magic_first, response_magic_second, protocol_version,
        response.status
    };
    writeLittleEndian(bytes, 4, response.result, 8);
    writeLittleEndian(bytes, 12, response.records_stored, 8);
    writeLittleEndian(bytes, 20, response.invalid_readings, 8);
    return bytes;
}

bool decodeControlResponse(std::span<const std::uint8_t> bytes,
                           ControlResponse& response) {
    if (bytes.size() != control_response_size ||
        bytes[0] != response_magic_first ||
        bytes[1] != response_magic_second ||
        bytes[2] != protocol_version) {
        return false;
    }
    response.status = bytes[3];
    response.result = readLittleEndian(bytes, 4, 8);
    response.records_stored = readLittleEndian(bytes, 12, 8);
    response.invalid_readings = readLittleEndian(bytes, 20, 8);
    return true;
}

#include "packet_codec.h"

#include <bit>
#include <limits>

namespace {

constexpr std::uint8_t magic_first = 0x54;
constexpr std::uint8_t magic_second = 0x4c;
constexpr std::uint8_t packet_version = 1;
constexpr std::size_t sequence_offset = 3;
constexpr std::size_t temperature_offset = 11;
constexpr std::size_t voltage_offset = 15;
constexpr std::size_t valid_offset = 19;

static_assert(sizeof(float) == sizeof(std::uint32_t));
static_assert(std::numeric_limits<float>::is_iec559);

void writeLittleEndian(std::span<std::uint8_t> bytes,
                       std::size_t offset,
                       std::uint64_t value,
                       std::size_t byte_count) {
    for (std::size_t index = 0; index < byte_count; ++index) {
        bytes[offset + index] =
            static_cast<std::uint8_t>((value >> (index * 8)) & 0xffU);
    }
}

std::uint64_t readLittleEndian(std::span<const std::uint8_t> bytes,
                               std::size_t offset,
                               std::size_t byte_count) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < byte_count; ++index) {
        value |= static_cast<std::uint64_t>(bytes[offset + index])
                 << (index * 8);
    }
    return value;
}

}  // namespace

std::array<std::uint8_t, telemetry_packet_size> encodeTelemetry(
    const Telemetry& telemetry) {
    std::array<std::uint8_t, telemetry_packet_size> packet{};
    packet[0] = magic_first;
    packet[1] = magic_second;
    packet[2] = packet_version;

    const std::span<std::uint8_t> bytes{packet};
    writeLittleEndian(bytes, sequence_offset, telemetry.sequence, 8);
    writeLittleEndian(bytes, temperature_offset,
                      std::bit_cast<std::uint32_t>(telemetry.temperature), 4);
    writeLittleEndian(bytes, voltage_offset,
                      std::bit_cast<std::uint32_t>(telemetry.voltage), 4);
    packet[valid_offset] = telemetry.valid ? 1 : 0;

    return packet;
}

PacketDecodeResult decodeTelemetry(std::span<const std::uint8_t> packet) {
    if (packet.size() != telemetry_packet_size) {
        return PacketDecodeError::invalid_size;
    }
    if (packet[0] != magic_first || packet[1] != magic_second) {
        return PacketDecodeError::invalid_magic;
    }
    if (packet[2] != packet_version) {
        return PacketDecodeError::unsupported_version;
    }
    if (packet[valid_offset] > 1) {
        return PacketDecodeError::invalid_valid_flag;
    }

    return Telemetry{
        readLittleEndian(packet, sequence_offset, 8),
        std::bit_cast<float>(static_cast<std::uint32_t>(
            readLittleEndian(packet, temperature_offset, 4))),
        std::bit_cast<float>(static_cast<std::uint32_t>(
            readLittleEndian(packet, voltage_offset, 4))),
        packet[valid_offset] == 1
    };
}

#include "packet_codec.h"

#include <bit>
#include <limits>

namespace {

constexpr std::uint8_t magic_first = 0x54;
constexpr std::uint8_t magic_second = 0x4c;
constexpr std::uint8_t packet_version = 2;
constexpr std::size_t sequence_offset = 3;
constexpr std::size_t temperature_offset = 11;
constexpr std::size_t voltage_offset = 15;
constexpr std::size_t valid_offset = 19;
constexpr std::size_t checksum_offset = telemetry_payload_size;

static_assert(sizeof(float) == sizeof(std::uint32_t));
static_assert(std::numeric_limits<float>::is_iec559);

std::uint16_t calculateCrc16(std::span<const std::uint8_t> bytes) {
    std::uint16_t crc = 0xffff;
    for (const std::uint8_t byte : bytes) {
        crc ^= static_cast<std::uint16_t>(byte) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            if ((crc & 0x8000) != 0) {
                crc = static_cast<std::uint16_t>((crc << 1) ^ 0x1021);
            } else {
                crc = static_cast<std::uint16_t>(crc << 1);
            }
        }
    }
    return crc;
}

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
    const std::span<const std::uint8_t> payload{
        packet.data(), telemetry_payload_size};
    writeLittleEndian(bytes, checksum_offset, calculateCrc16(payload), 2);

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
    const std::span<const std::uint8_t> payload{
        packet.data(), telemetry_payload_size};
    if (readLittleEndian(packet, checksum_offset, 2) !=
        calculateCrc16(payload)) {
        return PacketDecodeError::checksum_mismatch;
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

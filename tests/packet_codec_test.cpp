#include "packet_codec.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <span>
#include <variant>

namespace {

bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

}  // namespace

int main() {
    const Telemetry sample{0x0102030405060708ULL, 20.0f, 3.3f, true};
    const auto packet = encodeTelemetry(sample);
    const std::array<std::uint8_t, telemetry_packet_size> expected{
        0x54, 0x4c, 0x02,
        0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
        0x00, 0x00, 0xa0, 0x41,
        0x33, 0x33, 0x53, 0x40,
        0x01,
        0x7d, 0xca
    };

    bool passed = true;
    passed &= check(packet == expected,
                    "encoding matches the documented layout and CRC");

    const PacketDecodeResult decoded = decodeTelemetry(
        std::span<const std::uint8_t>{packet});
    const auto* decoded_sample = std::get_if<Telemetry>(&decoded);
    passed &= check(decoded_sample != nullptr, "valid packet decodes");
    if (decoded_sample != nullptr) {
        passed &= check(decoded_sample->sequence == sample.sequence,
                        "sequence survives a round trip");
        passed &= check(decoded_sample->temperature == sample.temperature,
                        "temperature survives a round trip");
        passed &= check(decoded_sample->voltage == sample.voltage,
                        "voltage survives a round trip");
        passed &= check(decoded_sample->valid == sample.valid,
                        "valid flag survives a round trip");
    }

    const auto expect_error = [&passed](auto malformed,
                                        PacketDecodeError expected_error,
                                        const char* message) {
        const PacketDecodeResult result = decodeTelemetry(
            std::span<const std::uint8_t>{malformed});
        const auto* error = std::get_if<PacketDecodeError>(&result);
        passed &= check(error != nullptr && *error == expected_error, message);
    };

    std::array<std::uint8_t, telemetry_packet_size - 1> truncated{};
    expect_error(truncated, PacketDecodeError::invalid_size,
                 "truncated packet is rejected");

    auto bad_magic = packet;
    bad_magic[0] = 0;
    expect_error(bad_magic, PacketDecodeError::invalid_magic,
                 "incorrect magic is rejected");

    auto bad_version = packet;
    bad_version[2] = 3;
    expect_error(bad_version, PacketDecodeError::unsupported_version,
                 "unsupported version is rejected");

    auto bad_valid_flag = packet;
    bad_valid_flag[19] = 2;
    expect_error(bad_valid_flag, PacketDecodeError::invalid_valid_flag,
                 "non-boolean valid flag is rejected");

    auto bad_payload = packet;
    bad_payload[11] ^= 0x01;
    expect_error(bad_payload, PacketDecodeError::checksum_mismatch,
                 "payload corruption is rejected by the CRC");

    return passed ? 0 : 1;
}

#include "control_protocol.h"

#include <array>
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
    bool passed = true;

    const auto status_request =
        encodeControlRequest(ControlCommand::get_status);
    const std::array<std::uint8_t, control_request_size> expected_status{
        0x54, 0x43, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00
    };
    passed &= check(status_request == expected_status,
                    "status command uses documented request bytes");

    const ControlDecodeResult decoded_status = decodeControlRequest(
        std::span<const std::uint8_t>{status_request});
    const auto* status = std::get_if<ControlRequest>(&decoded_status);
    passed &= check(status != nullptr &&
                        status->command == ControlCommand::get_status,
                    "status request decodes");

    const auto logging_request =
        encodeControlRequest(ControlCommand::set_logging, 0);
    const ControlDecodeResult decoded_logging = decodeControlRequest(
        std::span<const std::uint8_t>{logging_request});
    const auto* logging = std::get_if<ControlRequest>(&decoded_logging);
    passed &= check(logging != nullptr &&
                        logging->command == ControlCommand::set_logging &&
                        logging->argument == 0,
                    "disable-logging request decodes");

    auto invalid_argument = encodeControlRequest(ControlCommand::set_logging, 2);
    const ControlDecodeResult invalid_result = decodeControlRequest(
        std::span<const std::uint8_t>{invalid_argument});
    const auto* invalid_error = std::get_if<ControlError>(&invalid_result);
    passed &= check(invalid_error != nullptr &&
                        *invalid_error == ControlError::invalid_argument,
                    "logging value outside zero or one is rejected");

    const ControlResponse original{0, 1, 0x0102030405060708ULL, 3};
    const auto response_bytes = encodeControlResponse(original);
    ControlResponse decoded_response{};
    passed &= check(decodeControlResponse(response_bytes, decoded_response),
                    "valid command response decodes");
    passed &= check(decoded_response.status == original.status &&
                        decoded_response.result == original.result &&
                        decoded_response.records_stored ==
                            original.records_stored &&
                        decoded_response.invalid_readings ==
                            original.invalid_readings,
                    "response fields survive round trip");

    auto bad_response = response_bytes;
    bad_response[0] = 0;
    passed &= check(!decodeControlResponse(bad_response, decoded_response),
                    "response with incorrect magic is rejected");

    return passed ? 0 : 1;
}

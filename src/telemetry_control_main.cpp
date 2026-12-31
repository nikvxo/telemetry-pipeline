#include "tcp_telemetry.h"

#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

namespace {

void printUsage() {
    std::cerr << "Usage: telemetry_control status | logging on|off\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) {
        printUsage();
        return 2;
    }

    ControlCommand command;
    std::uint32_t argument = 0;
    const std::string operation = argv[1];
    if (operation == "status" && argc == 2) {
        command = ControlCommand::get_status;
    } else if (operation == "logging" && argc == 3) {
        command = ControlCommand::set_logging;
        const std::string setting = argv[2];
        if (setting == "on") {
            argument = 1;
        } else if (setting != "off") {
            printUsage();
            return 2;
        }
    } else {
        printUsage();
        return 2;
    }

    try {
        TcpTelemetryClient client{telemetry_tcp_port};
        const ControlResponse response = client.sendCommand(command, argument);
        if (response.status != 0) {
            std::cerr << "Server rejected the command\n";
            return 1;
        }

        if (command == ControlCommand::get_status) {
            std::cout << "logging=" << (response.result != 0 ? "on" : "off")
                      << " records_stored=" << response.records_stored
                      << " invalid_readings=" << response.invalid_readings
                      << '\n';
        } else {
            std::cout << "logging=" << (response.result != 0 ? "on" : "off")
                      << '\n';
        }
    } catch (const std::exception& error) {
        std::cerr << "Control request failed: " << error.what() << '\n';
        return 1;
    }

    return 0;
}

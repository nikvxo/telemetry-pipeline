#include "tcp_telemetry.h"

#include <exception>
#include <iostream>

int main() {
    try {
        TcpTelemetryServer server{telemetry_tcp_port};
        std::cout << "Listening on 127.0.0.1:" << server.port() << '\n';
        server.serveOneClient([](const Telemetry& reading) {
            std::cout << "sequence=" << reading.sequence
                      << " temperature=" << reading.temperature
                      << " voltage=" << reading.voltage
                      << " valid=" << std::boolalpha << reading.valid << '\n';
        });
    } catch (const std::exception& error) {
        std::cerr << "Telemetry server failed: " << error.what() << '\n';
        return 1;
    }

    return 0;
}

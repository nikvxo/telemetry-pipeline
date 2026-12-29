#include "tcp_telemetry.h"
#include "telemetry_csv_store.h"

#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc > 2) {
        std::cerr << "Usage: telemetry_server [csv-file]\n";
        return 2;
    }

    const std::string csv_path = argc == 2 ? argv[1] : "telemetry.csv";
    std::uint64_t records_stored = 0;
    std::uint64_t invalid_readings = 0;
    bool server_completed = false;
    const auto started_at = std::chrono::steady_clock::now();

    try {
        TelemetryCsvStore store{csv_path};
        TcpTelemetryServer server{telemetry_tcp_port};
        std::cout << "Listening on 127.0.0.1:" << server.port()
                  << "; appending to " << csv_path << '\n';
        server.serveOneClient([&](const Telemetry& reading) {
            store.append(reading);
            ++records_stored;
            if (!reading.valid) {
                ++invalid_readings;
            }
            std::cout << "sequence=" << reading.sequence
                      << " temperature=" << reading.temperature
                      << " voltage=" << reading.voltage
                      << " valid=" << std::boolalpha << reading.valid << '\n';
        });
        server_completed = true;
    } catch (const std::exception& error) {
        std::cerr << "Telemetry server failed: " << error.what() << '\n';
    }

    const std::chrono::duration<double> elapsed =
        std::chrono::steady_clock::now() - started_at;
    std::cout << "records_stored=" << records_stored
              << " invalid_readings=" << invalid_readings
              << " elapsed_seconds=" << elapsed.count() << '\n';

    return server_completed ? 0 : 1;
}

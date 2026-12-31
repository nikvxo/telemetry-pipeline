#include "tcp_telemetry.h"
#include "telemetry_csv_store.h"

#include <chrono>
#include <cerrno>
#include <cstdint>
#include <exception>
#include <iostream>
#include <pthread.h>
#include <signal.h>
#include <string>
#include <system_error>
#include <sys/signalfd.h>
#include <unistd.h>

namespace {

class ShutdownSignals {
public:
    ShutdownSignals() {
        sigset_t signals;
        if (::sigemptyset(&signals) < 0 ||
            ::sigaddset(&signals, SIGINT) < 0 ||
            ::sigaddset(&signals, SIGTERM) < 0) {
            throw std::system_error(errno, std::generic_category(),
                                    "prepare shutdown signal set");
        }

        const int mask_error =
            ::pthread_sigmask(SIG_BLOCK, &signals, &previous_mask_);
        if (mask_error != 0) {
            throw std::system_error(mask_error, std::generic_category(),
                                    "block shutdown signals");
        }
        mask_changed_ = true;

        signal_fd_ = ::signalfd(-1, &signals, SFD_CLOEXEC);
        if (signal_fd_ < 0) {
            const int error = errno;
            ::pthread_sigmask(SIG_SETMASK, &previous_mask_, nullptr);
            mask_changed_ = false;
            throw std::system_error(error, std::generic_category(),
                                    "create shutdown signal descriptor");
        }
    }

    ~ShutdownSignals() {
        if (signal_fd_ >= 0) {
            ::close(signal_fd_);
        }
        if (mask_changed_) {
            ::pthread_sigmask(SIG_SETMASK, &previous_mask_, nullptr);
        }
    }

    ShutdownSignals(const ShutdownSignals&) = delete;
    ShutdownSignals& operator=(const ShutdownSignals&) = delete;

    int fd() const noexcept {
        return signal_fd_;
    }

    int consume() {
        signalfd_siginfo info{};
        const ssize_t count = ::read(signal_fd_, &info, sizeof(info));
        if (count != static_cast<ssize_t>(sizeof(info))) {
            throw std::system_error(errno, std::generic_category(),
                                    "read shutdown signal");
        }
        return static_cast<int>(info.ssi_signo);
    }

private:
    int signal_fd_{-1};
    sigset_t previous_mask_{};
    bool mask_changed_{false};
};

}  // namespace

int main(int argc, char* argv[]) {
    if (argc > 2) {
        std::cerr << "Usage: telemetry_server [csv-file]\n";
        return 2;
    }

    const std::string csv_path = argc == 2 ? argv[1] : "telemetry.csv";
    std::uint64_t records_stored = 0;
    std::uint64_t invalid_readings = 0;
    bool log_readings = true;
    bool server_completed = false;
    const auto started_at = std::chrono::steady_clock::now();

    try {
        ShutdownSignals shutdown_signals;
        TelemetryCsvStore store{csv_path};
        TcpTelemetryServer server{telemetry_tcp_port};
        std::cout << "Listening on 127.0.0.1:" << server.port()
                  << "; appending to " << csv_path
                  << "; send SIGINT or SIGTERM to stop\n";
        server.serveUntilShutdown(
            shutdown_signals.fd(),
            [&](const Telemetry& reading) {
                store.append(reading);
                ++records_stored;
                if (!reading.valid) {
                    ++invalid_readings;
                }
                if (log_readings) {
                    std::cout << "sequence=" << reading.sequence
                              << " temperature=" << reading.temperature
                              << " voltage=" << reading.voltage
                              << " valid=" << std::boolalpha << reading.valid
                              << '\n';
                }
            },
            [&](const ControlRequest& request) {
                if (request.command == ControlCommand::set_logging) {
                    log_readings = request.argument == 1;
                    std::cout << "Client logging "
                              << (log_readings ? "enabled" : "disabled") << '\n';
                }
                return ControlResponse{
                    0, log_readings ? 1U : 0U, records_stored, invalid_readings};
            });
        const int signal_number = shutdown_signals.consume();
        std::cout << "Shutdown requested by signal " << signal_number << '\n';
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

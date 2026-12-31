#include "packet_codec.h"
#include "tcp_telemetry.h"

#include <array>
#include <cerrno>
#include <cstdint>
#include <atomic>
#include <exception>
#include <fcntl.h>
#include <future>
#include <iostream>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

void sendPartialFrame(std::uint16_t port) {
    const int socket_fd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (socket_fd < 0) {
        throw std::runtime_error("could not create test client socket");
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    if (::connect(socket_fd, reinterpret_cast<sockaddr*>(&address),
                  sizeof(address)) < 0) {
        ::close(socket_fd);
        throw std::runtime_error("could not connect test client socket");
    }

    const std::array<std::uint8_t, 3> partial_packet{0x54, 0x4c, 0x02};
    std::size_t sent = 0;
    while (sent < partial_packet.size()) {
        const ssize_t count =
            ::send(socket_fd, partial_packet.data() + sent,
                   partial_packet.size() - sent, MSG_NOSIGNAL);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            const std::system_error error{
                errno, std::generic_category(), "send partial test packet"};
            ::close(socket_fd);
            throw error;
        }
        if (count == 0) {
            ::close(socket_fd);
            throw std::runtime_error("socket closed sending partial test packet");
        }
        sent += static_cast<std::size_t>(count);
    }

    ::shutdown(socket_fd, SHUT_WR);
    ::close(socket_fd);
}

}  // namespace

int main() {
    bool passed = true;

    TcpTelemetryServer server{0};
    std::vector<Telemetry> received;
    std::exception_ptr server_failure;
    std::thread server_thread([&] {
        try {
            server.serveOneClient(
                [&received](const Telemetry& reading) {
                    received.push_back(reading);
                });
        } catch (...) {
            server_failure = std::current_exception();
        }
    });

    const Telemetry first{1, 21.0f, 3.3f, true};
    const Telemetry second{2, 22.0f, 3.3f, true};
    {
        TcpTelemetryClient client{server.port()};
        const auto first_packet = encodeTelemetry(first);
        const auto second_packet = encodeTelemetry(second);
        client.sendPacket(first_packet.data(), first_packet.size());
        client.sendPacket(second_packet.data(), second_packet.size());
    }
    server_thread.join();

    passed &= check(server_failure == nullptr,
                    "server accepts valid telemetry packets");
    passed &= check(received.size() == 2,
                    "server reads two complete fixed-size frames");
    if (received.size() == 2) {
        passed &= check(received[0].sequence == first.sequence &&
                            received[1].sequence == second.sequence,
                        "server preserves packet order");
    }

    TcpTelemetryServer truncated_server{0};
    std::exception_ptr truncated_server_failure;
    std::thread truncated_server_thread([&] {
        try {
            truncated_server.serveOneClient([](const Telemetry&) {});
        } catch (...) {
            truncated_server_failure = std::current_exception();
        }
    });
    sendPartialFrame(truncated_server.port());
    truncated_server_thread.join();
    bool truncated_frame_rejected = false;
    if (truncated_server_failure) {
        try {
            std::rethrow_exception(truncated_server_failure);
        } catch (const std::runtime_error&) {
            truncated_frame_rejected = true;
        } catch (const std::exception& error) {
            std::cerr << "Unexpected server error: " << error.what() << '\n';
        }
    }
    passed &= check(truncated_frame_rejected,
                    "server rejects a connection closed mid-frame");

    int shutdown_pipe[2];
    if (::pipe2(shutdown_pipe, O_CLOEXEC) < 0) {
        throw std::runtime_error("could not create server shutdown pipe");
    }

    TcpTelemetryServer persistent_server{0};
    std::vector<Telemetry> persistent_received;
    std::atomic<unsigned int> persistent_count{0};
    std::atomic<bool> logging_enabled{true};
    std::promise<void> two_clients_received;
    auto two_clients_received_future = two_clients_received.get_future();
    std::exception_ptr persistent_server_failure;
    std::thread persistent_server_thread([&] {
        try {
            persistent_server.serveUntilShutdown(
                shutdown_pipe[0], [&](const Telemetry& reading) {
                    persistent_received.push_back(reading);
                    if (++persistent_count == 2) {
                        two_clients_received.set_value();
                    }
                },
                [&](const ControlRequest& request) {
                    if (request.command == ControlCommand::set_logging) {
                        logging_enabled.store(request.argument == 1);
                    }
                    return ControlResponse{
                        0,
                        logging_enabled.load() ? 1U : 0U,
                        persistent_count.load(),
                        0
                    };
                });
        } catch (...) {
            persistent_server_failure = std::current_exception();
        }
    });

    sendPartialFrame(persistent_server.port());
    {
        TcpTelemetryClient client{persistent_server.port()};
        const auto packet = encodeTelemetry(first);
        client.sendPacket(packet.data(), packet.size());
    }
    {
        TcpTelemetryClient client{persistent_server.port()};
        const auto packet = encodeTelemetry(second);
        client.sendPacket(packet.data(), packet.size());
    }
    ControlResponse status_response{};
    {
        TcpTelemetryClient client{persistent_server.port()};
        status_response = client.sendCommand(ControlCommand::get_status);
    }
    ControlResponse logging_response{};
    {
        TcpTelemetryClient client{persistent_server.port()};
        logging_response =
            client.sendCommand(ControlCommand::set_logging, 0);
    }

    const bool received_both =
        two_clients_received_future.wait_for(std::chrono::seconds{2}) ==
        std::future_status::ready;
    const char shutdown_request = 'x';
    const ssize_t shutdown_write =
        ::write(shutdown_pipe[1], &shutdown_request, sizeof(shutdown_request));
    persistent_server_thread.join();
    ::close(shutdown_pipe[0]);
    ::close(shutdown_pipe[1]);

    passed &= check(received_both,
                    "server continues after malformed and disconnected clients");
    passed &= check(persistent_server_failure == nullptr,
                    "shutdown pipe stops the persistent server cleanly");
    passed &= check(shutdown_write == 1,
                    "shutdown request is written to the pipe");
    passed &= check(persistent_received.size() == 2,
                    "server handles sequential client connections");
    passed &= check(status_response.status == 0 &&
                        status_response.records_stored == 2,
                    "status command returns telemetry counters");
    passed &= check(logging_response.status == 0 &&
                        logging_response.result == 0 &&
                        !logging_enabled.load(),
                    "set-logging command changes server state");

    return passed ? 0 : 1;
}

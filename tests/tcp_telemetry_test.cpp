#include "packet_codec.h"
#include "tcp_telemetry.h"

#include <array>
#include <cerrno>
#include <cstdint>
#include <exception>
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

    return passed ? 0 : 1;
}

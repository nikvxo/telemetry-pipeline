#include "tcp_telemetry.h"

#include "packet_codec.h"

#include <array>
#include <cerrno>
#include <chrono>
#include <iostream>
#include <netinet/in.h>
#include <poll.h>
#include <stdexcept>
#include <system_error>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <utility>

namespace {

constexpr auto socket_timeout = std::chrono::seconds{5};

class ClientConnectionError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class UniqueFd {
public:
    explicit UniqueFd(int fd) : fd_(fd) {}
    ~UniqueFd() {
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }

    UniqueFd(const UniqueFd&) = delete;
    UniqueFd& operator=(const UniqueFd&) = delete;

    int get() const noexcept {
        return fd_;
    }

    int release() noexcept {
        const int fd = fd_;
        fd_ = -1;
        return fd;
    }

private:
    int fd_;
};

[[noreturn]] void throwSocketError(const char* operation) {
    throw std::system_error(errno, std::generic_category(), operation);
}

[[noreturn]] void throwClientSocketError(const char* operation) {
    throw ClientConnectionError(
        std::system_error(errno, std::generic_category(), operation).what());
}

void setSocketTimeout(int fd, int option) {
    const auto seconds =
        std::chrono::duration_cast<std::chrono::seconds>(socket_timeout);
    const timeval timeout{
        .tv_sec = static_cast<time_t>(seconds.count()),
        .tv_usec = 0
    };
    if (::setsockopt(fd, SOL_SOCKET, option, &timeout, sizeof(timeout)) < 0) {
        throwSocketError("setsockopt timeout");
    }
}

bool receivePacket(int fd,
                   std::array<std::uint8_t, telemetry_packet_size>& packet) {
    std::size_t received = 0;
    while (received < packet.size()) {
        const ssize_t count =
            ::recv(fd, packet.data() + received, packet.size() - received, 0);
        if (count == 0) {
            if (received == 0) {
                return false;
            }
            throw std::runtime_error("client disconnected during a packet");
        }
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                throw std::runtime_error("timed out receiving telemetry packet");
            }
            throwSocketError("recv telemetry packet");
        }
        received += static_cast<std::size_t>(count);
    }
    return true;
}

enum class PolledReceiveResult {
    complete,
    peer_closed,
    timed_out,
    shutdown
};

PolledReceiveResult receiveBytes(
    int fd,
    int shutdown_fd,
    std::uint8_t* bytes,
    std::size_t size) {
    std::size_t received = 0;
    while (received < size) {
        pollfd descriptors[2]{
            {.fd = fd, .events = POLLIN, .revents = 0},
            {.fd = shutdown_fd, .events = POLLIN, .revents = 0}
        };

        int poll_result;
        do {
            poll_result = ::poll(descriptors, 2, 5000);
        } while (poll_result < 0 && errno == EINTR);
        if (poll_result < 0) {
            throwClientSocketError("poll telemetry client");
        }
        if (poll_result == 0) {
            return PolledReceiveResult::timed_out;
        }
        if ((descriptors[1].revents & (POLLIN | POLLERR | POLLHUP)) != 0) {
            return PolledReceiveResult::shutdown;
        }
        if ((descriptors[0].revents & (POLLERR | POLLNVAL)) != 0) {
            throw ClientConnectionError("telemetry client socket failed");
        }
        if ((descriptors[0].revents & (POLLIN | POLLHUP)) == 0) {
            continue;
        }

        const ssize_t count =
            ::recv(fd, bytes + received, size - received, MSG_DONTWAIT);
        if (count == 0) {
            if (received == 0) {
                return PolledReceiveResult::peer_closed;
            }
            throw ClientConnectionError("client disconnected during a packet");
        }
        if (count < 0) {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            throwClientSocketError("recv telemetry packet");
        }
        received += static_cast<std::size_t>(count);
    }
    return PolledReceiveResult::complete;
}

void sendBytes(int fd, const std::uint8_t* bytes, std::size_t size) {
    std::size_t sent = 0;
    while (sent < size) {
        const ssize_t count =
            ::send(fd, bytes + sent, size - sent, MSG_NOSIGNAL);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            throwClientSocketError("send control response");
        }
        if (count == 0) {
            throw std::runtime_error("socket closed while sending response");
        }
        sent += static_cast<std::size_t>(count);
    }
}

}  // namespace

TcpTelemetryServer::TcpTelemetryServer(std::uint16_t port) {
    UniqueFd listener{::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0)};
    if (listener.get() < 0) {
        throwSocketError("create server socket");
    }

    const int reuse_address = 1;
    if (::setsockopt(listener.get(), SOL_SOCKET, SO_REUSEADDR,
                     &reuse_address, sizeof(reuse_address)) < 0) {
        throwSocketError("setsockopt SO_REUSEADDR");
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    if (::bind(listener.get(), reinterpret_cast<sockaddr*>(&address),
               sizeof(address)) < 0) {
        throwSocketError("bind server socket");
    }
    if (::listen(listener.get(), 1) < 0) {
        throwSocketError("listen on server socket");
    }

    socklen_t address_size = sizeof(address);
    if (::getsockname(listener.get(), reinterpret_cast<sockaddr*>(&address),
                      &address_size) < 0) {
        throwSocketError("get server port");
    }

    port_ = ntohs(address.sin_port);
    listener_fd_ = listener.release();
}

TcpTelemetryServer::~TcpTelemetryServer() {
    if (listener_fd_ >= 0) {
        ::close(listener_fd_);
    }
}

std::uint16_t TcpTelemetryServer::port() const noexcept {
    return port_;
}

void TcpTelemetryServer::serveOneClient(
    const std::function<void(const Telemetry&)>& on_reading) {
    int accepted_fd;
    do {
        accepted_fd = ::accept4(listener_fd_, nullptr, nullptr, SOCK_CLOEXEC);
    } while (accepted_fd < 0 && errno == EINTR);
    if (accepted_fd < 0) {
        throwSocketError("accept telemetry client");
    }

    UniqueFd client{accepted_fd};
    setSocketTimeout(client.get(), SO_RCVTIMEO);

    std::array<std::uint8_t, telemetry_packet_size> packet{};
    while (receivePacket(client.get(), packet)) {
        const PacketDecodeResult result = decodeTelemetry(packet);
        const Telemetry* reading = std::get_if<Telemetry>(&result);
        if (reading == nullptr) {
            throw std::runtime_error("received an invalid telemetry packet");
        }
        on_reading(*reading);
    }
}

void TcpTelemetryServer::serveUntilShutdown(
    int shutdown_fd,
    const std::function<void(const Telemetry&)>& on_reading,
    const std::function<ControlResponse(const ControlRequest&)>& on_command) {
    while (true) {
        pollfd descriptors[2]{
            {.fd = listener_fd_, .events = POLLIN, .revents = 0},
            {.fd = shutdown_fd, .events = POLLIN, .revents = 0}
        };

        int poll_result;
        do {
            poll_result = ::poll(descriptors, 2, -1);
        } while (poll_result < 0 && errno == EINTR);
        if (poll_result < 0) {
            throwSocketError("poll server listener");
        }
        if ((descriptors[1].revents & (POLLIN | POLLERR | POLLHUP)) != 0) {
            return;
        }
        if ((descriptors[0].revents & (POLLERR | POLLNVAL)) != 0) {
            throw std::runtime_error("telemetry listener socket failed");
        }
        if ((descriptors[0].revents & POLLIN) == 0) {
            continue;
        }

        int accepted_fd;
        do {
            accepted_fd =
                ::accept4(listener_fd_, nullptr, nullptr, SOCK_CLOEXEC);
        } while (accepted_fd < 0 && errno == EINTR);
        if (accepted_fd < 0) {
            throwSocketError("accept telemetry client");
        }

        UniqueFd client{accepted_fd};
        setSocketTimeout(client.get(), SO_SNDTIMEO);
        bool client_finished = false;
        while (!client_finished) {
            std::array<std::uint8_t, telemetry_packet_size> frame{};
            PolledReceiveResult receive_result;
            try {
                receive_result = receiveBytes(client.get(), shutdown_fd,
                                              frame.data(), 2);
            } catch (const ClientConnectionError& error) {
                std::cerr << "Closing telemetry client: " << error.what() << '\n';
                break;
            }

            if (receive_result == PolledReceiveResult::shutdown) {
                return;
            }
            if (receive_result == PolledReceiveResult::peer_closed ||
                receive_result == PolledReceiveResult::timed_out) {
                if (receive_result == PolledReceiveResult::timed_out) {
                    std::cerr << "Closing idle telemetry client after timeout\n";
                }
                client_finished = true;
                continue;
            }

            std::size_t frame_size = 0;
            if (frame[0] == 0x54 && frame[1] == 0x4c) {
                frame_size = telemetry_packet_size;
            } else if (frame[0] == 0x54 && frame[1] == 0x43) {
                frame_size = control_request_size;
            } else {
                std::cerr << "Closing telemetry client: unknown frame type\n";
                break;
            }

            try {
                receive_result = receiveBytes(client.get(), shutdown_fd,
                                              frame.data() + 2, frame_size - 2);
            } catch (const ClientConnectionError& error) {
                std::cerr << "Closing telemetry client: " << error.what() << '\n';
                break;
            }
            if (receive_result == PolledReceiveResult::shutdown) {
                return;
            }
            if (receive_result == PolledReceiveResult::peer_closed ||
                receive_result == PolledReceiveResult::timed_out) {
                std::cerr << "Closing incomplete telemetry frame\n";
                break;
            }

            if (frame_size == telemetry_packet_size) {
                const PacketDecodeResult result = decodeTelemetry(
                    std::span<const std::uint8_t>{frame.data(), frame_size});
                const Telemetry* reading = std::get_if<Telemetry>(&result);
                if (reading == nullptr) {
                    std::cerr << "Closing telemetry client: invalid packet\n";
                    break;
                }
                on_reading(*reading);
                continue;
            }

            const ControlDecodeResult decoded_command = decodeControlRequest(
                std::span<const std::uint8_t>{frame.data(), frame_size});
            const ControlRequest* command =
                std::get_if<ControlRequest>(&decoded_command);
            if (command == nullptr) {
                std::cerr << "Closing telemetry client: invalid command\n";
                break;
            }
            const ControlResponse response = on_command
                ? on_command(*command)
                : ControlResponse{1, 0, 0, 0};
            const auto response_bytes = encodeControlResponse(response);
            try {
                sendBytes(client.get(), response_bytes.data(),
                          response_bytes.size());
            } catch (const ClientConnectionError& error) {
                std::cerr << "Closing telemetry client: " << error.what() << '\n';
                break;
            }
        }
    }
}

TcpTelemetryClient::TcpTelemetryClient(std::uint16_t port) {
    UniqueFd socket{::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0)};
    if (socket.get() < 0) {
        throwSocketError("create client socket");
    }
    setSocketTimeout(socket.get(), SO_SNDTIMEO);
    setSocketTimeout(socket.get(), SO_RCVTIMEO);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    if (::connect(socket.get(), reinterpret_cast<sockaddr*>(&address),
                  sizeof(address)) < 0) {
        throwSocketError("connect telemetry client");
    }

    socket_fd_ = socket.release();
}

TcpTelemetryClient::~TcpTelemetryClient() {
    if (socket_fd_ >= 0) {
        ::close(socket_fd_);
    }
}

void TcpTelemetryClient::sendPacket(const std::uint8_t* packet,
                                   std::size_t size) {
    if (size != telemetry_packet_size) {
        throw std::invalid_argument("telemetry packet has an invalid size");
    }

    std::size_t sent = 0;
    while (sent < size) {
        const ssize_t count = ::send(socket_fd_, packet + sent, size - sent,
                                     MSG_NOSIGNAL);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                throw std::runtime_error("timed out sending telemetry packet");
            }
            throwSocketError("send telemetry packet");
        }
        if (count == 0) {
            throw std::runtime_error("socket closed while sending packet");
        }
        sent += static_cast<std::size_t>(count);
    }
}

ControlResponse TcpTelemetryClient::sendCommand(ControlCommand command,
                                                 std::uint32_t argument) {
    const auto request = encodeControlRequest(command, argument);
    sendBytes(socket_fd_, request.data(), request.size());

    std::array<std::uint8_t, control_response_size> response_bytes{};
    std::size_t received = 0;
    while (received < response_bytes.size()) {
        const ssize_t count =
            ::recv(socket_fd_, response_bytes.data() + received,
                   response_bytes.size() - received, 0);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            throwSocketError("receive control response");
        }
        if (count == 0) {
            throw std::runtime_error(
                "server disconnected before command response");
        }
        received += static_cast<std::size_t>(count);
    }

    ControlResponse response{};
    if (!decodeControlResponse(response_bytes, response)) {
        throw std::runtime_error("server returned an invalid control response");
    }
    return response;
}

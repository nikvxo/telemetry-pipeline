#pragma once

#include "control_protocol.h"
#include "telemetry.h"

#include <cstddef>
#include <cstdint>
#include <functional>

inline constexpr std::uint16_t telemetry_tcp_port = 9000;

class TcpTelemetryServer {
public:
    explicit TcpTelemetryServer(std::uint16_t port);
    ~TcpTelemetryServer();

    TcpTelemetryServer(const TcpTelemetryServer&) = delete;
    TcpTelemetryServer& operator=(const TcpTelemetryServer&) = delete;

    std::uint16_t port() const noexcept;
    void serveOneClient(const std::function<void(const Telemetry&)>& on_reading);
    void serveUntilShutdown(
        int shutdown_fd,
        const std::function<void(const Telemetry&)>& on_reading,
        const std::function<ControlResponse(const ControlRequest&)>&
            on_command = {});

private:
    int listener_fd_{-1};
    std::uint16_t port_{0};
};

class TcpTelemetryClient {
public:
    explicit TcpTelemetryClient(std::uint16_t port);
    ~TcpTelemetryClient();

    TcpTelemetryClient(const TcpTelemetryClient&) = delete;
    TcpTelemetryClient& operator=(const TcpTelemetryClient&) = delete;

    void sendPacket(const std::uint8_t* packet, std::size_t size);
    ControlResponse sendCommand(ControlCommand command,
                                std::uint32_t argument = 0);

private:
    int socket_fd_{-1};
};

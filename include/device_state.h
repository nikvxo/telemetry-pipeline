#pragma once

#include <atomic>
#include <cstdint>

enum class DeviceLifecycle {
    starting,
    running,
    stopping,
    stopped
};

struct DeviceState {
    std::atomic<DeviceLifecycle> lifecycle{DeviceLifecycle::starting};
    std::atomic<std::uint64_t> samples_produced{0};
    std::atomic<std::uint64_t> packets_processed{0};
    std::atomic<std::uint64_t> packets_rejected{0};
};

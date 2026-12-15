#pragma once

#include <cstdint>

struct Telemetry {
    std::uint64_t sequence;
    float temperature;
    float voltage;
    bool valid;
};

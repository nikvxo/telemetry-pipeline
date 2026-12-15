#pragma once

#include "telemetry.h"

#include <cstdint>

class FakeSensor {
public:
    Telemetry read();

private:
    std::uint64_t sequence_{0};
};

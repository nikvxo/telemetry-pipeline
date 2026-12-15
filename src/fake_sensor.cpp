#include "fake_sensor.h"

Telemetry FakeSensor::read() {
    ++sequence_;

    return Telemetry{
        sequence_,
        20.0f + static_cast<float>(sequence_ % 10),
        3.3f,
        sequence_ % 10 != 0
    };
}

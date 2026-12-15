#include "fake_sensor.h"

#include <iostream>

int main() {
    FakeSensor sensor;

    for (int sample = 0; sample < 12; ++sample) {
        const Telemetry reading = sensor.read();
        std::cout << "sequence=" << reading.sequence
                  << " temperature=" << reading.temperature
                  << " voltage=" << reading.voltage
                  << " valid=" << std::boolalpha << reading.valid << '\n';
    }

    return 0;
}

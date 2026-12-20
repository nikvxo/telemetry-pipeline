#include "bounded_queue.h"
#include "device_state.h"
#include "fake_sensor.h"
#include "packet_codec.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <variant>

int main() {
    constexpr std::size_t queue_capacity = 4;
    constexpr std::size_t sample_count = 12;

    using Packet = std::array<std::uint8_t, telemetry_packet_size>;
    BoundedQueue<Packet> packets{queue_capacity};
    FakeSensor sensor;
    DeviceState state;
    std::mutex failure_mutex;
    std::exception_ptr pipeline_failure;

    const auto record_failure = [&] {
        {
            std::lock_guard lock(failure_mutex);
            if (!pipeline_failure) {
                pipeline_failure = std::current_exception();
            }
        }
        state.lifecycle.store(DeviceLifecycle::stopping);
        packets.close();
    };

    state.lifecycle.store(DeviceLifecycle::running);

    std::thread worker([&] {
        try {
            while (const std::optional<Packet> packet = packets.pop()) {
                const PacketDecodeResult result = decodeTelemetry(*packet);
                const Telemetry* reading = std::get_if<Telemetry>(&result);
                if (reading == nullptr) {
                    ++state.packets_rejected;
                    std::cerr << "Worker rejected a malformed telemetry packet\n";
                    continue;
                }

                std::cout << "sequence=" << reading->sequence
                          << " temperature=" << reading->temperature
                          << " voltage=" << reading->voltage
                          << " valid=" << std::boolalpha << reading->valid << '\n';
                ++state.packets_processed;
            }
        } catch (const std::exception&) {
            record_failure();
        }
    });

    std::thread producer([&] {
        try {
            for (std::size_t sample = 0; sample < sample_count; ++sample) {
                const Telemetry reading = sensor.read();
                Packet packet = encodeTelemetry(reading);
                if (!packets.push(std::move(packet))) {
                    break;
                }
                ++state.samples_produced;
            }
        } catch (const std::exception&) {
            record_failure();
        }

        state.lifecycle.store(DeviceLifecycle::stopping);
        packets.close();
    });

    producer.join();
    worker.join();
    state.lifecycle.store(DeviceLifecycle::stopped);

    if (pipeline_failure) {
        try {
            std::rethrow_exception(pipeline_failure);
        } catch (const std::exception& error) {
            std::cerr << "Telemetry pipeline failed: " << error.what() << '\n';
            return 1;
        }
    }

    std::cout << "produced=" << state.samples_produced
              << " processed=" << state.packets_processed
              << " rejected=" << state.packets_rejected
              << " lifecycle=stopped\n";

    return state.packets_rejected == 0 ? 0 : 1;
}

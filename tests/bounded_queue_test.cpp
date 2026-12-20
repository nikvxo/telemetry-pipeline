#include "bounded_queue.h"

#include <chrono>
#include <future>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <thread>

namespace {

bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

}  // namespace

int main() {
    using namespace std::chrono_literals;

    bool passed = true;

    bool rejected_zero_capacity = false;
    try {
        BoundedQueue<int> invalid_queue{0};
    } catch (const std::invalid_argument&) {
        rejected_zero_capacity = true;
    }
    passed &= check(rejected_zero_capacity, "zero capacity is rejected");

    BoundedQueue<int> queue{1};
    passed &= check(queue.push(1), "first item is accepted");

    std::promise<void> producer_started;
    auto producer_started_future = producer_started.get_future();
    auto producer = std::async(std::launch::async, [&] {
        producer_started.set_value();
        return queue.push(2);
    });

    producer_started_future.wait();
    passed &= check(producer.wait_for(50ms) == std::future_status::timeout,
                    "producer blocks while the queue is full");

    const std::optional<int> first = queue.pop();
    passed &= check(first == 1, "pop returns the oldest item");
    passed &= check(producer.wait_for(1s) == std::future_status::ready,
                    "popping wakes a blocked producer");
    if (producer.wait_for(0ms) == std::future_status::ready) {
        passed &= check(producer.get(), "woken producer enqueues its item");
    } else {
        queue.close();
        producer.wait();
        static_cast<void>(producer.get());
        passed &= check(false, "producer completes after queue space is available");
    }

    queue.close();
    const std::optional<int> second = queue.pop();
    passed &= check(second == 2, "closed queue still drains existing items");
    passed &= check(!queue.pop().has_value(), "drained closed queue returns no item");
    passed &= check(!queue.push(3), "closed queue rejects new items");

    BoundedQueue<int> waiting_queue{1};
    std::promise<void> consumer_started;
    auto consumer_started_future = consumer_started.get_future();
    auto consumer = std::async(std::launch::async, [&] {
        consumer_started.set_value();
        return waiting_queue.pop();
    });

    consumer_started_future.wait();
    passed &= check(consumer.wait_for(50ms) == std::future_status::timeout,
                    "consumer blocks while the queue is empty");
    waiting_queue.close();
    passed &= check(consumer.wait_for(1s) == std::future_status::ready,
                    "closing wakes a blocked consumer");
    if (consumer.wait_for(0ms) == std::future_status::ready) {
        passed &= check(!consumer.get().has_value(),
                        "woken consumer sees the closed empty queue");
    } else {
        passed &= check(false, "consumer completes after close");
    }

    return passed ? 0 : 1;
}

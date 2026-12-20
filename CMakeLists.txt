cmake_minimum_required(VERSION 3.16)

project(telemetry_pipeline LANGUAGES CXX)

find_package(Threads REQUIRED)

add_executable(telemetry
    src/fake_sensor.cpp
    src/main.cpp
    src/packet_codec.cpp
)

target_include_directories(telemetry PRIVATE include)

target_compile_features(telemetry PRIVATE cxx_std_20)
set_target_properties(telemetry PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(telemetry PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

target_link_libraries(telemetry PRIVATE Threads::Threads)

enable_testing()

add_executable(packet_codec_test
    src/packet_codec.cpp
    tests/packet_codec_test.cpp
)

target_include_directories(packet_codec_test PRIVATE include)

target_compile_features(packet_codec_test PRIVATE cxx_std_20)
set_target_properties(packet_codec_test PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(packet_codec_test PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(NAME packet_codec_test COMMAND packet_codec_test)

add_executable(bounded_queue_test
    tests/bounded_queue_test.cpp
)

target_include_directories(bounded_queue_test PRIVATE include)

target_compile_features(bounded_queue_test PRIVATE cxx_std_20)
set_target_properties(bounded_queue_test PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(bounded_queue_test PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

target_link_libraries(bounded_queue_test PRIVATE Threads::Threads)

add_test(NAME bounded_queue_test COMMAND bounded_queue_test)

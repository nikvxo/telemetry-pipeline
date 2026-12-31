cmake_minimum_required(VERSION 3.16)

project(telemetry_pipeline LANGUAGES CXX)

option(TELEMETRY_ENABLE_SANITIZERS
    "Enable AddressSanitizer and UndefinedBehaviorSanitizer"
    OFF
)

if(TELEMETRY_ENABLE_SANITIZERS)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    else()
        message(FATAL_ERROR
            "TELEMETRY_ENABLE_SANITIZERS requires GCC or Clang")
    endif()
endif()

find_package(Threads REQUIRED)

add_executable(telemetry
    src/control_protocol.cpp
    src/fake_sensor.cpp
    src/main.cpp
    src/packet_codec.cpp
    src/tcp_telemetry.cpp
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

add_executable(telemetry_server
    src/control_protocol.cpp
    src/packet_codec.cpp
    src/tcp_server_main.cpp
    src/tcp_telemetry.cpp
    src/telemetry_csv_store.cpp
)

target_include_directories(telemetry_server PRIVATE include)

target_compile_features(telemetry_server PRIVATE cxx_std_20)
set_target_properties(telemetry_server PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(telemetry_server PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(telemetry_control
    src/control_protocol.cpp
    src/packet_codec.cpp
    src/telemetry_control_main.cpp
    src/tcp_telemetry.cpp
)

target_include_directories(telemetry_control PRIVATE include)

target_compile_features(telemetry_control PRIVATE cxx_std_20)
set_target_properties(telemetry_control PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(telemetry_control PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

enable_testing()

add_executable(control_protocol_test
    src/control_protocol.cpp
    tests/control_protocol_test.cpp
)

target_include_directories(control_protocol_test PRIVATE include)

target_compile_features(control_protocol_test PRIVATE cxx_std_20)
set_target_properties(control_protocol_test PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(control_protocol_test PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(NAME control_protocol_test COMMAND control_protocol_test)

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

add_executable(tcp_telemetry_test
    src/control_protocol.cpp
    src/packet_codec.cpp
    src/tcp_telemetry.cpp
    tests/tcp_telemetry_test.cpp
)

target_include_directories(tcp_telemetry_test PRIVATE include)

target_compile_features(tcp_telemetry_test PRIVATE cxx_std_20)
set_target_properties(tcp_telemetry_test PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(tcp_telemetry_test PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

target_link_libraries(tcp_telemetry_test PRIVATE Threads::Threads)

add_test(NAME tcp_telemetry_test COMMAND tcp_telemetry_test)

add_executable(telemetry_csv_store_test
    src/telemetry_csv_store.cpp
    tests/telemetry_csv_store_test.cpp
)

target_include_directories(telemetry_csv_store_test PRIVATE include)

target_compile_features(telemetry_csv_store_test PRIVATE cxx_std_20)
set_target_properties(telemetry_csv_store_test PROPERTIES
    CXX_EXTENSIONS OFF
)

target_compile_options(telemetry_csv_store_test PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(NAME telemetry_csv_store_test COMMAND telemetry_csv_store_test)

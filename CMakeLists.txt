cmake_minimum_required(VERSION 3.16)

project(telemetry_pipeline LANGUAGES CXX)

add_executable(telemetry
    src/fake_sensor.cpp
    src/main.cpp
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

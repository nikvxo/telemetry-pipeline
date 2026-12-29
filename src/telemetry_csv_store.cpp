#include "telemetry_csv_store.h"

#include <filesystem>
#include <iomanip>
#include <limits>
#include <locale>
#include <stdexcept>
#include <system_error>

TelemetryCsvStore::TelemetryCsvStore(const std::string& path) {
    std::error_code error;
    const bool exists = std::filesystem::exists(path, error);
    if (error) {
        throw std::filesystem::filesystem_error(
            "check telemetry CSV path", path, error);
    }

    bool needs_header = !exists;
    if (exists) {
        const auto size = std::filesystem::file_size(path, error);
        if (error) {
            throw std::filesystem::filesystem_error(
                "read telemetry CSV size", path, error);
        }
        needs_header = size == 0;
    }

    output_.open(path, std::ios::out | std::ios::app);
    if (!output_) {
        throw std::runtime_error("could not open telemetry CSV: " + path);
    }
    output_.imbue(std::locale::classic());

    if (needs_header) {
        output_ << "sequence,temperature,voltage,valid\n";
        output_.flush();
        if (!output_) {
            throw std::runtime_error("could not write telemetry CSV header: " +
                                     path);
        }
    }
}

void TelemetryCsvStore::append(const Telemetry& reading) {
    output_ << reading.sequence << ','
            << std::setprecision(std::numeric_limits<float>::max_digits10)
            << reading.temperature << ','
            << reading.voltage << ','
            << (reading.valid ? 1 : 0) << '\n';
    output_.flush();
    if (!output_) {
        throw std::runtime_error("could not append telemetry CSV record");
    }
}

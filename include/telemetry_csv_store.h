#pragma once

#include "telemetry.h"

#include <fstream>
#include <string>

class TelemetryCsvStore {
public:
    explicit TelemetryCsvStore(const std::string& path);

    TelemetryCsvStore(const TelemetryCsvStore&) = delete;
    TelemetryCsvStore& operator=(const TelemetryCsvStore&) = delete;

    void append(const Telemetry& reading);

private:
    std::ofstream output_;
};

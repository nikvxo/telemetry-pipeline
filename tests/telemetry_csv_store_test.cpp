#include "telemetry_csv_store.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <cstdlib>
#include <unistd.h>

namespace {

bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

class TemporaryCsv {
public:
    TemporaryCsv() {
        char path_template[] = "/tmp/telemetry-csv-test-XXXXXX";
        const int fd = ::mkstemp(path_template);
        if (fd < 0) {
            throw std::runtime_error("could not create temporary CSV path");
        }
        ::close(fd);
        path_ = path_template;
        std::filesystem::remove(path_);
    }

    ~TemporaryCsv() {
        std::error_code error;
        std::filesystem::remove(path_, error);
    }

    const std::string& path() const noexcept {
        return path_;
    }

private:
    std::string path_;
};

std::vector<std::string> readLines(const std::string& path) {
    std::ifstream input{path};
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(input, line)) {
        lines.push_back(line);
    }
    if (!input.eof()) {
        throw std::runtime_error("could not read temporary CSV");
    }
    return lines;
}

}  // namespace

int main() {
    TemporaryCsv csv;
    bool passed = true;

    {
        TelemetryCsvStore store{csv.path()};
        store.append(Telemetry{1, 21.25f, 3.3f, true});
    }

    {
        TelemetryCsvStore store{csv.path()};
        store.append(Telemetry{2, -4.125f, 0.0f, false});
    }

    const std::vector<std::string> lines = readLines(csv.path());
    passed &= check(lines.size() == 3, "new file has one header and two rows");
    if (lines.size() == 3) {
        passed &= check(lines[0] == "sequence,temperature,voltage,valid",
                        "CSV header names the stored fields");
        passed &= check(lines[1] == "1,21.25,3.29999995,1",
                        "first reading is stored as a CSV row");
        passed &= check(lines[2] == "2,-4.125,0,0",
                        "reopening the store appends without another header");
    }

    return passed ? 0 : 1;
}

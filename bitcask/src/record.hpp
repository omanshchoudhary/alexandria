#pragma once
#include <cstdint>
#include <optional>
#include <string>

struct Record {
    uint64_t timestamp;
    std::string key;
    std::optional<std::string> value;
};

std::string record_into_bytes(const Record& record);

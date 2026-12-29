#pragma once
#include <cstdint>
#include <expected>
#include <optional>
#include <string>

// crc, timestamp, key size and value size
const size_t HEADER_SIZE = 20;

struct Record {
    uint64_t timestamp;
    std::string key;
    std::optional<std::string> value;
};

std::string record_into_bytes(const Record& record);

// why a record could not be read
enum class ReadError {
    CutShort, // the bytes end before the record does
    Corrupt,  // crc does not match
};

// file_bytes is the whole file, this reads the one record that starts at pos
std::expected<Record, ReadError> bytes_into_record(const std::string& file_bytes, size_t pos);

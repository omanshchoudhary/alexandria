#pragma once
#include <cstdint>
#include <expected>
#include <optional>
#include <string>

// crc 4 + timestamp 8 + key size 4 + value size 4 bytes
const size_t HEADER_SIZE = 20;

struct Record {
    uint64_t timestamp;
    std::string key;
    std::optional<std::string> value;
};

void append_u32(std::string& out, uint32_t n);
void append_u64(std::string& out, uint64_t n);
uint32_t read_u32(const std::string& data, size_t pos);
uint64_t read_u64(const std::string& data, size_t pos);

std::string record_into_bytes(const Record& record);

// why a record could not be read
enum class ReadError {
    CutShort, // the bytes end before the record does
    Corrupt,  // crc does not match
};

// file_bytes is the whole file, this reads the one record that starts at pos
std::expected<Record, ReadError> bytes_into_record(const std::string& file_bytes, size_t pos);

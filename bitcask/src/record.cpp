#include "record.hpp"

// value size that means the key is deleted
const uint32_t TOMBSTONE = 0xFFFFFFFF;

// crc, timestamp, key size and value size
const size_t HEADER_SIZE = 20;

// convert the 32 bit number into 4 bytes and append to the string
void append_u32(std::string& out, uint32_t n) {
    for (int i = 0; i < 4; i++) {
        out += static_cast<char>(n & 0xFF);
        n >>= 8;
    }
}

// convert the 64 bit number into 8 bytes and append to the string
void append_u64(std::string& out, uint64_t n) {
    for (int i = 0; i < 8; i++) {
        out += static_cast<char>(n & 0xFF);
        n >>= 8;
    }
}

// take 4 bytes starting at pos and convert back into the 32 bit number
uint32_t read_u32(const std::string& data, size_t pos) {
    uint32_t n = 0;

    for (int i = 0; i < 4; i++) {
        uint32_t byte = static_cast<unsigned char>(data[pos + i]);
        n |= byte << (8 * i);
    }

    return n;
}

// take 8 bytes starting at pos and convert back into the 64 bit number
uint64_t read_u64(const std::string& data, size_t pos) {
    uint64_t n = 0;

    for (int i = 0; i < 8; i++) {
        uint64_t byte = static_cast<unsigned char>(data[pos + i]);
        n |= byte << (8 * i);
    }

    return n;
}

// one number made from all the bytes, changes if any byte changes
uint32_t crc32(const std::string& data) {
    uint32_t crc = 0xFFFFFFFF;

    for (unsigned char byte : data) {
        crc ^= byte;

        for (int i = 0; i < 8; i++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320 : crc >> 1;
        }
    }

    return ~crc;
}

std::string record_into_bytes(const Record& record) {
    std::string body;

    append_u64(body, record.timestamp);
    append_u32(body, record.key.size());
    append_u32(body, record.value ? record.value->size() : TOMBSTONE);

    body += record.key;

    // similar to rust's Option, that's why unwrapping
    if (record.value) {
        body += *record.value;
    }

    // crc is first in the record but needs the rest to exist
    std::string out;
    append_u32(out, crc32(body));
    out += body;

    return out;
}

std::expected<Record, ReadError> bytes_into_record(const std::string& file_bytes, size_t pos) {
    // pos is the start of the record, so subtract it from the file size to get
    // the remaining bytes, which may include other records as well
    size_t bytes_left = file_bytes.size() - pos;

    // not even a full header left, so the record is cut short
    if (bytes_left < HEADER_SIZE) {
        return std::unexpected(ReadError::CutShort);
    }

    uint32_t crc = read_u32(file_bytes, pos);
    uint64_t timestamp = read_u64(file_bytes, pos + 4);
    uint32_t key_size = read_u32(file_bytes, pos + 12);
    uint32_t value_size = read_u32(file_bytes, pos + 16);

    // a tombstone has no value bytes after the key
    bool deleted = value_size == TOMBSTONE;

    // header + key + value
    size_t total_size = HEADER_SIZE + key_size + (deleted ? 0 : value_size);

    // header was there but not enough for the key and value
    if (bytes_left < total_size) {
        return std::unexpected(ReadError::CutShort);
    }

    // crc covers everything after itself, if it doesn't match, the record is corrupt
    if (crc32(file_bytes.substr(pos + 4, total_size - 4)) != crc) {
        return std::unexpected(ReadError::Corrupt);
    }

    Record record;
    record.timestamp = timestamp;
    record.key = file_bytes.substr(pos + HEADER_SIZE, key_size);

    if (!deleted) {
        record.value = file_bytes.substr(pos + HEADER_SIZE + key_size, value_size);
    }

    return record;
}

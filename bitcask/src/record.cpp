#include "record.hpp"

// value size that means the key is deleted
const uint32_t TOMBSTONE = 0xFFFFFFFF;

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

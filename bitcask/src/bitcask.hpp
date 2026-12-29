#pragma once

#include "record.hpp"

#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <unordered_map>

// key points to this in keydir hashmap
struct Location {
    uint32_t file_id = 0;
    uint32_t value_size = 0;
    uint64_t value_pos = 0;
    uint64_t timestamp = 0;
};

class Bitcask {
public:
    // each store is one folder (dir)
    explicit Bitcask(const std::string& dir);

    void put(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key);
    void del(const std::string& key);

private:
    std::string file_path(uint32_t file_id);
    void fill_keydir();
    void write_record(const Record& record);

    // path of the folder with the data files
    std::string dir;

    // key -> where its value is on disk
    std::unordered_map<std::string, Location> keydir;

    // 1 means the active file is 1.data
    uint32_t active_id = 1;

    // the only file we write to
    std::ofstream active;
};

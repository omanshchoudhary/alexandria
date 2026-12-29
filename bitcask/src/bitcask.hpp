#pragma once

#include "record.hpp"

#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// key points to this in keydir hashmap
struct Location {
    uint32_t file_id = 0;
    uint32_t value_size = 0;
    uint64_t value_pos = 0;
    uint64_t timestamp = 0;
};

class Bitcask {
public:
    // each store is one folder (dir), a file is closed when it reaches max_file_size (64 MB)
    explicit Bitcask(const std::string& dir, size_t max_file_size = 64 * 1024 * 1024);

    void put(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key);
    void del(const std::string& key);
    void merge();

private:
    std::string file_path(uint32_t file_id);
    std::string hint_path(uint32_t file_id);
    std::vector<uint32_t> file_ids();
    void fill_keydir();
    std::string read_file(const std::string& path);
    void read_hint(uint32_t file_id);
    void start_next_file();
    void write_record(const Record& record);
    void save_record(const Record& record);

    // path of the folder with the data files
    std::string dir;

    // in bytes
    size_t max_file_size;

    // key -> where its value is on disk
    std::unordered_map<std::string, Location> keydir;

    // 1 means the active file is 1.data
    uint32_t active_id = 1;

    // the only file we write to
    std::ofstream active;
};

#include "bitcask.hpp"
#include "record.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <stdexcept>

#include <fcntl.h>
#include <unistd.h>

// timestamp 8 + key size 4 + value size 4 + value position 8 bytes
const size_t HINT_HEADER_SIZE = 24;

Bitcask::Bitcask(const std::string& dir, size_t max_file_size) : dir(dir), max_file_size(max_file_size) {
    // makes the folder if it is not there, a path without / at the start
    // is made inside the folder you run the program from
    std::filesystem::create_directories(dir);

    fill_keydir();

    // throw an error if opening or writing fails, by default it stays quiet
    active.exceptions(std::ios::failbit | std::ios::badbit);

    // opens the active file, app means every write goes to the end
    active.open(file_path(active_id), std::ios::binary | std::ios::app);
}

// 1 becomes my_store/1.data
std::string Bitcask::file_path(uint32_t file_id) {
    return dir + "/" + std::to_string(file_id) + ".data";
}

// 1 becomes my_store/1.hint
std::string Bitcask::hint_path(uint32_t file_id) {
    return dir + "/" + std::to_string(file_id) + ".hint";
}

// numbers of the data files that are in the folder, oldest first
std::vector<uint32_t> Bitcask::file_ids() {
    std::vector<uint32_t> ids;

    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (entry.path().extension() == ".data") {
            // stem is the name without .data
            ids.push_back(std::stoul(entry.path().stem().string()));
        }
    }

    std::sort(ids.begin(), ids.end());
    return ids;
}

// the whole file in one string
std::string Bitcask::read_file(const std::string& path) {
    std::string file_bytes(std::filesystem::file_size(path), '\0');

    std::ifstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);

    file.open(path, std::ios::binary);
    file.read(file_bytes.data(), file_bytes.size());

    return file_bytes;
}

// fills the keydir from a hint file, the positions are already in it
void Bitcask::read_hint(uint32_t file_id) {
    std::string hint_bytes = read_file(hint_path(file_id));
    size_t pos = 0;

    while (hint_bytes.size() - pos >= HINT_HEADER_SIZE) {
        Location location;
        location.file_id = file_id;
        location.timestamp = read_u64(hint_bytes, pos);
        uint32_t key_size = read_u32(hint_bytes, pos + 8);
        location.value_size = read_u32(hint_bytes, pos + 12);
        location.value_pos = read_u64(hint_bytes, pos + 16);

        pos += HINT_HEADER_SIZE;

        // a crash cut the last entry short, the old files still have its key
        if (hint_bytes.size() - pos < key_size) {
            break;
        }

        std::string key = hint_bytes.substr(pos, key_size);
        keydir[key] = location;

        pos += key_size;
    }
}

// goes through every record in every file, oldest first, and redoes it in the keydir
void Bitcask::fill_keydir() {
    std::vector<uint32_t> ids = file_ids();

    for (uint32_t file_id : ids) {
        // old files are never written again, so new records go in the next one
        active_id = file_id + 1;

        // if a merged file is the last one, the merge did not finish and its hint
        // may miss some keys, so read the data file instead
        if (file_id != ids.back() && std::filesystem::exists(hint_path(file_id))) {
            read_hint(file_id);
            continue;
        }

        std::string file_bytes = read_file(file_path(file_id));
        size_t pos = 0;

        while (pos < file_bytes.size()) {
            auto result = bytes_into_record(file_bytes, pos);

            if (!result && result.error() == ReadError::Corrupt) {
                throw std::runtime_error(file_path(file_id) + " has a damaged record");
            }

            // a crash cut the last record short, so ignore it
            if (!result) {
                // the last file is the one that was being written, remove the half record from it
                if (file_id == ids.back()) {
                    std::filesystem::resize_file(file_path(file_id), pos);
                }

                break;
            }

            Record record = *result;
            pos += HEADER_SIZE + record.key.size();

            if (record.value) {
                Location location;
                location.file_id = file_id;
                location.value_size = record.value->size();
                location.value_pos = pos;
                location.timestamp = record.timestamp;

                keydir[record.key] = location;
                pos += record.value->size();
            } else {
                keydir.erase(record.key);
            }
        }
    }
}

// closes the active file and opens the one after it
void Bitcask::start_next_file() {
    active.close();
    active_id++;
    active.open(file_path(active_id), std::ios::binary | std::ios::app);
}

// adds the record to the end of the active file
void Bitcask::write_record(const Record& record) {
    std::string bytes = record_into_bytes(record);
    size_t file_size = active.tellp();

    // no space left for this record, so close this file and start the next one
    // an empty file takes any record, even one bigger than the limit
    if (file_size > 0 && file_size + bytes.size() > max_file_size) {
        start_next_file();
    }

    active.write(bytes.data(), bytes.size());

    // without this get can't see the new value yet
    active.flush();
}

// writes a record that has a value and points the keydir at it
void Bitcask::save_record(const Record& record) {
    write_record(record);

    // update the keydir
    Location location;
    location.file_id = active_id;
    location.value_size = record.value->size();
    location.timestamp = record.timestamp;

    // value is the last thing in the record, so go back from the end by its size
    location.value_pos = static_cast<uint64_t>(active.tellp()) - record.value->size();

    keydir[record.key] = location;
}

void Bitcask::put(const std::string& key, const std::string& value) {
    // create a record object
    Record record;
    record.key = key;
    record.value = value;
    record.timestamp = std::chrono::system_clock::now().time_since_epoch().count();

    save_record(record);
}

std::optional<std::string> Bitcask::get(const std::string& key) {
    // look up the key in RAM
    auto it = keydir.find(key);
    if (it == keydir.end()) {
        return std::nullopt;
    }

    const Location& location = it->second;

    // open the file it is in, jump to the value and read it
    std::ifstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);

    file.open(file_path(location.file_id), std::ios::binary);
    file.seekg(location.value_pos);

    std::string value(location.value_size, '\0');
    file.read(value.data(), value.size());

    return value;
}

void Bitcask::del(const std::string& key) {
    // nothing to delete
    if (!keydir.contains(key)) {
        return;
    }

    // no value in the record means it is saved as a tombstone
    Record record;
    record.key = key;
    record.timestamp = std::chrono::system_clock::now().time_since_epoch().count();

    write_record(record);

    keydir.erase(key);
}

// what the keydir needs to know about one key, without the value
std::string hint_into_bytes(const std::string& key, const Location& location) {
    std::string bytes;

    append_u64(bytes, location.timestamp);
    append_u32(bytes, key.size());
    append_u32(bytes, location.value_size);
    append_u64(bytes, location.value_pos);
    bytes += key;

    return bytes;
}

// waits until a file or folder is really on the disk, not only in the page cache
void sync_to_disk(const std::string& path) {
    int file = open(path.c_str(), O_RDONLY);
    if (file == -1) {
        throw std::runtime_error("could not open " + path);
    }

    int result = fsync(file);
    close(file);

    if (result == -1) {
        throw std::runtime_error("could not sync " + path);
    }
}

// copies the records that still matter into new files, then deletes the old files
void Bitcask::merge() {
    std::vector<uint32_t> old_files = file_ids();
    std::vector<uint32_t> can_delete;
    bool all_readable = true;

    // closes the active file, merged records go in the next one
    start_next_file();
    uint32_t first_merged = active_id;

    // each merged file gets its own hint file with the same number
    std::ofstream hint;
    hint.exceptions(std::ios::failbit | std::ios::badbit);
    uint32_t hint_id = 0;

    for (uint32_t file_id : old_files) {
        std::string file_bytes = read_file(file_path(file_id));
        size_t pos = 0;

        while (pos < file_bytes.size()) {
            auto result = bytes_into_record(file_bytes, pos);

            if (!result && result.error() == ReadError::Corrupt) {
                throw std::runtime_error(file_path(file_id) + " has a damaged record");
            }

            // could not read the rest of this file
            if (!result) {
                all_readable = false;
                break;
            }

            Record record = *result;
            uint64_t value_pos = pos + HEADER_SIZE + record.key.size();

            // copy it only if the keydir points exactly at this record
            auto it = keydir.find(record.key);
            if (it != keydir.end() && it->second.file_id == file_id && it->second.value_pos == value_pos) {
                save_record(record);

                // first record of a merged file, so start its hint file
                if (hint_id != active_id) {
                    if (hint.is_open()) {
                        hint.close();
                    }

                    hint_id = active_id;
                    hint.open(hint_path(hint_id), std::ios::binary);
                }

                std::string bytes = hint_into_bytes(record.key, keydir[record.key]);
                hint.write(bytes.data(), bytes.size());
            }

            pos = value_pos + (record.value ? record.value->size() : 0);
        }

        // keep a file we could not fully read, and the ones after it,
        // they may have the tombstone for a key in it
        if (all_readable) {
            can_delete.push_back(file_id);
        }
    }

    // merged files are done, normal writes go in a new one
    start_next_file();

    if (hint.is_open()) {
        hint.close();
    }

    // after the deletes these are the only copy, so they must survive a power cut
    for (uint32_t file_id = first_merged; file_id < active_id; file_id++) {
        sync_to_disk(file_path(file_id));

        // no hint if there was nothing to merge
        if (std::filesystem::exists(hint_path(file_id))) {
            sync_to_disk(hint_path(file_id));
        }
    }

    // the folder has the names of the new files
    sync_to_disk(dir);

    // oldest first, so a tombstone is never deleted before the value it deletes
    for (uint32_t file_id : can_delete) {
        std::filesystem::remove(hint_path(file_id));
        std::filesystem::remove(file_path(file_id));

        // the disk has to delete them in this order too
        sync_to_disk(dir);
    }
}

#include "bitcask.hpp"
#include "record.hpp"

#include <chrono>
#include <filesystem>

Bitcask::Bitcask(const std::string& dir) : dir(dir) {
    // makes the folder if it is not there, a path without / at the start
    // is made inside the folder you run the program from
    std::filesystem::create_directories(dir);

    // throw an error if opening or writing fails, by default it stays quiet
    active.exceptions(std::ios::failbit | std::ios::badbit);

    // opens the active file, app means every write goes to the end
    active.open(dir + "/" + std::to_string(active_id) + ".data", std::ios::binary | std::ios::app);
}

// adds the record to the end of the active file
void Bitcask::write_record(const Record& record) {
    std::string bytes = record_into_bytes(record);
    active.write(bytes.data(), bytes.size());

    // without this get can't see the new value yet
    active.flush();
}

void Bitcask::put(const std::string& key, const std::string& value) {
    // create a record object
    Record record;
    record.key = key;
    record.value = value;
    record.timestamp = std::chrono::system_clock::now().time_since_epoch().count();

    write_record(record);

    // update the keydir
    Location location;
    location.file_id = active_id;
    location.value_size = value.size();
    location.timestamp = record.timestamp;

    // value is the last thing in the record, so go back from the end by its size
    location.value_pos = static_cast<uint64_t>(active.tellp()) - value.size();

    keydir[key] = location;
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

    file.open(dir + "/" + std::to_string(location.file_id) + ".data", std::ios::binary);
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

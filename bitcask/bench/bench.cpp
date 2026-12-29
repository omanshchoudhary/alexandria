#include "bitcask.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <random>
#include <vector>

namespace fs = std::filesystem;

const int KEYS = 100'000;
const int WRITES = 1'000'000;
const int VALUE_SIZE = 100;
const int SEED = 42;
const int RUNS = 5;

// size of all the files with this extension together
size_t disk_size(const std::string& dir, const std::string& extension) {
    size_t size = 0;
    for (const auto& entry : fs::directory_iterator(dir)) {
        if (entry.path().extension() == extension) {
            size += entry.file_size();
        }
    }
    return size;
}

double seconds_since(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// the number of the write, filled up with x to VALUE_SIZE
std::string make_value(int write) {
    std::string value = std::to_string(write);
    value.resize(VALUE_SIZE, 'x');
    return value;
}

// one full run on an empty store, prints one line and returns how many values were wrong
int run(int number, const std::string& dir) {
    fs::remove_all(dir);

    // pick the keys before starting the clock, the same seed gives the same keys every run
    std::mt19937 rng(SEED);
    std::vector<int> picked;
    for (int i = 0; i < WRITES; i++) {
        picked.push_back(rng() % KEYS);
    }

    Bitcask db(dir);

    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < WRITES; i++) {
        db.put("key" + std::to_string(picked[i]), make_value(i));
    }
    double write_seconds = seconds_since(start);

    size_t before = disk_size(dir, ".data");

    start = std::chrono::steady_clock::now();
    db.merge();
    double merge_seconds = seconds_since(start);

    size_t data_after = disk_size(dir, ".data");
    size_t hints_after = disk_size(dir, ".hint");

    // every key must still have the value of its last write
    std::vector<int> last_write(KEYS, -1);
    for (int i = 0; i < WRITES; i++) {
        last_write[picked[i]] = i;
    }

    int live_keys = 0;
    int wrong = 0;
    for (int key = 0; key < KEYS; key++) {
        auto value = db.get("key" + std::to_string(key));

        if (last_write[key] == -1) {
            wrong += value.has_value();
        } else {
            live_keys++;
            wrong += value != make_value(last_write[key]);
        }
    }

    std::cout << number << "," << WRITES << "," << KEYS << "," << VALUE_SIZE << "," << live_keys << "," << write_seconds << "," << static_cast<int>(WRITES / write_seconds) << ","
              << before << "," << data_after << "," << hints_after << "," << merge_seconds << "," << wrong << "\n";

    fs::remove_all(dir);
    return wrong;
}

int main(int, char** argv) {
    // next to the program, so in build/
    std::string dir = (fs::path(argv[0]).parent_path() / "bench_store").string();

    std::cout << "run,writes,keys,value_size,live_keys,write_seconds,writes_per_second,bytes_before,data_bytes_after,hint_bytes_after,merge_seconds,wrong_values\n";

    int wrong = 0;
    for (int i = 1; i <= RUNS; i++) {
        wrong += run(i, dir);
    }

    return wrong == 0 ? 0 : 1;
}

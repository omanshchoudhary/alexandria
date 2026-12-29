#include "bitcask.hpp"
#include "record.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

const std::string STORE = (fs::temp_directory_path() / "bitcask_test_store").string();
const std::string FIRST_FILE = STORE + "/1.data";

int failed = 0;

void check(const std::string& name, bool ok) {
    std::cout << (ok ? "ok    " : "FAIL  ") << name << "\n";

    if (!ok) {
        failed++;
    }
}

void test_record() {
    std::string bytes = record_into_bytes(Record{1, "name", "omansh"});
    auto record = bytes_into_record(bytes, 0);

    check("record comes back the same", record && record->timestamp == 1 && record->key == "name" && record->value == "omansh");

    bool all_cut_short = true;
    for (size_t size = 0; size < bytes.size(); size++) {
        auto result = bytes_into_record(bytes.substr(0, size), 0);
        all_cut_short = all_cut_short && !result && result.error() == ReadError::CutShort;
    }
    check("record cut at any length is cut short", all_cut_short);

    bool all_caught = true;
    for (size_t i = 0; i < bytes.size(); i++) {
        std::string damaged = bytes;
        damaged[i] ^= 1;
        all_caught = all_caught && !bytes_into_record(damaged, 0);
    }
    check("record with any byte changed is not accepted", all_caught);
}

void test_put_get_del() {
    fs::remove_all(STORE);

    {
        Bitcask db(STORE);
        db.put("A", "1");
        db.put("B", "2");
        db.put("A", "3");
        db.del("B");

        check("latest value wins", db.get("A") == "3");
        check("deleted key is gone", !db.get("B"));
        check("key that was never there is not found", !db.get("C"));
    }

    Bitcask db(STORE);
    check("reopen: latest value is still there", db.get("A") == "3");
    check("reopen: deleted key is still gone", !db.get("B"));
}

void test_empty_value() {
    fs::remove_all(STORE);

    {
        Bitcask db(STORE);
        db.put("empty", "");
        db.put("deleted", "");
        db.del("deleted");
    }

    Bitcask db(STORE);
    check("empty value is saved", db.get("empty") == "");
    check("empty value is not the same as deleted", !db.get("deleted"));
}

void test_last_record_cut() {
    fs::remove_all(STORE);

    {
        Bitcask db(STORE);
        db.put("A", "1");
        db.put("B", "a long last value");
    }

    fs::resize_file(FIRST_FILE, fs::file_size(FIRST_FILE) - 10);

    {
        Bitcask db(STORE);
        check("cut last record is ignored", !db.get("B"));
        check("everything before it loads", db.get("A") == "1");
        check("half record is removed from the file", fs::file_size(FIRST_FILE) == HEADER_SIZE + 2);
        db.put("C", "after the crash");
    }

    Bitcask db(STORE);
    check("writes after the crash are kept", db.get("A") == "1" && db.get("C") == "after the crash");

    db.merge();
    check("merge can delete the file after a crash", !fs::exists(FIRST_FILE));
    check("merge after a crash keeps the values", db.get("A") == "1" && db.get("C") == "after the crash");
}

void test_flipped_byte() {
    fs::remove_all(STORE);

    {
        Bitcask db(STORE);
        db.put("A", "1");
        db.put("B", "2");
    }

    // the value of A, right after the header and the 1 byte key
    std::fstream file(FIRST_FILE, std::ios::binary | std::ios::in | std::ios::out);
    file.seekp(HEADER_SIZE + 1);
    file.put('9');
    file.close();

    bool caught = false;
    try {
        Bitcask db(STORE);
    } catch (const std::runtime_error&) {
        caught = true;
    }
    check("flipped byte in a value is caught on open", caught);
}

void test_file_rotation() {
    fs::remove_all(STORE);

    {
        // each record is 23 bytes, so 4 fit in 100
        Bitcask db(STORE, 100);
        for (int i = 0; i < 5; i++) {
            db.put("k" + std::to_string(i), "v");
        }

        check("full file is closed", fs::file_size(FIRST_FILE) == 92);
        check("next record goes in a new file", fs::file_size(STORE + "/2.data") == 23);
        check("get finds values in both files", db.get("k0") == "v" && db.get("k4") == "v");

        db.put("big", std::string(500, 'x'));
        check("record bigger than the limit is saved", db.get("big") == std::string(500, 'x'));

        db.del("k0");
    }

    Bitcask db(STORE, 100);
    check("reopen: all files are loaded", db.get("k1") == "v" && db.get("k4") == "v" && db.get("big") == std::string(500, 'x'));
    check("reopen: delete in a later file still counts", !db.get("k0"));
}

void test_big_first_record() {
    fs::remove_all(STORE);

    Bitcask db(STORE, 100);
    db.put("big", std::string(500, 'x'));

    check("empty file takes a record bigger than the limit", fs::file_size(FIRST_FILE) == 523);
}

void test_missing_files() {
    fs::remove_all(STORE);

    {
        // limit of 1 byte, so every record gets its own file, 1.data to 12.data
        Bitcask db(STORE, 1);
        for (int i = 1; i <= 12; i++) {
            db.put("A", std::to_string(i));
        }
    }

    {
        // opening makes 13.data
        Bitcask db(STORE, 1);
        check("reopen: 12.data is newer than 9.data", db.get("A") == "12");
    }

    for (int i = 1; i <= 3; i++) {
        fs::remove(STORE + "/" + std::to_string(i) + ".data");
    }

    Bitcask db(STORE, 1);
    check("reopen: works when the first files are gone", db.get("A") == "12");

    db.put("A", "new");
    check("new writes go after the last file", fs::file_size(STORE + "/14.data") > 0 && !fs::exists(FIRST_FILE));
}

// size of all the data files in the store together
size_t store_size() {
    size_t size = 0;
    for (const auto& entry : fs::directory_iterator(STORE)) {
        if (entry.path().extension() == ".data") {
            size += entry.file_size();
        }
    }
    return size;
}

std::string read_whole_file(const fs::path& path) {
    std::string bytes(fs::file_size(path), '\0');
    std::ifstream file(path, std::ios::binary);
    file.read(bytes.data(), bytes.size());
    return bytes;
}

void test_merge() {
    fs::remove_all(STORE);

    {
        Bitcask db(STORE);
        db.put("A", "1");
        db.put("B", "2");
        db.put("A", "3");
        db.del("B");
        db.merge();

        // one record with a 1 byte key and a 1 byte value
        check("merge: only A=3 is left on disk", store_size() == HEADER_SIZE + 2);
        check("merge: get still works", db.get("A") == "3" && !db.get("B"));

        db.put("A", "4");
    }

    {
        Bitcask db(STORE);
        check("merge, reopen: write after the merge wins", db.get("A") == "4");
        check("merge, reopen: deleted key is still gone", !db.get("B"));
        db.merge();
    }

    Bitcask db(STORE);
    check("merge twice: value is still there", db.get("A") == "4" && store_size() == HEADER_SIZE + 2);
}

void test_merge_many_files() {
    fs::remove_all(STORE);
    Bitcask db(STORE, 100);

    for (int i = 0; i < 200; i++) {
        db.put("k" + std::to_string(i % 20), std::to_string(i));
    }
    for (int i = 0; i < 5; i++) {
        db.del("k" + std::to_string(i));
    }
    db.merge();

    bool all_right = true;
    for (int i = 0; i < 20; i++) {
        auto value = db.get("k" + std::to_string(i));
        all_right = all_right && (i < 5 ? !value : value == std::to_string(180 + i));
    }
    check("merge: right values when it needs more than one file", all_right);

    bool under_limit = true;
    for (const auto& entry : fs::directory_iterator(STORE)) {
        under_limit = under_limit && (entry.path().extension() == ".hint" || entry.file_size() <= 100);
    }
    check("merge: merged files follow the size limit", under_limit);
}

void test_hint_files() {
    fs::remove_all(STORE);
    Bitcask db(STORE, 100);

    for (int i = 0; i < 40; i++) {
        db.put("k" + std::to_string(i % 20), "value" + std::to_string(i));
    }
    db.merge();

    int keys = 0;
    int hint_files = 0;
    bool all_right = true;

    for (const auto& entry : fs::directory_iterator(STORE)) {
        if (entry.path().extension() != ".hint") {
            continue;
        }
        hint_files++;

        std::string hint = read_whole_file(entry.path());
        std::string data = read_whole_file(fs::path(entry.path()).replace_extension(".data"));

        // timestamp, key size, value size, value position, key
        size_t pos = 0;
        while (pos < hint.size()) {
            uint32_t key_size = read_u32(hint, pos + 8);
            uint32_t value_size = read_u32(hint, pos + 12);
            uint64_t value_pos = read_u64(hint, pos + 16);
            std::string key = hint.substr(pos + 24, key_size);

            all_right = all_right && db.get(key) == data.substr(value_pos, value_size);
            keys++;
            pos += 24 + key_size;
        }
    }
    check("hint: every position points at the right value", all_right);
    check("hint: every key is in a hint file once", keys == 20);
    check("hint: more than one merged file, more than one hint", hint_files > 1);

    db.del("k0");
    db.merge();

    bool all_have_data = true;
    for (const auto& entry : fs::directory_iterator(STORE)) {
        all_have_data = all_have_data && fs::exists(fs::path(entry.path()).replace_extension(".data"));
    }
    check("hint: deleted together with its data file", all_have_data);
}

void test_reading_hints() {
    const std::string DATA = STORE + "/2.data";
    const std::string HINT = STORE + "/2.hint";
    fs::remove_all(STORE);

    {
        Bitcask db(STORE);
        db.put("A", "1");
        db.put("B", "2");
        db.put("A", "3");
        db.put("empty", "");
        db.del("B");
        db.merge();
        db.put("C", "4");
    }

    {
        Bitcask db(STORE);
        check("hint, reopen: right values", db.get("A") == "3" && db.get("empty") == "" && db.get("C") == "4" && !db.get("B"));
    }

    // damage the first byte, reading the data file would throw an error
    std::string data = read_whole_file(DATA);
    std::ofstream(DATA, std::ios::binary) << char(data[0] ^ 1) << data.substr(1);

    bool opened = true;
    try {
        Bitcask db(STORE);
        opened = db.get("A") == "3";
    } catch (const std::runtime_error&) {
        opened = false;
    }
    check("hint, reopen: reads the hint and not the data file", opened);
    std::ofstream(DATA, std::ios::binary) << data;

    // the merge crashed before it was done, so the merged file is the last one
    for (const auto& entry : fs::directory_iterator(STORE)) {
        if (entry.path().stem() != "2") {
            fs::remove(entry.path());
        }
    }
    fs::resize_file(HINT, 10);

    Bitcask db(STORE);
    check("hint, reopen: not used for the last file", db.get("A") == "3" && db.get("empty") == "");
}

// a crash leaves the old files and a part of the merged file, or only some of the old files deleted
void test_merge_crash() {
    const std::string BEFORE = STORE + "_before";
    const std::string MERGED = STORE + "_merged";
    fs::remove_all(STORE);
    fs::remove_all(BEFORE);
    fs::remove_all(MERGED);

    {
        // limit of 1 byte, so 1.data to 5.data have one record each
        Bitcask db(STORE, 1);
        db.put("A", "1");
        db.put("B", "2");
        db.put("A", "3");
        db.del("B");
        db.put("C", "4");
    }

    fs::copy(STORE, BEFORE);
    {
        Bitcask db(STORE);
        db.merge();
    }
    fs::copy(STORE, MERGED);

    // opening made 6.data, so the merged file is 7.data
    const std::string MERGED_FILE = STORE + "/7.data";
    size_t merged_size = fs::file_size(MERGED_FILE);

    auto all_right = [] {
        Bitcask db(STORE);
        return db.get("A") == "3" && !db.get("B") && db.get("C") == "4";
    };

    bool right_while_copying = true;
    for (size_t size = 0; size <= merged_size; size++) {
        fs::remove_all(STORE);
        fs::copy(BEFORE, STORE);
        fs::copy(MERGED + "/7.data", MERGED_FILE);
        fs::resize_file(MERGED_FILE, size);
        right_while_copying = right_while_copying && all_right();
    }
    check("merge: crash while copying loses nothing", right_while_copying);

    bool right_while_deleting = true;
    for (int deleted = 0; deleted <= 5; deleted++) {
        fs::remove_all(STORE);
        fs::copy(BEFORE, STORE);
        fs::copy(MERGED + "/7.data", MERGED_FILE);
        for (int i = 1; i <= deleted; i++) {
            fs::remove(STORE + "/" + std::to_string(i) + ".data");
        }
        right_while_deleting = right_while_deleting && all_right();
    }
    check("merge: crash while deleting loses nothing", right_while_deleting);

    fs::remove_all(BEFORE);
    fs::remove_all(MERGED);
}

void test_merge_keeps_unreadable_file() {
    fs::remove_all(STORE);

    {
        Bitcask db(STORE);
        db.put("A", "1");
        db.put("B", "2");
    }

    {
        // opening makes 2.data, so 1.data is not the last file anymore
        Bitcask db(STORE);
    }

    // last byte of A's key size, the record now looks longer than the file
    std::fstream file(FIRST_FILE, std::ios::binary | std::ios::in | std::ios::out);
    file.seekp(15);
    file.put('\x80');
    file.close();

    Bitcask db(STORE);
    db.merge();
    check("merge: file it could not read is not deleted", fs::exists(FIRST_FILE));
}

int main() {
    test_record();
    test_put_get_del();
    test_empty_value();
    test_last_record_cut();
    test_flipped_byte();
    test_file_rotation();
    test_big_first_record();
    test_missing_files();
    test_merge();
    test_merge_many_files();
    test_hint_files();
    test_reading_hints();
    test_merge_crash();
    test_merge_keeps_unreadable_file();

    fs::remove_all(STORE);

    std::cout << (failed == 0 ? "all passed" : std::to_string(failed) + " failed") << "\n";
    return failed;
}

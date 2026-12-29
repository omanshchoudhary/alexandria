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
        db.put("C", "after the crash");
    }

    Bitcask db(STORE);
    check("writes after the crash are kept", db.get("A") == "1" && db.get("C") == "after the crash");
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

int main() {
    test_record();
    test_put_get_del();
    test_empty_value();
    test_last_record_cut();
    test_flipped_byte();
    test_file_rotation();
    test_big_first_record();
    test_missing_files();

    fs::remove_all(STORE);

    std::cout << (failed == 0 ? "all passed" : std::to_string(failed) + " failed") << "\n";
    return failed;
}

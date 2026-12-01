#include "coalesced_hashmap.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <map>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace coalesced_hashmap;

int64_t random_int64() {
    int64_t r = ((int64_t) rand() << 48) | ((int64_t) rand() << 32) | ((int64_t) rand() << 16) | rand();
    return r == 0 ? 1 : r;
}

int test() {
    srand(time(NULL));
    int N = 1000000;
    CoalescedHashMap<std::string, int> map;
    CoalescedHashSet<std::string> set;

    for (int j = 0; j < 5; j++) {
        std::map<int64_t, int> test_number;

        for (int i = 0; i < N; i++) {
            auto key = random_int64();
            test_number[key] = i;
        }

        std::cout << "test number size:" << test_number.size() << std::endl;

        for (auto &i: test_number) {
            map.Insert(std::to_string(i.first), i.second);
            set.Insert(std::to_string(i.first));
        }

        std::cout << "size:" << map.Size() << std::endl;

        int value = 0;
        for (auto &i: test_number) {
            if (map.Find(std::to_string(i.first), value)) {
//                std::cout << "key: " << i.first << " value: " << value << std::endl;
            } else {
                std::cout << "key: " << i.first << " not found" << std::endl;
                return -1;
            }
            if (value != i.second) {
                std::cout << "key: " << i.first << " value: " << value << " not equal" << std::endl;
                return -1;
            }

            if (set.Contains(std::to_string(i.first))) {
//                std::cout << "key: " << i.first << std::endl;
            } else {
                std::cout << "key: " << i.first << " not found" << std::endl;
                return -1;
            }
        }

        std::cout << "size:" << map.Size() << std::endl;
        std::cout << "capacity:" << map.Capacity() << std::endl;
        std::cout << "main_position_size:" << map.MainPositionSize() << std::endl;
        auto chain_status = map.ChainStatus();
        for (auto &item: chain_status) {
            std::cout << "chain length: " << item.first << " count: " << item.second << std::endl;
        }

//        for (auto it = map.Begin(); it != map.End(); ++it) {
//            std::cout << "key: " << it.GetKey() << " value: " << it.GetValue() << std::endl;
//        }

        for (auto &i: test_number) {
            if (!map.Erase(std::to_string(i.first))) {
                std::cout << "erase key: " << i.first << " failed" << std::endl;
                return -1;
            }
            if (!set.Erase(std::to_string(i.first))) {
                std::cout << "erase key: " << i.first << " failed" << std::endl;
                return -1;
            }
        }
    }

    return 0;
}

std::vector<int64_t> make_unique_keys(int n, uint64_t seed) {
    std::vector<int64_t> keys;
    keys.reserve(n);
    std::unordered_set<int64_t> seen;
    seen.reserve(static_cast<size_t>(n) * 2);
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int64_t> dist;
    while ((int)keys.size() < n) {
        int64_t key = dist(rng);
        if (seen.insert(key).second) {
            keys.push_back(key);
        }
    }
    return keys;
}

std::vector<int64_t> make_missing_keys(const std::vector<int64_t>& present, uint64_t seed) {
    std::unordered_set<int64_t> seen(present.begin(), present.end());
    std::vector<int64_t> missing;
    missing.reserve(present.size());
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int64_t> dist;
    while (missing.size() < present.size()) {
        int64_t key = dist(rng);
        if (seen.insert(key).second) {
            missing.push_back(key);
        }
    }
    return missing;
}

template<typename F>
int64_t time_ms(F fn) {
    auto begin = std::chrono::high_resolution_clock::now();
    fn();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::high_resolution_clock::now() - begin).count();
}

int run_shared_benchmarks(int n) {
    if (n <= 0) {
        std::cout << "benchmark n must be positive" << std::endl;
        return -1;
    }

    const uint64_t present_seed = 20261201ull;
    const uint64_t missing_seed = 20261201ull + 1;
    std::cout << "Generating " << n << " shared keys (seed " << present_seed << ")..." << std::endl;
    std::vector<int64_t> keys = make_unique_keys(n, present_seed);
    std::vector<int64_t> missing = make_missing_keys(keys, missing_seed);
    std::cout << "Generated " << keys.size() << " present keys and "
              << missing.size() << " missing keys" << std::endl;

    auto report = [](const char* name, int64_t insert_ms, int64_t hit_ms, int64_t miss_ms,
                     int64_t erase_ms, int size, int capacity, size_t memory) {
        std::cout << "--- " << name << " ---" << std::endl;
        std::cout << "Insert time:      " << insert_ms << " ms" << std::endl;
        std::cout << "Hit find time:    " << hit_ms << " ms" << std::endl;
        std::cout << "Miss find time:   " << miss_ms << " ms" << std::endl;
        std::cout << "Erase time:       " << erase_ms << " ms" << std::endl;
        std::cout << "Size:             " << size << std::endl;
        std::cout << "Capacity:         " << capacity << std::endl;
        std::cout << "Memory (approx):  " << memory << " bytes" << std::endl;
        std::cout << std::endl;
    };

    {
        CoalescedHashMap<int64_t, int64_t> map;
        bool ok = true;
        int64_t insert_ms = time_ms([&]() {
            for (auto key : keys) {
                if (!map.Insert(key, key)) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "CoalescedHashMap insert failed" << std::endl;
            return -1;
        }
        int64_t hit_ms = time_ms([&]() {
            for (auto key : keys) {
                int64_t value = 0;
                if (!map.Find(key, value) || value != key) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "CoalescedHashMap hit find failed" << std::endl;
            return -1;
        }
        int64_t miss_ms = time_ms([&]() {
            for (auto key : missing) {
                int64_t value = 0;
                if (map.Find(key, value)) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "CoalescedHashMap miss find failed" << std::endl;
            return -1;
        }
        int size = map.Size();
        int capacity = map.Capacity();
        size_t memory = map.MemoryUsage();
        int64_t erase_ms = time_ms([&]() {
            for (auto key : keys) {
                if (!map.Erase(key)) {
                    ok = false;
                }
            }
        });
        if (!ok || map.Size() != 0) {
            std::cout << "CoalescedHashMap erase failed" << std::endl;
            return -1;
        }
        report("CoalescedHashMap", insert_ms, hit_ms, miss_ms, erase_ms, size, capacity, memory);
    }

    {
        std::unordered_map<int64_t, int64_t> map;
        map.reserve(static_cast<size_t>(n));
        int64_t insert_ms = time_ms([&]() {
            for (auto key : keys) {
                map[key] = key;
            }
        });
        bool ok = true;
        int64_t hit_ms = time_ms([&]() {
            for (auto key : keys) {
                auto it = map.find(key);
                if (it == map.end() || it->second != key) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "std::unordered_map hit find failed" << std::endl;
            return -1;
        }
        int64_t miss_ms = time_ms([&]() {
            for (auto key : missing) {
                if (map.find(key) != map.end()) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "std::unordered_map miss find failed" << std::endl;
            return -1;
        }
        int size = (int)map.size();
        int capacity = (int)map.bucket_count();
        size_t memory = sizeof(map) + map.bucket_count() * sizeof(void*)
                        + map.size() * (sizeof(int64_t) * 2 + sizeof(void*));
        int64_t erase_ms = time_ms([&]() {
            for (auto key : keys) {
                if (map.erase(key) == 0) {
                    ok = false;
                }
            }
        });
        if (!ok || !map.empty()) {
            std::cout << "std::unordered_map erase failed" << std::endl;
            return -1;
        }
        report("std::unordered_map", insert_ms, hit_ms, miss_ms, erase_ms, size, capacity, memory);
    }

    {
        CoalescedHashSet<int64_t> set;
        bool ok = true;
        int64_t insert_ms = time_ms([&]() {
            for (auto key : keys) {
                if (!set.Insert(key)) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "CoalescedHashSet insert failed" << std::endl;
            return -1;
        }
        int64_t hit_ms = time_ms([&]() {
            for (auto key : keys) {
                if (!set.Contains(key)) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "CoalescedHashSet hit find failed" << std::endl;
            return -1;
        }
        int64_t miss_ms = time_ms([&]() {
            for (auto key : missing) {
                if (set.Contains(key)) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "CoalescedHashSet miss find failed" << std::endl;
            return -1;
        }
        int size = set.Size();
        int capacity = set.Capacity();
        size_t memory = set.MemoryUsage();
        int64_t erase_ms = time_ms([&]() {
            for (auto key : keys) {
                if (!set.Erase(key)) {
                    ok = false;
                }
            }
        });
        if (!ok || set.Size() != 0) {
            std::cout << "CoalescedHashSet erase failed" << std::endl;
            return -1;
        }
        report("CoalescedHashSet", insert_ms, hit_ms, miss_ms, erase_ms, size, capacity, memory);
    }

    {
        std::unordered_set<int64_t> set;
        set.reserve(static_cast<size_t>(n));
        int64_t insert_ms = time_ms([&]() {
            for (auto key : keys) {
                set.insert(key);
            }
        });
        bool ok = true;
        int64_t hit_ms = time_ms([&]() {
            for (auto key : keys) {
                if (set.find(key) == set.end()) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "std::unordered_set hit find failed" << std::endl;
            return -1;
        }
        int64_t miss_ms = time_ms([&]() {
            for (auto key : missing) {
                if (set.find(key) != set.end()) {
                    ok = false;
                }
            }
        });
        if (!ok) {
            std::cout << "std::unordered_set miss find failed" << std::endl;
            return -1;
        }
        int size = (int)set.size();
        int capacity = (int)set.bucket_count();
        size_t memory = sizeof(set) + set.bucket_count() * sizeof(void*)
                        + set.size() * (sizeof(int64_t) + sizeof(void*));
        int64_t erase_ms = time_ms([&]() {
            for (auto key : keys) {
                if (set.erase(key) == 0) {
                    ok = false;
                }
            }
        });
        if (!ok || !set.empty()) {
            std::cout << "std::unordered_set erase failed" << std::endl;
            return -1;
        }
        report("std::unordered_set", insert_ms, hit_ms, miss_ms, erase_ms, size, capacity, memory);
    }

    // Load-factor samples on a pre-sized table using a prefix of the same keys.
    const int load_cap = 1259;
    if (n >= load_cap) {
        const int loads[] = {630, 944, 1259};
        std::cout << "--- CoalescedHashMap load-factor samples (capacity "
                  << load_cap << ") ---" << std::endl;
        for (int load : loads) {
            CoalescedHashMap<int64_t, int64_t> map(load_cap);
            for (int i = 0; i < load; i++) {
                map.Insert(keys[i], keys[i]);
            }
            bool ok = true;
            int64_t hit_ms = time_ms([&]() {
                for (int i = 0; i < load; i++) {
                    int64_t value = 0;
                    if (!map.Find(keys[i], value) || value != keys[i]) {
                        ok = false;
                    }
                }
            });
            if (!ok || map.Capacity() != load_cap) {
                std::cout << "load-factor sample failed at " << load << std::endl;
                return -1;
            }
            std::cout << "load " << load << "/" << load_cap
                      << " hit find: " << hit_ms << " ms"
                      << " memory: " << map.MemoryUsage() << " bytes" << std::endl;
        }
        std::cout << std::endl;
    }

    return 0;
}

// Deterministic correctness tests. Checks always run (do not use assert as the
// only guard): Release builds define NDEBUG, so assert() would be compiled out.
namespace {

int g_passed = 0;
int g_failed = 0;

bool test_check(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cout << "CHECK failed at " << file << ":" << line
                  << " : " << expr << std::endl;
        return false;
    }
    return true;
}

// Single-line macro so CRLF line endings cannot break backslash continuation.
#define TEST_CHECK(cond) do { if (!test_check(static_cast<bool>(cond), #cond, __FILE__, __LINE__)) return false; } while (0)

struct ConstantHash {
    size_t operator()(int key) const {
        (void)key;
        return 1;
    }
};

struct IdentityHash {
    size_t operator()(int key) const {
        return static_cast<size_t>(key);
    }
};

template<typename Set>
std::vector<int> collect_set_keys(const Set& set) {
    std::vector<int> keys;
    for (auto it = set.Begin(); it != set.End(); ++it) {
        keys.push_back(it.GetKey());
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

template<typename Map>
std::map<int, int> collect_map_entries(const Map& map) {
    std::map<int, int> entries;
    for (auto it = map.Begin(); it != map.End(); ++it) {
        entries[it.GetKey()] = it.GetValue();
    }
    return entries;
}

int chain_status_total(const std::map<int, int>& status) {
    int total = 0;
    for (auto& item : status) {
        total += item.first * item.second;
    }
    return total;
}


template<typename T>
void move_assign_maybe_self(T& dest, T& src) {
    dest = static_cast<T&&>(src);
}

bool expect_int_keys(const std::vector<int>& got, const std::vector<int>& expected_unsorted) {
    std::vector<int> expected = expected_unsorted;
    std::sort(expected.begin(), expected.end());
    return got == expected;
}

bool test_empty_container() {
    CoalescedHashMap<int, int> map;
    CoalescedHashSet<int> set;

    TEST_CHECK(map.Size() == 0);
    TEST_CHECK(set.Size() == 0);
    TEST_CHECK(map.Capacity() == 1);
    TEST_CHECK(set.Capacity() == 1);
    TEST_CHECK(map.MainPositionSize() == 0);
    TEST_CHECK(set.MainPositionSize() == 0);
    TEST_CHECK(map.ChainStatus().empty());
    TEST_CHECK(set.ChainStatus().empty());

    int value = 42;
    TEST_CHECK(!map.Find(1, value));
    TEST_CHECK(value == 42);
    TEST_CHECK(!set.Contains(1));
    int found_key = 42;
    TEST_CHECK(!set.Find(1, found_key));
    TEST_CHECK(found_key == 42);
    TEST_CHECK(!map.Erase(1));
    TEST_CHECK(!set.Erase(1));
    TEST_CHECK(!(map.Begin() != map.End()));
    TEST_CHECK(!(set.Begin() != set.End()));

    // Default-constructed keys must not be treated as occupied on an empty table.
    TEST_CHECK(!map.Find(0, value));
    TEST_CHECK(value == 42);
    TEST_CHECK(!map.Contains(0));
    TEST_CHECK(!set.Contains(0));
    TEST_CHECK(!set.Find(0, found_key));
    TEST_CHECK(found_key == 42);
    TEST_CHECK(!map.Erase(0));
    TEST_CHECK(!set.Erase(0));
    TEST_CHECK(map.Size() == 0);
    TEST_CHECK(set.Size() == 0);
    TEST_CHECK(map.Capacity() == 1);
    TEST_CHECK(set.Capacity() == 1);
    return true;
}

bool test_min_capacity_and_first_rehash() {
    CoalescedHashMap<int, int> map(1);
    CoalescedHashSet<int> set(1);

    TEST_CHECK(map.Capacity() == 1);
    TEST_CHECK(set.Capacity() == 1);
    // Free slots must not look occupied: an uninitialized Node::key of a
    // primitive Key type used to make Size() nonzero and, at capacity 1,
    // Insert of a second key walked a self-cycle in next.
    TEST_CHECK(map.Size() == 0);
    TEST_CHECK(set.Size() == 0);

    map.Insert(7, 70);
    set.Insert(7);
    TEST_CHECK(map.Size() == 1);
    TEST_CHECK(set.Size() == 1);
    TEST_CHECK(map.Capacity() == 1);
    TEST_CHECK(set.Capacity() == 1);

    int value = 0;
    TEST_CHECK(map.Find(7, value));
    TEST_CHECK(value == 70);
    TEST_CHECK(set.Contains(7));

    // Second insert on a full table of capacity 1 must rehash.
    // FindNextCapacity(1 * 2 + 1) == FindNextCapacity(3) == 5.
    map.Insert(8, 80);
    set.Insert(8);
    TEST_CHECK(map.Size() == 2);
    TEST_CHECK(set.Size() == 2);
    TEST_CHECK(map.Capacity() == 5);
    TEST_CHECK(set.Capacity() == 5);
    TEST_CHECK(map.Find(7, value) && value == 70);
    TEST_CHECK(map.Find(8, value) && value == 80);
    TEST_CHECK(set.Contains(7));
    TEST_CHECK(set.Contains(8));
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {7, 8}));

    std::map<int, int> entries = collect_map_entries(map);
    TEST_CHECK(entries.size() == 2);
    TEST_CHECK(entries[7] == 70);
    TEST_CHECK(entries[8] == 80);
    return true;
}

bool test_duplicate_keys_overwrite() {
    CoalescedHashMap<std::string, int> map;
    CoalescedHashSet<std::string> set;

    map.Insert("alpha", 1);
    map.Insert("alpha", 2);
    set.Insert("alpha");
    set.Insert("alpha");

    TEST_CHECK(map.Size() == 1);
    TEST_CHECK(set.Size() == 1);
    int value = 0;
    TEST_CHECK(map.Find("alpha", value));
    TEST_CHECK(value == 2);
    TEST_CHECK(set.Contains("alpha"));
    TEST_CHECK(!map.Find("missing", value));
    return true;
}

bool test_erase_missing_and_double_erase() {
    CoalescedHashMap<int, int> map;
    CoalescedHashSet<int> set;
    map.Insert(3, 30);
    set.Insert(3);

    TEST_CHECK(!map.Erase(4));
    TEST_CHECK(!set.Erase(4));
    TEST_CHECK(map.Size() == 1);
    TEST_CHECK(set.Size() == 1);
    TEST_CHECK(map.Erase(3));
    TEST_CHECK(set.Erase(3));
    TEST_CHECK(map.Size() == 0);
    TEST_CHECK(set.Size() == 0);
    TEST_CHECK(!map.Erase(3));
    TEST_CHECK(!set.Erase(3));
    int value = 99;
    TEST_CHECK(!map.Find(3, value));
    TEST_CHECK(value == 99);
    TEST_CHECK(!set.Contains(3));
    return true;
}

bool test_zero_value_allowed() {
    // A zero *value* is a normal payload, independent of key occupancy.
    CoalescedHashMap<int, int> map;
    map.Insert(11, 0);
    int value = 1;
    TEST_CHECK(map.Find(11, value));
    TEST_CHECK(value == 0);
    TEST_CHECK(map.Size() == 1);
    return true;
}

bool test_hash_collisions_chain_delete_and_reinsert() {
    // All keys share one main position so we can target head / middle / tail.
    const int cap = 7;
    CoalescedHashMap<int, int, ConstantHash> map(cap);
    CoalescedHashSet<int, ConstantHash> set(cap);

    const int keys[] = {2, 4, 6, 8, 10};
    for (int i = 0; i < 5; i++) {
        map.Insert(keys[i], keys[i] * 10);
        set.Insert(keys[i]);
    }

    TEST_CHECK(map.Size() == 5);
    TEST_CHECK(set.Size() == 5);
    TEST_CHECK(map.Capacity() == cap);
    TEST_CHECK(set.Capacity() == cap);
    TEST_CHECK(map.MainPositionSize() == 1);
    TEST_CHECK(set.MainPositionSize() == 1);
    TEST_CHECK(chain_status_total(map.ChainStatus()) == 5);
    TEST_CHECK(map.ChainStatus()[5] == 1);
    TEST_CHECK(set.ChainStatus()[5] == 1);

    for (int i = 0; i < 5; i++) {
        int value = 0;
        TEST_CHECK(map.Find(keys[i], value));
        TEST_CHECK(value == keys[i] * 10);
        TEST_CHECK(set.Contains(keys[i]));
        // A key that collides but was never inserted must not be found.
        TEST_CHECK(!map.Find(keys[i] + 1, value));
        TEST_CHECK(!set.Contains(keys[i] + 1));
    }

    // Delete a middle node of the chain (insertion places later nodes after the
    // head, so 6 is neither the original head 2 nor the last appended key).
    TEST_CHECK(map.Erase(6));
    TEST_CHECK(set.Erase(6));
    TEST_CHECK(map.Size() == 4);
    TEST_CHECK(set.Size() == 4);
    TEST_CHECK(!map.Erase(6));
    int value = 0;
    TEST_CHECK(!map.Find(6, value));
    TEST_CHECK(!set.Contains(6));
    for (int key : {2, 4, 8, 10}) {
        TEST_CHECK(map.Find(key, value) && value == key * 10);
        TEST_CHECK(set.Contains(key));
    }
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {2, 4, 8, 10}));
    TEST_CHECK(chain_status_total(map.ChainStatus()) == 4);

    // Re-insert the deleted key with a new value.
    map.Insert(6, 66);
    set.Insert(6);
    TEST_CHECK(map.Size() == 5);
    TEST_CHECK(set.Size() == 5);
    TEST_CHECK(map.Capacity() == cap);
    TEST_CHECK(set.Capacity() == cap);
    TEST_CHECK(map.Find(6, value) && value == 66);
    TEST_CHECK(set.Contains(6));
    TEST_CHECK(map.ChainStatus()[5] == 1);

    // Delete the original chain head (2), then a later node, checking
    // survivors after each erase. Deleting the head covers the main-position
    // move-next-into-slot path.
    TEST_CHECK(set.MainPositionSize() == 1);
    int to_delete[] = {2, 10, 4};
    std::vector<int> live = {2, 4, 6, 8, 10};
    for (int del : to_delete) {
        TEST_CHECK(map.Erase(del));
        TEST_CHECK(set.Erase(del));
        live.erase(std::remove(live.begin(), live.end(), del), live.end());
        TEST_CHECK(!map.Find(del, value));
        TEST_CHECK(!set.Contains(del));
        TEST_CHECK(map.Size() == (int)live.size());
        TEST_CHECK(expect_int_keys(collect_set_keys(set), live));
        for (int key : live) {
            int expected = (key == 6) ? 66 : key * 10;
            TEST_CHECK(map.Find(key, value) && value == expected);
            TEST_CHECK(set.Contains(key));
        }
        TEST_CHECK(chain_status_total(set.ChainStatus()) == (int)live.size());
        if (!live.empty()) {
            TEST_CHECK(set.MainPositionSize() == 1);
        }
    }

    TEST_CHECK(expect_int_keys(collect_set_keys(set), {6, 8}));
    // Re-insert a previously deleted head and tail.
    map.Insert(2, 20);
    set.Insert(2);
    map.Insert(10, 100);
    set.Insert(10);
    TEST_CHECK(map.Size() == 4);
    TEST_CHECK(set.Capacity() == cap);
    TEST_CHECK(map.Find(2, value) && value == 20);
    TEST_CHECK(map.Find(6, value) && value == 66);
    TEST_CHECK(map.Find(8, value) && value == 80);
    TEST_CHECK(map.Find(10, value) && value == 100);
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {2, 6, 8, 10}));
    return true;
}

bool test_displaced_node_and_main_position_takeover() {
    // Capacity 5, IdentityHash: key 5 lives at slot 0, key 10 collides and is
    // stored off its main position, then key 1 claims slot 1 and must displace 10.
    const int cap = 5;
    CoalescedHashMap<int, int, IdentityHash> map(cap);
    CoalescedHashSet<int, IdentityHash> set(cap);

    map.Insert(5, 50);
    set.Insert(5);
    map.Insert(10, 100);
    set.Insert(10);
    TEST_CHECK(map.Size() == 2);
    TEST_CHECK(set.MainPositionSize() == 1);
    TEST_CHECK(set.ChainStatus()[2] == 1);

    map.Insert(1, 10);
    set.Insert(1);
    TEST_CHECK(map.Size() == 3);
    TEST_CHECK(set.Size() == 3);
    TEST_CHECK(map.Capacity() == cap);

    int value = 0;
    TEST_CHECK(map.Find(5, value) && value == 50);
    TEST_CHECK(map.Find(10, value) && value == 100);
    TEST_CHECK(map.Find(1, value) && value == 10);
    TEST_CHECK(set.Contains(5) && set.Contains(10) && set.Contains(1));
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {1, 5, 10}));

    // 5 and 1 occupy their own main positions; 10 remains chained under 5.
    TEST_CHECK(set.MainPositionSize() == 2);
    TEST_CHECK(map.MainPositionSize() == 2);
    TEST_CHECK(chain_status_total(set.ChainStatus()) == 3);
    TEST_CHECK(set.ChainStatus()[1] == 1);
    TEST_CHECK(set.ChainStatus()[2] == 1);

    // Key 6 should chain off 1 (same main position as 1), without disturbing 5/10.
    map.Insert(6, 60);
    set.Insert(6);
    TEST_CHECK(map.Find(6, value) && value == 60);
    TEST_CHECK(map.Find(1, value) && value == 10);
    TEST_CHECK(map.Find(5, value) && value == 50);
    TEST_CHECK(map.Find(10, value) && value == 100);
    TEST_CHECK(set.Size() == 4);
    TEST_CHECK(set.MainPositionSize() == 2);

    // Delete the displaced key 10, then re-insert it.
    TEST_CHECK(map.Erase(10));
    TEST_CHECK(set.Erase(10));
    TEST_CHECK(!map.Find(10, value));
    TEST_CHECK(!set.Contains(10));
    TEST_CHECK(map.Find(5, value) && value == 50);
    TEST_CHECK(map.Find(1, value) && value == 10);
    TEST_CHECK(map.Find(6, value) && value == 60);
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {1, 5, 6}));

    map.Insert(10, 101);
    set.Insert(10);
    TEST_CHECK(map.Find(10, value) && value == 101);
    TEST_CHECK(map.Size() == 4);
    TEST_CHECK(map.Capacity() == cap);

    // Delete chain head 5; 10 must remain findable, 1 and 6 untouched.
    TEST_CHECK(map.Erase(5));
    TEST_CHECK(set.Erase(5));
    TEST_CHECK(!map.Find(5, value));
    TEST_CHECK(map.Find(10, value) && value == 101);
    TEST_CHECK(map.Find(1, value) && value == 10);
    TEST_CHECK(map.Find(6, value) && value == 60);
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {1, 6, 10}));
    TEST_CHECK(chain_status_total(set.ChainStatus()) == 3);

    map.Insert(5, 55);
    set.Insert(5);
    TEST_CHECK(map.Find(5, value) && value == 55);
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {1, 5, 6, 10}));
    return true;
}

bool test_rehash_preserves_key_values() {
    CoalescedHashMap<int, int> map(1);
    CoalescedHashSet<int> set(1);
    const int n = 80;
    for (int i = 1; i <= n; i++) {
        map.Insert(i, i * 3 + 1);
        set.Insert(i);
    }

    TEST_CHECK(map.Size() == n);
    TEST_CHECK(set.Size() == n);
    TEST_CHECK(map.Capacity() > 1);
    TEST_CHECK(set.Capacity() == map.Capacity());
    // From capacity 1, growth is next prime >= cap*2+1: 5, 11, 23, 53, 113, ...
    TEST_CHECK(map.Capacity() == 113);
    TEST_CHECK(chain_status_total(map.ChainStatus()) == n);
    TEST_CHECK(chain_status_total(set.ChainStatus()) == n);
    TEST_CHECK(collect_set_keys(set).size() == (size_t)n);

    for (int i = 1; i <= n; i++) {
        int value = 0;
        TEST_CHECK(map.Find(i, value));
        TEST_CHECK(value == i * 3 + 1);
        TEST_CHECK(set.Contains(i));
        TEST_CHECK(!map.Find(i + n, value));
        TEST_CHECK(!set.Contains(i + n));
    }

    std::map<int, int> entries = collect_map_entries(map);
    TEST_CHECK((int)entries.size() == n);
    for (int i = 1; i <= n; i++) {
        TEST_CHECK(entries[i] == i * 3 + 1);
    }

    // Crossing another rehash after already holding a full table.
    for (int i = n + 1; i <= 114; i++) {
        map.Insert(i, i * 3 + 1);
        set.Insert(i);
    }
    TEST_CHECK(map.Size() == 114);
    // Full at 113, next capacity is FindNextCapacity(113 * 2 + 1) ==
    // FindNextCapacity(227) == 251 (167 is skipped by this growth sequence).
    TEST_CHECK(map.Capacity() == 251);
    for (int i = 1; i <= 114; i++) {
        int value = 0;
        TEST_CHECK(map.Find(i, value) && value == i * 3 + 1);
        TEST_CHECK(set.Contains(i));
    }
    TEST_CHECK(chain_status_total(map.ChainStatus()) == 114);
    return true;
}

bool test_capacity_reused_after_erase() {
    CoalescedHashMap<int, int> map(5);
    for (int i = 1; i <= 5; i++) {
        map.Insert(i, i);
    }
    TEST_CHECK(map.Size() == 5);
    TEST_CHECK(map.Capacity() == 5);

    TEST_CHECK(map.Erase(2));
    TEST_CHECK(map.Erase(4));
    TEST_CHECK(map.Size() == 3);

    map.Insert(6, 6);
    map.Insert(7, 7);
    TEST_CHECK(map.Size() == 5);
    TEST_CHECK(map.Capacity() == 5);

    int value = 0;
    for (int key : {1, 3, 5, 6, 7}) {
        TEST_CHECK(map.Find(key, value) && value == key);
    }
    TEST_CHECK(!map.Find(2, value));
    TEST_CHECK(!map.Find(4, value));

    // One more insert must grow: 5*2+1 == 11.
    map.Insert(8, 8);
    TEST_CHECK(map.Size() == 6);
    TEST_CHECK(map.Capacity() == 11);
    TEST_CHECK(map.Find(8, value) && value == 8);
    TEST_CHECK(map.Find(1, value) && value == 1);
    return true;
}

bool test_erase_all_then_reinsert() {
    CoalescedHashMap<std::string, int> map(11);
    CoalescedHashSet<std::string> set(11);
    for (int i = 1; i <= 8; i++) {
        map.Insert(std::to_string(i), i);
        set.Insert(std::to_string(i));
    }
    const int cap = map.Capacity();
    for (int i = 1; i <= 8; i++) {
        TEST_CHECK(map.Erase(std::to_string(i)));
        TEST_CHECK(set.Erase(std::to_string(i)));
    }
    TEST_CHECK(map.Size() == 0);
    TEST_CHECK(set.Size() == 0);
    TEST_CHECK(!(map.Begin() != map.End()));
    TEST_CHECK(map.Capacity() == cap);

    for (int i = 1; i <= 8; i++) {
        map.Insert(std::to_string(i), i + 100);
        set.Insert(std::to_string(i));
    }
    TEST_CHECK(map.Size() == 8);
    TEST_CHECK(map.Capacity() == cap);
    for (int i = 1; i <= 8; i++) {
        int value = 0;
        TEST_CHECK(map.Find(std::to_string(i), value) && value == i + 100);
        TEST_CHECK(set.Contains(std::to_string(i)));
    }
    return true;
}

bool test_iterators_and_find_and_execute() {
    CoalescedHashSet<int> set;
    for (int i = 1; i <= 15; i++) {
        set.Insert(i);
    }
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}));

    int seen = 0;
    TEST_CHECK(set.FindAndExecute(9, [&](const int& key) {
        seen = key;
    }));
    TEST_CHECK(seen == 9);
    seen = 0;
    TEST_CHECK(!set.FindAndExecute(16, [&](const int& key) {
        seen = key;
    }));
    TEST_CHECK(seen == 0);

    int out = 0;
    TEST_CHECK(set.Find(12, out) && out == 12);

    TEST_CHECK(set.Erase(1));
    TEST_CHECK(set.Erase(15));
    TEST_CHECK(set.Erase(8));
    TEST_CHECK(expect_int_keys(collect_set_keys(set), {2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14}));
    return true;
}

bool test_mirror_unordered_map_and_set() {
    // Fixed-seed mixed operations compared against the STL containers.
    const unsigned seed = 20261110u;
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> key_dist(-200, 200);
    std::uniform_int_distribution<int> val_dist(-10000, 10000);
    std::uniform_int_distribution<int> op_dist(0, 99);

    CoalescedHashMap<int, int> map(1);
    CoalescedHashSet<int> set;
    std::unordered_map<int, int> shadow_map;
    std::unordered_set<int> shadow_set;

    auto still_in_sync = [&]() -> bool {
        if (map.Size() != (int)shadow_map.size()) {
            std::cout << "map size mismatch: " << map.Size() << " vs " << shadow_map.size() << std::endl;
            return false;
        }
        if (set.Size() != (int)shadow_set.size()) {
            std::cout << "set size mismatch: " << set.Size() << " vs " << shadow_set.size() << std::endl;
            return false;
        }
        if (chain_status_total(map.ChainStatus()) != map.Size()) {
            std::cout << "map chain status total mismatch" << std::endl;
            return false;
        }
        if (chain_status_total(set.ChainStatus()) != set.Size()) {
            std::cout << "set chain status total mismatch" << std::endl;
            return false;
        }
        for (auto& kv : shadow_map) {
            int value = 0;
            if (!map.Find(kv.first, value) || value != kv.second) {
                std::cout << "map missing or wrong value for key " << kv.first << std::endl;
                return false;
            }
        }
        std::map<int, int> entries = collect_map_entries(map);
        if (entries.size() != shadow_map.size()) {
            std::cout << "map iterator count mismatch" << std::endl;
            return false;
        }
        for (auto& kv : entries) {
            auto it = shadow_map.find(kv.first);
            if (it == shadow_map.end() || it->second != kv.second) {
                std::cout << "map iterator extra or wrong key " << kv.first << std::endl;
                return false;
            }
        }
        for (int key : shadow_set) {
            if (!set.Contains(key)) {
                std::cout << "set missing key " << key << std::endl;
                return false;
            }
        }
        std::vector<int> set_keys = collect_set_keys(set);
        if (set_keys.size() != shadow_set.size()) {
            std::cout << "set iterator count mismatch" << std::endl;
            return false;
        }
        for (int key : set_keys) {
            if (shadow_set.count(key) == 0) {
                std::cout << "set iterator extra key " << key << std::endl;
                return false;
            }
        }
        return true;
    };

    for (int step = 0; step < 4000; step++) {
        int key = key_dist(rng);
        int op = op_dist(rng);
        if (op < 55) {
            int value = val_dist(rng);
            map.Insert(key, value);
            shadow_map[key] = value;
            set.Insert(key);
            shadow_set.insert(key);
        } else if (op < 80) {
            bool erased_map = map.Erase(key);
            bool erased_shadow = shadow_map.erase(key) > 0;
            if (erased_map != erased_shadow) {
                std::cout << "map erase mismatch at step " << step << " key " << key << std::endl;
                return false;
            }
            bool erased_set = set.Erase(key);
            bool erased_shadow_set = shadow_set.erase(key) > 0;
            if (erased_set != erased_shadow_set) {
                std::cout << "set erase mismatch at step " << step << " key " << key << std::endl;
                return false;
            }
        } else {
            int value = 0;
            bool found = map.Find(key, value);
            auto it = shadow_map.find(key);
            if (found != (it != shadow_map.end())) {
                std::cout << "map find presence mismatch at step " << step << " key " << key << std::endl;
                return false;
            }
            if (found && value != it->second) {
                std::cout << "map find value mismatch at step " << step << " key " << key << std::endl;
                return false;
            }
            if (set.Contains(key) != (shadow_set.count(key) > 0)) {
                std::cout << "set contains mismatch at step " << step << " key " << key << std::endl;
                return false;
            }
        }
    }

    TEST_CHECK(still_in_sync());

    // Delete every remaining key, then re-insert a dense range to force rehash
    // and confirm the table still matches the shadow containers.
    std::vector<int> remaining(shadow_set.begin(), shadow_set.end());
    for (int key : remaining) {
        TEST_CHECK(map.Erase(key) == true);
        TEST_CHECK(set.Erase(key) == true);
        shadow_map.erase(key);
        shadow_set.erase(key);
    }
    TEST_CHECK(map.Size() == 0);
    TEST_CHECK(set.Size() == 0);
    TEST_CHECK(still_in_sync());

    for (int key = -120; key <= 120; key++) {
        map.Insert(key, key * 7);
        shadow_map[key] = key * 7;
        set.Insert(key);
        shadow_set.insert(key);
    }
    TEST_CHECK(still_in_sync());
    TEST_CHECK(map.Size() == 241);
    TEST_CHECK(map.Capacity() >= 241);
    return true;
}

bool test_string_collision_style_ops() {
    CoalescedHashMap<std::string, int> map(5);
    CoalescedHashSet<std::string> set(5);
    const char* keys[] = {"a", "b", "c", "d", "e", "f", "g"};
    for (int i = 0; i < 7; i++) {
        map.Insert(keys[i], i + 1);
        set.Insert(keys[i]);
    }
    TEST_CHECK(map.Size() == 7);
    TEST_CHECK(set.Size() == 7);
    TEST_CHECK(map.Capacity() == 11);

    int value = 0;
    for (int i = 0; i < 7; i++) {
        TEST_CHECK(map.Find(keys[i], value) && value == i + 1);
        TEST_CHECK(set.Contains(keys[i]));
    }

    TEST_CHECK(map.Erase("c"));
    TEST_CHECK(set.Erase("c"));
    TEST_CHECK(map.Erase("a"));
    TEST_CHECK(set.Erase("a"));
    TEST_CHECK(!map.Find("c", value));
    TEST_CHECK(!set.Contains("a"));
    map.Insert("c", 30);
    set.Insert("c");
    map.Insert("a", 10);
    set.Insert("a");
    TEST_CHECK(map.Find("c", value) && value == 30);
    TEST_CHECK(map.Find("a", value) && value == 10);
    TEST_CHECK(set.Contains("a") && set.Contains("c"));
    TEST_CHECK(map.Size() == 7);

    std::vector<std::string> got;
    for (auto it = set.Begin(); it != set.End(); ++it) {
        got.push_back(it.GetKey());
    }
    std::sort(got.begin(), got.end());
    std::vector<std::string> expected = {"a", "b", "c", "d", "e", "f", "g"};
    TEST_CHECK(got == expected);
    return true;
}

bool test_default_constructed_keys() {
    CoalescedHashMap<int, int> imap;
    CoalescedHashSet<int> iset;

    TEST_CHECK(imap.Insert(0, 100));
    TEST_CHECK(iset.Insert(0));
    TEST_CHECK(imap.Size() == 1);
    TEST_CHECK(iset.Size() == 1);
    int value = 0;
    TEST_CHECK(imap.Find(0, value) && value == 100);
    TEST_CHECK(imap.Contains(0));
    TEST_CHECK(iset.Contains(0));
    int found = -1;
    TEST_CHECK(iset.Find(0, found) && found == 0);
    TEST_CHECK(!imap.Find(1, value));
    TEST_CHECK(!iset.Contains(1));
    TEST_CHECK(expect_int_keys(collect_set_keys(iset), {0}));

    TEST_CHECK(imap.Insert(0, 200));
    TEST_CHECK(iset.Insert(0));
    TEST_CHECK(imap.Size() == 1);
    TEST_CHECK(iset.Size() == 1);
    TEST_CHECK(imap.Find(0, value) && value == 200);

    TEST_CHECK(imap.Insert(2, 2));
    TEST_CHECK(iset.Insert(2));
    TEST_CHECK(imap.Size() == 2);
    TEST_CHECK(expect_int_keys(collect_set_keys(iset), {0, 2}));

    TEST_CHECK(imap.Erase(0));
    TEST_CHECK(iset.Erase(0));
    TEST_CHECK(imap.Size() == 1);
    TEST_CHECK(!imap.Find(0, value));
    TEST_CHECK(!iset.Contains(0));
    TEST_CHECK(imap.Find(2, value) && value == 2);
    TEST_CHECK(!imap.Erase(0));
    TEST_CHECK(!iset.Erase(0));
    TEST_CHECK(imap.Size() == 1);
    TEST_CHECK(iset.Size() == 1);

    TEST_CHECK(imap.Insert(0, 300));
    TEST_CHECK(iset.Insert(0));
    TEST_CHECK(imap.Find(0, value) && value == 300);
    TEST_CHECK(iset.Contains(0));
    TEST_CHECK(imap.Size() == 2);
    TEST_CHECK(expect_int_keys(collect_set_keys(iset), {0, 2}));

    // Grow past capacity 1 while holding 0, and walk iterators after rehash.
    CoalescedHashMap<int, int> grow(1);
    CoalescedHashSet<int> grow_set(1);
    TEST_CHECK(grow.Insert(0, 1));
    TEST_CHECK(grow_set.Insert(0));
    TEST_CHECK(grow.Insert(3, 3));
    TEST_CHECK(grow_set.Insert(3));
    TEST_CHECK(grow.Capacity() == 5);
    TEST_CHECK(grow.Size() == 2);
    TEST_CHECK(grow.Find(0, value) && value == 1);
    TEST_CHECK(grow.Find(3, value) && value == 3);
    TEST_CHECK(expect_int_keys(collect_set_keys(grow_set), {0, 3}));
    TEST_CHECK(collect_map_entries(grow)[0] == 1);

    CoalescedHashMap<std::string, int> smap;
    CoalescedHashSet<std::string> sset;
    TEST_CHECK(smap.Insert("", 7));
    TEST_CHECK(sset.Insert(""));
    TEST_CHECK(smap.Size() == 1);
    TEST_CHECK(sset.Size() == 1);
    TEST_CHECK(smap.Find("", value) && value == 7);
    TEST_CHECK(smap.Contains(""));
    TEST_CHECK(sset.Contains(""));
    TEST_CHECK(!smap.Contains("x"));
    TEST_CHECK(smap.Insert("", 8));
    TEST_CHECK(smap.Find("", value) && value == 8);
    TEST_CHECK(smap.Size() == 1);
    TEST_CHECK(smap.Insert("x", 9));
    TEST_CHECK(sset.Insert("x"));
    TEST_CHECK(smap.Erase(""));
    TEST_CHECK(sset.Erase(""));
    TEST_CHECK(!smap.Find("", value));
    TEST_CHECK(!sset.Contains(""));
    TEST_CHECK(!smap.Erase(""));
    TEST_CHECK(smap.Find("x", value) && value == 9);
    TEST_CHECK(smap.Insert("", 10));
    TEST_CHECK(sset.Insert(""));
    TEST_CHECK(smap.Find("", value) && value == 10);
    TEST_CHECK(smap.Size() == 2);

    std::vector<std::string> got;
    for (const auto& key : sset) {
        got.push_back(key);
    }
    std::sort(got.begin(), got.end());
    std::vector<std::string> expected = {"", "x"};
    TEST_CHECK(got == expected);
    return true;
}

bool test_copy_and_move() {
    CoalescedHashSet<int> set;
    set.Insert(0);
    set.Insert(4);
    set.Insert(9);

    CoalescedHashSet<int> copied(set);
    TEST_CHECK(copied.Size() == 3);
    TEST_CHECK(expect_int_keys(collect_set_keys(copied), {0, 4, 9}));
    TEST_CHECK(copied.Capacity() == set.Capacity());
    TEST_CHECK(copied.Insert(11));
    TEST_CHECK(copied.Contains(11));
    TEST_CHECK(!set.Contains(11));
    TEST_CHECK(set.Size() == 3);
    TEST_CHECK(copied.Size() == 4);
    TEST_CHECK(set.Erase(4));
    TEST_CHECK(!set.Contains(4));
    TEST_CHECK(copied.Contains(4));

    CoalescedHashSet<int> assigned;
    assigned.Insert(99);
    assigned = set;
    TEST_CHECK(expect_int_keys(collect_set_keys(assigned), {0, 9}));
    assigned = assigned;
    TEST_CHECK(expect_int_keys(collect_set_keys(assigned), {0, 9}));
    assigned.Insert(21);
    TEST_CHECK(!set.Contains(21));

    CoalescedHashSet<int> moved(std::move(set));
    TEST_CHECK(expect_int_keys(collect_set_keys(moved), {0, 9}));
    TEST_CHECK(set.Size() == 0);
    TEST_CHECK(set.Capacity() == 0);
    TEST_CHECK(!set.Contains(0));
    TEST_CHECK(!set.Erase(0));
    TEST_CHECK(set.Insert(5));
    TEST_CHECK(set.Contains(5));
    TEST_CHECK(set.Size() == 1);
    TEST_CHECK(!moved.Contains(5));
    {
        CoalescedHashSet<int> doomed(std::move(set));
        TEST_CHECK(doomed.Contains(5));
    }

    CoalescedHashSet<int> move_assigned;
    move_assigned.Insert(33);
    move_assigned = std::move(moved);
    TEST_CHECK(expect_int_keys(collect_set_keys(move_assigned), {0, 9}));
    TEST_CHECK(moved.Size() == 0);
    TEST_CHECK(moved.Insert(8));
    TEST_CHECK(moved.Contains(8));
    TEST_CHECK(!move_assigned.Contains(8));
    move_assign_maybe_self(move_assigned, move_assigned);
    TEST_CHECK(move_assigned.Contains(0) && move_assigned.Contains(9));

    CoalescedHashMap<int, int> map;
    map.Insert(0, 10);
    map.Insert(1, 11);
    CoalescedHashMap<int, int> map_copied(map);
    int value = 0;
    TEST_CHECK(map_copied.Size() == 2);
    TEST_CHECK(map_copied.Find(0, value) && value == 10);
    TEST_CHECK(map_copied.Insert(2, 12));
    TEST_CHECK(!map.Contains(2));
    TEST_CHECK(map.Erase(1));
    TEST_CHECK(map_copied.Find(1, value) && value == 11);

    CoalescedHashMap<int, int> map_assigned;
    map_assigned = map;
    map_assigned = map_assigned;
    TEST_CHECK(map_assigned.Size() == 1);
    TEST_CHECK(map_assigned.Find(0, value) && value == 10);

    CoalescedHashMap<int, int> map_moved(std::move(map));
    TEST_CHECK(map_moved.Find(0, value) && value == 10);
    TEST_CHECK(map.Size() == 0);
    TEST_CHECK(map.Insert(7, 70));
    TEST_CHECK(map.Find(7, value) && value == 70);
    TEST_CHECK(!map_moved.Contains(7));
    CoalescedHashMap<int, int> map_move_assigned;
    map_move_assigned = std::move(map_moved);
    TEST_CHECK(map_move_assigned.Find(0, value) && value == 10);
    TEST_CHECK(map_moved.Size() == 0);
    move_assign_maybe_self(map_move_assigned, map_move_assigned);
    TEST_CHECK(map_move_assigned.Contains(0));
    return true;
}

bool test_capacity_zero_and_negative() {
    CoalescedHashSet<int> set0(0);
    CoalescedHashMap<int, int> map0(0);
    TEST_CHECK(set0.Capacity() == 1);
    TEST_CHECK(map0.Capacity() == 1);
    TEST_CHECK(set0.Size() == 0);
    TEST_CHECK(map0.Size() == 0);
    TEST_CHECK(set0.Insert(0));
    TEST_CHECK(map0.Insert(0, 1));
    TEST_CHECK(set0.Contains(0));
    int value = 0;
    TEST_CHECK(map0.Find(0, value) && value == 1);

    CoalescedHashSet<int> setn(-8);
    CoalescedHashMap<int, int> mapn(-3);
    TEST_CHECK(setn.Capacity() == 1);
    TEST_CHECK(mapn.Capacity() == 1);
    TEST_CHECK(setn.Insert(4));
    TEST_CHECK(mapn.Insert(4, 40));
    TEST_CHECK(setn.Contains(4));
    TEST_CHECK(mapn.Find(4, value) && value == 40);
    TEST_CHECK(setn.Insert(5));
    TEST_CHECK(setn.Capacity() == 5);
    TEST_CHECK(setn.Contains(4) && setn.Contains(5));
    return true;
}

bool test_rehash_failure() {
    CoalescedHashSet<int> set(2);
    set.SetMaxCapacityForTest(2);
    TEST_CHECK(set.Insert(1));
    TEST_CHECK(set.Insert(2));
    TEST_CHECK(set.Size() == 2);
    TEST_CHECK(set.Capacity() == 2);
    TEST_CHECK(!set.Insert(3));
    TEST_CHECK(set.Size() == 2);
    TEST_CHECK(set.Capacity() == 2);
    TEST_CHECK(set.Contains(1) && set.Contains(2));
    TEST_CHECK(!set.Contains(3));
    TEST_CHECK(set.Insert(1));
    TEST_CHECK(set.Size() == 2);

    CoalescedHashMap<int, int> map(2);
    map.SetMaxCapacityForTest(2);
    TEST_CHECK(map.Insert(1, 10));
    TEST_CHECK(map.Insert(2, 20));
    TEST_CHECK(!map.Insert(3, 30));
    int value = 0;
    TEST_CHECK(map.Size() == 2);
    TEST_CHECK(map.Capacity() == 2);
    TEST_CHECK(map.Find(1, value) && value == 10);
    TEST_CHECK(map.Find(2, value) && value == 20);
    TEST_CHECK(!map.Find(3, value));

    set.SetMaxCapacityForTest(0);
    TEST_CHECK(set.Erase(2));
    TEST_CHECK(set.Insert(3));
    TEST_CHECK(set.Insert(4));
    TEST_CHECK(set.Capacity() == 5);
    TEST_CHECK(set.Contains(1) && set.Contains(3) && set.Contains(4));
    return true;
}

bool test_size_is_maintained() {
    CoalescedHashSet<int> set(1);
    CoalescedHashMap<int, int> map(1);
    TEST_CHECK(set.Size() == 0);
    TEST_CHECK(map.Size() == 0);
    TEST_CHECK(set.Insert(0));
    TEST_CHECK(map.Insert(0, 1));
    TEST_CHECK(set.Size() == 1);
    TEST_CHECK(map.Size() == 1);
    TEST_CHECK(set.Insert(0));
    TEST_CHECK(map.Insert(0, 2));
    TEST_CHECK(set.Size() == 1);
    TEST_CHECK(map.Size() == 1);
    for (int i = 1; i <= 20; i++) {
        TEST_CHECK(set.Insert(i));
        TEST_CHECK(map.Insert(i, i));
        TEST_CHECK(set.Size() == i + 1);
        TEST_CHECK(map.Size() == i + 1);
    }
    TEST_CHECK(set.Capacity() > 1);
    TEST_CHECK((int)collect_set_keys(set).size() == set.Size());
    TEST_CHECK((int)collect_map_entries(map).size() == map.Size());

    TEST_CHECK(set.Erase(0));
    TEST_CHECK(map.Erase(0));
    TEST_CHECK(set.Size() == 20);
    TEST_CHECK(map.Size() == 20);
    TEST_CHECK(!set.Erase(0));
    TEST_CHECK(set.Size() == 20);

    CoalescedHashSet<int> copied(set);
    TEST_CHECK(copied.Size() == set.Size());
    CoalescedHashSet<int> moved(std::move(copied));
    TEST_CHECK(moved.Size() == 20);
    TEST_CHECK(copied.Size() == 0);
    TEST_CHECK(moved.Erase(1));
    TEST_CHECK(moved.Size() == 19);
    TEST_CHECK(set.Size() == 20);
    set = moved;
    TEST_CHECK(set.Size() == 19);
    set = std::move(moved);
    TEST_CHECK(set.Size() == 19);
    TEST_CHECK(moved.Size() == 0);
    return true;
}

bool test_const_and_standard_iterators() {
    CoalescedHashSet<int> set;
    CoalescedHashMap<int, int> map;
    for (int i = 0; i < 8; i++) {
        set.Insert(i);
        map.Insert(i, i * 10);
    }

    const CoalescedHashSet<int>& cset = set;
    const CoalescedHashMap<int, int>& cmap = map;
    TEST_CHECK(cset.Size() == 8);
    TEST_CHECK(cmap.Size() == 8);
    TEST_CHECK(cset.Capacity() == set.Capacity());
    TEST_CHECK(cset.Contains(0));
    TEST_CHECK(cmap.Contains(0));
    int value = 0;
    TEST_CHECK(cset.Find(3, value) && value == 3);
    TEST_CHECK(cmap.Find(3, value) && value == 30);
    TEST_CHECK(!cset.Contains(99));
    TEST_CHECK(!cmap.Contains(99));
    TEST_CHECK(cset.MainPositionSize() > 0);
    TEST_CHECK(chain_status_total(cmap.ChainStatus()) == 8);

    int seen = 0;
    TEST_CHECK(cset.FindAndExecute(4, [&](const int& key) {
        seen = key;
    }));
    TEST_CHECK(seen == 4);

    std::vector<int> from_lower;
    for (auto it = set.begin(); it != set.end(); ++it) {
        from_lower.push_back(*it);
    }
    TEST_CHECK(expect_int_keys(from_lower, {0, 1, 2, 3, 4, 5, 6, 7}));

    std::vector<int> from_const;
    for (auto it = cset.begin(); it != cset.end(); it++) {
        from_const.push_back(*it);
    }
    TEST_CHECK(expect_int_keys(from_const, {0, 1, 2, 3, 4, 5, 6, 7}));
    TEST_CHECK(cset.Begin() == cset.begin());
    TEST_CHECK(cset.End() == cset.cend());
    TEST_CHECK(set.begin() != set.end());

    int range_sum = 0;
    for (const auto& key : set) {
        range_sum += key;
    }
    TEST_CHECK(range_sum == 28);

    std::map<int, int> entries;
    for (auto it = cmap.begin(); it != cmap.end(); ++it) {
        TEST_CHECK(it->value == it.GetValue());
        entries[it->key] = it->value;
    }
    TEST_CHECK((int)entries.size() == 8);
    TEST_CHECK(entries[0] == 0);
    TEST_CHECK(entries[7] == 70);

    int map_sum = 0;
    for (auto entry : map) {
        map_sum += entry.key + entry.value;
    }
    TEST_CHECK(map_sum == 28 + 280);
    return true;
}

int run_test(const char* name, bool (*fn)()) {
    std::cout << "[RUN]  " << name << std::endl;
    if (fn()) {
        std::cout << "[PASS] " << name << std::endl;
        g_passed++;
        return 0;
    }
    std::cout << "[FAIL] " << name << std::endl;
    g_failed++;
    return -1;
}

}  // namespace

int correctness_tests() {
    g_passed = 0;
    g_failed = 0;
    std::cout << "--- Deterministic correctness tests ---" << std::endl;
    run_test("empty_container", test_empty_container);
    run_test("min_capacity_and_first_rehash", test_min_capacity_and_first_rehash);
    run_test("duplicate_keys_overwrite", test_duplicate_keys_overwrite);
    run_test("erase_missing_and_double_erase", test_erase_missing_and_double_erase);
    run_test("zero_value_allowed", test_zero_value_allowed);
    run_test("hash_collisions_chain_delete_and_reinsert", test_hash_collisions_chain_delete_and_reinsert);
    run_test("displaced_node_and_main_position_takeover", test_displaced_node_and_main_position_takeover);
    run_test("rehash_preserves_key_values", test_rehash_preserves_key_values);
    run_test("capacity_reused_after_erase", test_capacity_reused_after_erase);
    run_test("erase_all_then_reinsert", test_erase_all_then_reinsert);
    run_test("iterators_and_find_and_execute", test_iterators_and_find_and_execute);
    run_test("mirror_unordered_map_and_set", test_mirror_unordered_map_and_set);
    run_test("string_collision_style_ops", test_string_collision_style_ops);
    run_test("default_constructed_keys", test_default_constructed_keys);
    run_test("copy_and_move", test_copy_and_move);
    run_test("capacity_zero_and_negative", test_capacity_zero_and_negative);
    run_test("rehash_failure", test_rehash_failure);
    run_test("size_is_maintained", test_size_is_maintained);
    run_test("const_and_standard_iterators", test_const_and_standard_iterators);
    std::cout << "Deterministic tests: " << g_passed << " passed, " << g_failed
              << " failed" << std::endl;
    return g_failed == 0 ? 0 : -1;
}

int main(int argc, char** argv) {
    bool correctness_only = false;
    bool benchmark_only = false;
    int benchmark_n = 10000000;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--correctness-only") {
            correctness_only = true;
        } else if (arg == "--benchmark-only") {
            benchmark_only = true;
        } else if (arg.rfind("--benchmark-n=", 0) == 0) {
            benchmark_n = std::atoi(arg.c_str() + 14);
        }
    }

    if (benchmark_only) {
        return run_shared_benchmarks(benchmark_n) == 0 ? 0 : 1;
    }

    if (correctness_tests() != 0) {
        std::cout << "Deterministic correctness tests failed!" << std::endl;
        return 1;
    }
    std::cout << "Deterministic correctness tests passed!" << std::endl << std::endl;
    if (correctness_only) {
        return 0;
    }

    if (test() != 0) {
        std::cout << "Random correctness test failed!" << std::endl;
        return 1;
    }
    std::cout << "Random correctness test passed!" << std::endl << std::endl;
    return 0;
}

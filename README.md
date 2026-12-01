# coalesced_hashmap

C++ [Coalesced hashing](https://en.wikipedia.org/wiki/Coalesced_hashing), inspired by Lua table implementation.
Header only, no dependencies. C++11.

## Usage

```cpp
CoalescedHashMap<std::string, int> map;
map.Insert("key", 1);
map.Insert("", 2);   // default-constructed keys are allowed
int value = 0;
if (map.Find("key", value)) {
    std::cout << "found" << std::endl;
}
for (auto it = map.Begin(); it != map.End(); ++it) {
    std::cout << "key: " << it.GetKey() << " value: " << it.GetValue() << std::endl;
}
for (auto entry : map) {
    std::cout << entry.key << " " << entry.value << std::endl;
}
if (map.Erase("key")) {
    std::cout << "erased" << std::endl;
}
```

`CoalescedHashSet` has the same container operations without values. The older `Begin` / `End` / `GetKey` / `GetValue` names still work, as do lowercase `begin` / `end` and iterator dereference.

## Keys and occupancy

Each slot has its own occupied flag. A default-constructed key (`0`, `""`, and so on) is a normal key: it can be inserted, found, updated, erased, and visited by iterators.

The `IsValid` template parameter is kept so existing instantiations still compile, but it is no longer used to decide whether a slot is occupied.

`Insert` returns `true` if the key was inserted or updated, and `false` only when the table is full and cannot grow.

## Copy and move

Both `CoalescedHashSet` and `CoalescedHashMap` follow the rule of five. Copying is a deep copy: the two tables are independent. Move transfers ownership of the node array. The source is left as an empty, destructible container (`Size() == 0`, `Capacity() == 0`) that can be assigned to or used again (`Insert` will grow it). Self-assignment is safe.

## Capacity

- The default capacity is 1. A requested capacity `<= 0` is clamped to 1 so the table stays usable; it is not undefined behavior.
- Any positive constructor size is kept as requested (it does not have to be prime).
- When the table is full, it grows to the next prime `>= Capacity() * 2 + 1` from a built-in table (up to 1821371039). The growth target is computed in 64-bit arithmetic so `Capacity() * 2 + 1` does not overflow `int`.
- If no larger prime is available, `Insert` returns `false` and the existing contents are left unchanged. There is no unbounded retry.

`SetMaxCapacityForTest(n)` is a test hook that caps further growth so the failure path can be exercised without filling the last prime. Passing `n <= 0` restores the default limit.

## Iterators

`begin` / `end` / `cbegin` / `cend` and `Begin` / `End` are available, including const overloads. Set iterators dereference to `const Key&`. Map iterators dereference to a proxy `{const Key& key, const Value& value}`.

Query methods (`Find`, `Contains`, `FindAndExecute`, `Size`, `Capacity`, `MainPositionSize`, `ChainStatus`, `MemoryUsage`) are const.

Any insert that rehashes or relocates a displaced node, and any erase (especially of a chain head, which may move the next node into that slot), invalidates iterators. Treat every mutating insert or erase as invalidating all iterators for that container.

## Build and test

```bash
mkdir build
cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build .
```

Use `CMAKE_CXX_COMPILER` to choose GCC or Clang. Debug builds keep `assert()`; do not pass `-DNDEBUG` unless you want a Release-style build.

```bash
# Deterministic correctness tests only (CI default)
./coalesced_hashmap_test --correctness-only

# Deterministic tests plus the large random functional test (no long benchmark)
./coalesced_hashmap_test

# Fair benchmark vs std::unordered_map / unordered_set
# Fixed seed, shared keys; insert / hit / miss / erase; optional load samples.
# Default N is 10000000; use a smaller N to check the pipeline.
./coalesced_hashmap_test --benchmark-only
./coalesced_hashmap_test --benchmark-only --benchmark-n=100000
```

AddressSanitizer and UndefinedBehaviorSanitizer:

```bash
cmake -DCMAKE_BUILD_TYPE=Debug -DCOALESCED_HASHMAP_SANITIZE=ON ..
cmake --build .
./coalesced_hashmap_test --correctness-only
```

#pragma once

#include <cassert>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <type_traits>
#include <utility>

namespace coalesced_hashmap {

// Kept for source compatibility. Occupancy is tracked with a per-slot flag, so
// this predicate is no longer consulted by CoalescedHashSet / CoalescedHashMap.
template<typename Key, typename Hash = std::hash<Key>, typename Equal = std::equal_to<Key>>
struct DefaultIsValid {
    bool operator()(const Key& key) const {
        return !Equal()(key, Key());
    }
};

static const int primes[] = {
    2, 5, 7, 11, 17, 23, 37, 53, 79, 113, 167, 251, 373, 557, 839, 1259, 1889,
    2833, 4243, 6361, 9533, 14249, 21373, 32059, 48089, 72131, 108197, 162293,
    243439, 365159, 547739, 821609, 1232413, 1848619, 2772929, 4159393, 6239089,
    9358633, 14037949, 21056923, 31585387, 47378081, 71067121, 106600683,
    159901019, 239851529, 359777293, 539665939, 809498909, 1214247359,
    1821371039
};

inline int DefaultMaxCapacity() {
    return primes[sizeof(primes) / sizeof(primes[0]) - 1];
}

template<typename Key, typename Hash = std::hash<Key>, typename Equal = std::equal_to<Key>, typename IsValid = DefaultIsValid<Key, Hash, Equal>>
class CoalescedHashSet {
public:
    // size <= 0 is clamped to the minimum usable capacity (1).
    CoalescedHashSet(int size = 1) {
        if (size <= 0) {
            size = 1;
        }
        m_nodes = new Node[size];
        m_size = size;
        m_count = 0;
        m_max_capacity = DefaultMaxCapacity();
        InitFreeList();
    }

    CoalescedHashSet(const CoalescedHashSet& other) {
        CopyFrom(other);
    }

    CoalescedHashSet(CoalescedHashSet&& other) noexcept {
        StealFrom(other);
    }

    CoalescedHashSet& operator=(const CoalescedHashSet& other) {
        if (this != &other) {
            CoalescedHashSet tmp(other);
            Swap(tmp);
        }
        return *this;
    }

    CoalescedHashSet& operator=(CoalescedHashSet&& other) noexcept {
        if (this != &other) {
            Destroy();
            StealFrom(other);
        }
        return *this;
    }

    ~CoalescedHashSet() {
        Destroy();
    }

    void Swap(CoalescedHashSet& other) {
        std::swap(m_free, other.m_free);
        std::swap(m_size, other.m_size);
        std::swap(m_count, other.m_count);
        std::swap(m_max_capacity, other.m_max_capacity);
        std::swap(m_nodes, other.m_nodes);
    }

    // Returns true if the key was inserted or updated. Returns false only when
    // the table is full and it cannot grow (past the prime table or a test cap).
    bool Insert(const Key& key) {
        if (m_size <= 0) {
            if (Rehash() != 0) return false;
            if (m_size <= 0) return false;
        }

        int mp = MainPositionOf(key);
        if (Valid(mp)) {
            int cur = mp;
            while (cur != -1) {
                if (Valid(cur) && Equal()(m_nodes[cur].key, key)) {
                    m_nodes[cur].key = key;
                    return true;
                }
                cur = m_nodes[cur].next;
            }

            auto f = GetFreePosition();
            if (f < 0) {
                if (Rehash() != 0) {
                    return false;
                }
                return Insert(key);
            }

            int othern = MainPositionOf(m_nodes[mp].key);
            if (othern != mp) {
                auto pre = m_nodes[mp].pre;
                assert(pre != -1);
                auto next = m_nodes[mp].next;
                m_nodes[pre].next = f;
                if (next != -1) {
                    m_nodes[next].pre = f;
                }
                m_nodes[f] = m_nodes[mp];
                m_nodes[mp].Clear();
            } else {
                auto next = m_nodes[mp].next;
                if (next != -1) {
                    m_nodes[f].next = next;
                    m_nodes[next].pre = f;
                }
                m_nodes[mp].next = f;
                m_nodes[f].pre = mp;
                mp = f;
            }
        } else {
            auto pre = m_nodes[mp].pre;
            auto next = m_nodes[mp].next;
            if (pre != -1) m_nodes[pre].next = next;
            if (next != -1) m_nodes[next].pre = pre;
            if (m_free == mp) m_free = next;
            m_nodes[mp].Clear();
        }
        m_nodes[mp].key = key;
        m_nodes[mp].occupied = true;
        m_count++;
        return true;
    }

    template<typename OtherKey>
    bool Find(OtherKey other_key, Key& key) const {
        return FindAndExecute(other_key, [&](const Key& found) {
            key = found;
        });
    }

    template<typename OtherKey, typename Func>
    bool FindAndExecute(const OtherKey& other_key, Func func) {
        return FindSlot(other_key, [&](Node& node) {
            func(node.key);
        });
    }

    template<typename OtherKey, typename Func>
    bool FindAndExecute(const OtherKey& other_key, Func func) const {
        return FindSlot(other_key, [&](const Node& node) {
            func(node.key);
        });
    }

    template<typename OtherKey>
    bool Contains(const OtherKey& other_key) const {
        return FindSlot(other_key, [](const Node&) {});
    }

    template<typename OtherKey>
    bool Erase(const OtherKey& other_key) {
        if (m_size <= 0) return false;
        int mp = MainPositionOf(other_key);
        if (!Valid(mp)) return false;
        int cur = mp;
        while (cur != -1) {
            if (Valid(cur) && Equal()(m_nodes[cur].key, other_key)) {
                auto clear_pos = cur;
                auto pre = m_nodes[cur].pre;
                auto next = m_nodes[cur].next;
                if (pre != -1) {
                    m_nodes[pre].next = next;
                }
                if (next != -1) {
                    m_nodes[next].pre = pre;
                    if (mp == cur) {
                        auto next_next = m_nodes[next].next;
                        m_nodes[cur] = m_nodes[next];
                        m_nodes[cur].pre = -1;
                        if (next_next != -1) {
                            m_nodes[next_next].pre = cur;
                        }
                        clear_pos = next;
                    }
                }
                m_nodes[clear_pos].Clear();
                m_nodes[clear_pos].next = m_free;
                m_nodes[clear_pos].pre = -1;
                if (m_free != -1) {
                    m_nodes[m_free].pre = clear_pos;
                }
                m_free = clear_pos;
                m_count--;
                return true;
            }
            cur = m_nodes[cur].next;
        }
        return false;
    }

    int Capacity() const {
        return m_size;
    }

    int Size() const {
        return m_count;
    }

    int MainPositionSize() const {
        int ret = 0;
        for (int i = 0; i < m_size; i++) {
            if (Valid(i)) {
                size_t h = Hash()(m_nodes[i].key);
                if (h % m_size == (size_t)i) {
                    ret++;
                }
            }
        }
        return ret;
    }

    std::map<int, int> ChainStatus() const {
        std::map<int, int> ret;
        for (int i = 0; i < m_size; i++) {
            if (Valid(i)) {
                if (m_nodes[i].pre == -1) {
                    int count = 0;
                    int next = i;
                    while (next != -1) {
                        count++;
                        next = m_nodes[next].next;
                    }
                    ret[count]++;
                }
            }
        }
        return ret;
    }

    size_t MemoryUsage() const {
        size_t bytes = sizeof(*this);
        if (m_size > 0 && m_nodes != nullptr) {
            bytes += static_cast<size_t>(m_size) * sizeof(Node);
        }
        return bytes;
    }

    // Testing aid: limit the largest capacity this table will grow to so Rehash
    // failure can be exercised without filling the last prime (~1.8e9).
    // A value <= 0 restores the default prime-table limit.
    void SetMaxCapacityForTest(int max_capacity) {
        if (max_capacity <= 0) {
            m_max_capacity = DefaultMaxCapacity();
        } else {
            m_max_capacity = max_capacity;
        }
    }

    template<bool IsConst>
    class BasicIterator {
    public:
        typedef std::forward_iterator_tag iterator_category;
        typedef Key value_type;
        typedef std::ptrdiff_t difference_type;
        typedef const Key* pointer;
        typedef const Key& reference;

        typedef typename std::conditional<IsConst, const CoalescedHashSet, CoalescedHashSet>::type SetType;

        BasicIterator() : m_map(nullptr), m_index(0) {}

        explicit BasicIterator(SetType* map) : m_map(map), m_index(0) {
            if (m_map != nullptr) {
                while (m_index < m_map->m_size && !m_map->Valid(m_index)) {
                    m_index++;
                }
            }
        }

        BasicIterator(SetType* map, int index) : m_map(map), m_index(index) {}

        template<bool Other>
        BasicIterator(const BasicIterator<Other>& other,
                      typename std::enable_if<IsConst || !Other, int>::type = 0)
            : m_map(other.m_map), m_index(other.m_index) {}

        const Key& GetKey() const {
            return m_map->m_nodes[m_index].key;
        }

        reference operator*() const {
            return GetKey();
        }

        pointer operator->() const {
            return &GetKey();
        }

        BasicIterator& operator++() {
            if (m_map != nullptr) {
                m_index++;
                while (m_index < m_map->m_size && !m_map->Valid(m_index)) {
                    m_index++;
                }
            }
            return *this;
        }

        BasicIterator operator++(int) {
            BasicIterator tmp(*this);
            ++(*this);
            return tmp;
        }

        template<bool Other>
        bool operator==(const BasicIterator<Other>& other) const {
            return m_map == other.m_map && m_index == other.m_index;
        }

        template<bool Other>
        bool operator!=(const BasicIterator<Other>& other) const {
            return !(*this == other);
        }

    private:
        template<bool> friend class BasicIterator;
        SetType* m_map;
        int m_index;
    };

    typedef BasicIterator<false> Iterator;
    typedef BasicIterator<true> ConstIterator;

    Iterator Begin() {
        return Iterator(this);
    }

    Iterator End() {
        return Iterator(this, m_size);
    }

    ConstIterator Begin() const {
        return ConstIterator(this);
    }

    ConstIterator End() const {
        return ConstIterator(this, m_size);
    }

    Iterator begin() {
        return Begin();
    }

    Iterator end() {
        return End();
    }

    ConstIterator begin() const {
        return Begin();
    }

    ConstIterator end() const {
        return End();
    }

    ConstIterator cbegin() const {
        return Begin();
    }

    ConstIterator cend() const {
        return End();
    }

private:
    struct Node {
        Key key = Key();
        int pre = -1;
        int next = -1;
        bool occupied = false;

        void Clear() {
            key = Key();
            pre = -1;
            next = -1;
            occupied = false;
        }
    };

    bool Valid(int index) const {
        return m_nodes[index].occupied;
    }

    template<typename OtherKey>
    int MainPositionOf(const OtherKey& key) const {
        return static_cast<int>(Hash()(key) % static_cast<size_t>(m_size));
    }

    template<typename OtherKey, typename Func>
    bool FindSlot(const OtherKey& other_key, Func func) const {
        if (m_size <= 0) return false;
        int mp = MainPositionOf(other_key);
        if (!Valid(mp)) return false;
        while (mp != -1) {
            if (Valid(mp) && Equal()(m_nodes[mp].key, other_key)) {
                func(m_nodes[mp]);
                return true;
            }
            mp = m_nodes[mp].next;
        }
        return false;
    }

    template<typename OtherKey, typename Func>
    bool FindSlot(const OtherKey& other_key, Func func) {
        if (m_size <= 0) return false;
        int mp = MainPositionOf(other_key);
        if (!Valid(mp)) return false;
        while (mp != -1) {
            if (Valid(mp) && Equal()(m_nodes[mp].key, other_key)) {
                func(m_nodes[mp]);
                return true;
            }
            mp = m_nodes[mp].next;
        }
        return false;
    }

    int GetFreePosition() {
        if (m_free == -1) {
            return -1;
        }
        auto ret = m_free;
        auto next = m_nodes[m_free].next;
        if (next != -1) {
            m_nodes[next].pre = -1;
        }
        m_free = next;
        m_nodes[ret].Clear();
        return ret;
    }

    int FindNextCapacity(long long n) const {
        int size = sizeof(primes) / sizeof(primes[0]);
        int left = 0;
        int right = size - 1;
        int ans = -1;
        while (left <= right) {
            int mid = left + (right - left) / 2;
            if ((long long)primes[mid] >= n) {
                if (primes[mid] <= m_max_capacity) {
                    ans = primes[mid];
                }
                right = mid - 1;
            } else {
                left = mid + 1;
            }
        }
        return ans;
    }

    void InitFreeList() {
        if (m_size <= 0 || m_nodes == nullptr) {
            m_free = -1;
            return;
        }
        for (int i = 0; i < m_size - 1; i++) {
            m_nodes[i].key = Key();
            m_nodes[i].occupied = false;
            m_nodes[i + 1].pre = i;
            m_nodes[i].next = i + 1;
        }
        m_nodes[0].pre = -1;
        m_nodes[m_size - 1].next = -1;
        m_nodes[m_size - 1].key = Key();
        m_nodes[m_size - 1].occupied = false;
        m_free = 0;
    }

    int Rehash() {
        long long target = static_cast<long long>(m_size) * 2 + 1;
        if (m_size <= 0) {
            target = 1;
        }
        auto size = FindNextCapacity(target);
        if (size == -1 || size <= m_size) return -1;
        auto oldnodes = m_nodes;
        auto oldsize = m_size;
        auto oldcount = m_count;
        m_nodes = new Node[size];
        m_size = size;
        m_count = 0;
        InitFreeList();
        for (int i = 0; i < oldsize; i++) {
            if (oldnodes[i].occupied) {
                Insert(oldnodes[i].key);
            }
        }
        delete[] oldnodes;
        (void)oldcount;
        return 0;
    }

    void Destroy() {
        delete[] m_nodes;
        m_nodes = nullptr;
        m_size = 0;
        m_count = 0;
        m_free = -1;
    }

    void CopyFrom(const CoalescedHashSet& other) {
        m_size = other.m_size;
        m_free = other.m_free;
        m_count = other.m_count;
        m_max_capacity = other.m_max_capacity;
        if (m_size > 0 && other.m_nodes != nullptr) {
            m_nodes = new Node[m_size];
            for (int i = 0; i < m_size; i++) {
                m_nodes[i] = other.m_nodes[i];
            }
        } else {
            m_nodes = nullptr;
        }
    }

    void StealFrom(CoalescedHashSet& other) {
        m_free = other.m_free;
        m_size = other.m_size;
        m_count = other.m_count;
        m_max_capacity = other.m_max_capacity;
        m_nodes = other.m_nodes;
        other.m_nodes = nullptr;
        other.m_size = 0;
        other.m_count = 0;
        other.m_free = -1;
        other.m_max_capacity = DefaultMaxCapacity();
    }

private:
    int m_free = 0; // free list head
    int m_size = 0;
    int m_count = 0;
    int m_max_capacity = 0;
    Node* m_nodes = nullptr;
};

template<typename Key, typename Value, typename Hash = std::hash<Key>, typename Equal = std::equal_to<Key>, typename IsValid = DefaultIsValid<Key, Hash, Equal>>
class CoalescedHashMap {
private:
    struct KeyValue {
        Key key;
        Value value;
        KeyValue() : key(Key()), value(Value()) {}
        KeyValue(const Key& k, const Value& v) : key(k), value(v) {}
    };

    struct KeyValueHash {
        size_t operator()(const KeyValue& kv) const {
            return Hash()(kv.key);
        }

        size_t operator()(const Key& k) const {
            return Hash()(k);
        }
    };

    struct KeyValueEqual {
        bool operator()(const KeyValue& lhs, const KeyValue& rhs) const {
            return Equal()(lhs.key, rhs.key);
        }

        bool operator()(const KeyValue& lhs, const Key& rhs) const {
            return Equal()(lhs.key, rhs);
        }
    };

    // Kept so the IsValid template parameter remains part of the public signature.
    struct KeyValueIsValid {
        bool operator()(const KeyValue& kv) const {
            return IsValid()(kv.key);
        }
    };

    typedef CoalescedHashSet<KeyValue, KeyValueHash, KeyValueEqual, KeyValueIsValid> CoalescedHashSetType;
    CoalescedHashSetType m_set;

public:
    CoalescedHashMap(int size = 1) : m_set(size) {
    }

    CoalescedHashMap(const CoalescedHashMap& other) = default;
    CoalescedHashMap(CoalescedHashMap&& other) noexcept = default;
    CoalescedHashMap& operator=(const CoalescedHashMap& other) = default;
    CoalescedHashMap& operator=(CoalescedHashMap&& other) noexcept = default;
    ~CoalescedHashMap() = default;

    void Swap(CoalescedHashMap& other) {
        m_set.Swap(other.m_set);
    }

    bool Insert(const Key& key, const Value& value) {
        return m_set.Insert(KeyValue(key, value));
    }

    bool Find(const Key& key, Value& value) const {
        return m_set.FindAndExecute(key, [&](const KeyValue& kv) {
            value = kv.value;
        });
    }

    bool Contains(const Key& key) const {
        return m_set.Contains(key);
    }

    bool Erase(const Key& key) {
        return m_set.Erase(key);
    }

    int Capacity() const {
        return m_set.Capacity();
    }

    int Size() const {
        return m_set.Size();
    }

    int MainPositionSize() const {
        return m_set.MainPositionSize();
    }

    std::map<int, int> ChainStatus() const {
        return m_set.ChainStatus();
    }

    size_t MemoryUsage() const {
        return m_set.MemoryUsage() - sizeof(m_set) + sizeof(*this);
    }

    void SetMaxCapacityForTest(int max_capacity) {
        m_set.SetMaxCapacityForTest(max_capacity);
    }

    struct Entry {
        const Key& key;
        const Value& value;
    };

    template<bool IsConst>
    class BasicIterator {
    public:
        typedef std::forward_iterator_tag iterator_category;
        typedef Entry value_type;
        typedef std::ptrdiff_t difference_type;
        typedef const Entry* pointer;
        typedef Entry reference;

        typedef typename std::conditional<IsConst,
            typename CoalescedHashSetType::ConstIterator,
            typename CoalescedHashSetType::Iterator>::type SetIter;

        BasicIterator() {}

        explicit BasicIterator(SetIter it) : m_set_iter(it) {}

        template<bool Other>
        BasicIterator(const BasicIterator<Other>& other,
                      typename std::enable_if<IsConst || !Other, int>::type = 0)
            : m_set_iter(other.m_set_iter) {}

        const Key& GetKey() const {
            return m_set_iter.GetKey().key;
        }

        const Value& GetValue() const {
            return m_set_iter.GetKey().value;
        }

        Entry operator*() const {
            return Entry{GetKey(), GetValue()};
        }

        struct ArrowProxy {
            Entry entry;
            const Entry* operator->() const {
                return &entry;
            }
        };

        ArrowProxy operator->() const {
            return ArrowProxy{Entry{GetKey(), GetValue()}};
        }

        BasicIterator& operator++() {
            ++m_set_iter;
            return *this;
        }

        BasicIterator operator++(int) {
            BasicIterator tmp(*this);
            ++(*this);
            return tmp;
        }

        template<bool Other>
        bool operator==(const BasicIterator<Other>& other) const {
            return m_set_iter == other.m_set_iter;
        }

        template<bool Other>
        bool operator!=(const BasicIterator<Other>& other) const {
            return !(*this == other);
        }

    private:
        template<bool> friend class BasicIterator;
        SetIter m_set_iter;
    };

    typedef BasicIterator<false> Iterator;
    typedef BasicIterator<true> ConstIterator;

    Iterator Begin() {
        return Iterator(m_set.Begin());
    }

    Iterator End() {
        return Iterator(m_set.End());
    }

    ConstIterator Begin() const {
        return ConstIterator(m_set.Begin());
    }

    ConstIterator End() const {
        return ConstIterator(m_set.End());
    }

    Iterator begin() {
        return Begin();
    }

    Iterator end() {
        return End();
    }

    ConstIterator begin() const {
        return Begin();
    }

    ConstIterator end() const {
        return End();
    }

    ConstIterator cbegin() const {
        return Begin();
    }

    ConstIterator cend() const {
        return End();
    }
};

}

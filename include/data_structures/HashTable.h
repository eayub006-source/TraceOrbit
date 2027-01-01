#pragma once

// Custom generic hash table (Eshal Ayub's module).
// Separate chaining with a documented deterministic FNV-1a 64-bit hash for
// std::string keys and std::hash<K> for other key types.
// Expected average insert/search/remove O(1) at load factor <= 0.75;
// worst case O(n) when all keys collide in one bucket.
// Duplicate-key policy: insert() rejects duplicates; update() requires an
// existing key; insertOrUpdate() handles both.
// A moved-from table is valid only for destruction or assignment.

#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace traceorbit_detail {

// FNV-1a 64-bit deterministic string hash (offset basis 14695981039346656037,
// prime 1099511628211). Chosen over std::hash<std::string> so hashes are
// reproducible across standard library implementations.
inline std::size_t fnv1aHash(const std::string& key) noexcept {
    std::size_t hash = static_cast<std::size_t>(14695981039346656037ULL);
    for (unsigned char c : key) {
        hash ^= static_cast<std::size_t>(c);
        hash *= static_cast<std::size_t>(1099511628211ULL);
    }
    return hash;
}

template <typename K>
inline std::size_t hashKey(const K& key) {
    return std::hash<K>{}(key);
}

inline std::size_t hashKey(const std::string& key) noexcept {
    return fnv1aHash(key);
}

inline std::size_t hashKey(const char* key) {
    return fnv1aHash(std::string(key));
}

}  // namespace traceorbit_detail

template <typename K, typename V>
class HashTable {
private:
    struct Entry {
        K key;
        V value;
        Entry* next;
        Entry(const K& k, const V& v, Entry* n) : key(k), value(v), next(n) {}
    };

    Entry** buckets_;
    std::size_t bucketCount_;
    std::size_t count_;
    std::size_t collisions_;  // inserts that encountered a non-empty bucket
    static constexpr double kMaxLoadFactor = 0.75;

public:
    explicit HashTable(std::size_t initialBuckets = 16)
        : buckets_(nullptr), bucketCount_(0), count_(0), collisions_(0) {
        std::size_t n = initialBuckets > 0 ? initialBuckets : 1;
        buckets_ = new Entry*[n]();
        bucketCount_ = n;
    }

    ~HashTable() { destroy(); }

    HashTable(const HashTable& other)
        : buckets_(nullptr), bucketCount_(0), count_(0), collisions_(0) {
        std::size_t n = other.bucketCount_ > 0 ? other.bucketCount_ : 1;
        buckets_ = new Entry*[n]();
        bucketCount_ = n;
        other.forEach([this](const K& k, const V& v) { insert(k, v); });
        collisions_ = other.collisions_;
    }

    HashTable& operator=(const HashTable& other) {
        if (this != &other) {
            HashTable copy(other);
            swap(copy);
        }
        return *this;
    }

    HashTable(HashTable&& other) noexcept
        : buckets_(other.buckets_),
          bucketCount_(other.bucketCount_),
          count_(other.count_),
          collisions_(other.collisions_) {
        other.buckets_ = nullptr;
        other.bucketCount_ = 0;
        other.count_ = 0;
        other.collisions_ = 0;
    }

    HashTable& operator=(HashTable&& other) noexcept {
        if (this != &other) {
            destroy();
            buckets_ = other.buckets_;
            bucketCount_ = other.bucketCount_;
            count_ = other.count_;
            collisions_ = other.collisions_;
            other.buckets_ = nullptr;
            other.bucketCount_ = 0;
            other.count_ = 0;
            other.collisions_ = 0;
        }
        return *this;
    }

    void swap(HashTable& other) noexcept {
        Entry** b = buckets_; std::size_t bc = bucketCount_;
        std::size_t c = count_; std::size_t col = collisions_;
        buckets_ = other.buckets_; bucketCount_ = other.bucketCount_;
        count_ = other.count_; collisions_ = other.collisions_;
        other.buckets_ = b; other.bucketCount_ = bc;
        other.count_ = c; other.collisions_ = col;
    }

    // bucket = hash(key) % bucketCount
    std::size_t hashFunction(const K& key) const noexcept {
        return traceorbit_detail::hashKey(key) % bucketCount_;
    }

    // Separate-chaining collision handler: prepends a new entry to bucketIndex.
    void handleCollision(std::size_t bucketIndex, const K& key, const V& value) {
        buckets_[bucketIndex] = new Entry(key, value, buckets_[bucketIndex]);
        ++count_;
    }

    bool insert(const K& key, const V& value) {
        std::size_t idx = hashFunction(key);
        if (findInBucket(idx, key) != nullptr) return false;  // duplicate-key policy
        if (buckets_[idx] != nullptr) ++collisions_;
        handleCollision(idx, key, value);
        if (getLoadFactor() > kMaxLoadFactor) rehash(bucketCount_ * 2);
        return true;
    }

    bool insert(K&& key, V&& value) {
        std::size_t idx = hashFunction(key);
        if (findInBucket(idx, key) != nullptr) return false;
        if (buckets_[idx] != nullptr) ++collisions_;
        buckets_[idx] = new Entry(std::move(key), std::move(value), buckets_[idx]);
        ++count_;
        if (getLoadFactor() > kMaxLoadFactor) rehash(bucketCount_ * 2);
        return true;
    }

    bool update(const K& key, const V& value) {
        Entry* entry = findInBucket(hashFunction(key), key);
        if (entry == nullptr) return false;
        entry->value = value;
        return true;
    }

    bool insertOrUpdate(const K& key, const V& value) {
        Entry* entry = findInBucket(hashFunction(key), key);
        if (entry != nullptr) {
            entry->value = value;
            return false;  // existed and was updated
        }
        return insert(key, value);
    }

    V* search(const K& key) {
        Entry* entry = findInBucket(hashFunction(key), key);
        return entry != nullptr ? &entry->value : nullptr;
    }

    const V* search(const K& key) const {
        const Entry* entry = findInBucket(hashFunction(key), key);
        return entry != nullptr ? &entry->value : nullptr;
    }

    bool contains(const K& key) const {
        return findInBucket(hashFunction(key), key) != nullptr;
    }

    bool remove(const K& key) {
        std::size_t idx = hashFunction(key);
        Entry* cur = buckets_[idx];
        Entry* prev = nullptr;
        while (cur != nullptr) {
            if (cur->key == key) {
                if (prev != nullptr) prev->next = cur->next;
                else buckets_[idx] = cur->next;
                delete cur;
                --count_;
                return true;
            }
            prev = cur;
            cur = cur->next;
        }
        return false;  // missing key
    }

    double getLoadFactor() const noexcept {
        return bucketCount_ > 0 ? static_cast<double>(count_) / static_cast<double>(bucketCount_) : 0.0;
    }

    void rehash(std::size_t newBucketCount) {
        if (newBucketCount == 0) newBucketCount = 1;
        Entry** oldBuckets = buckets_;
        std::size_t oldCount = bucketCount_;
        buckets_ = new Entry*[newBucketCount]();
        bucketCount_ = newBucketCount;
        for (std::size_t i = 0; i < oldCount; ++i) {
            Entry* cur = oldBuckets[i];
            while (cur != nullptr) {
                Entry* next = cur->next;
                std::size_t idx = hashFunction(cur->key);
                cur->next = buckets_[idx];
                buckets_[idx] = cur;
                cur = next;
            }
        }
        delete[] oldBuckets;
    }

    void clear() noexcept {
        for (std::size_t i = 0; i < bucketCount_; ++i) {
            Entry* cur = buckets_[i];
            while (cur != nullptr) {
                Entry* next = cur->next;
                delete cur;
                cur = next;
            }
            buckets_[i] = nullptr;
        }
        count_ = 0;
        collisions_ = 0;
    }

    std::size_t size() const noexcept { return count_; }
    std::size_t bucketCount() const noexcept { return bucketCount_; }
    std::size_t collisionCount() const noexcept { return collisions_; }
    bool empty() const noexcept { return count_ == 0; }

    std::size_t chainLength(const K& key) const {
        std::size_t len = 0;
        for (const Entry* cur = buckets_[hashFunction(key)]; cur != nullptr; cur = cur->next) ++len;
        return len;
    }

    template <typename Fn>
    void forEach(Fn fn) const {
        for (std::size_t i = 0; i < bucketCount_; ++i) {
            for (const Entry* cur = buckets_[i]; cur != nullptr; cur = cur->next) {
                fn(cur->key, cur->value);
            }
        }
    }

private:
    Entry* findInBucket(std::size_t idx, const K& key) {
        for (Entry* cur = buckets_[idx]; cur != nullptr; cur = cur->next) {
            if (cur->key == key) return cur;
        }
        return nullptr;
    }

    const Entry* findInBucket(std::size_t idx, const K& key) const {
        for (const Entry* cur = buckets_[idx]; cur != nullptr; cur = cur->next) {
            if (cur->key == key) return cur;
        }
        return nullptr;
    }

    void destroy() noexcept {
        clear();
        delete[] buckets_;
        buckets_ = nullptr;
        bucketCount_ = 0;
    }
};

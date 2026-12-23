#ifndef HASH_TABLE_H
#define HASH_TABLE_H

#include "MemoryBlock.h"

// Node representing a single entry in a hash bucket chain.
// Invariant: HashEntry is exclusively owned and deleted by HashTable.
// The MemoryBlock* is borrowed and must NEVER be deleted by HashTable.
struct HashEntry {
    int allocationID;    // Active unique positive allocation ID
    MemoryBlock* block;  // Borrowed pointer to the corresponding MemoryBlock in the list
    HashEntry* next;     // Next entry in the separate chaining collision list

    HashEntry(int id, MemoryBlock* blk, HashEntry* nxt = nullptr)
        : allocationID(id), block(blk), next(nxt) {}
};

// Custom separate-chaining hash table mapping active allocationID -> MemoryBlock*.
// Provides average O(1) lookup, insertion, and deletion for active allocations.
class HashTable {
private:
    int bucketCount_;
    HashEntry** buckets_;  // Array of bucket head pointers
    int entryCount_;

    // Hash function mapping integer ID to bucket index [0, bucketCount_)
    int hash(int id) const {
        if (bucketCount_ <= 0) return 0;
        int h = id % bucketCount_;
        return (h < 0) ? (h + bucketCount_) : h;
    }

public:
    explicit HashTable(int bucketCount = 101);
    ~HashTable();

    // Disable copy construction and copy assignment to enforce single ownership of buckets
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    // Clears and deletes all HashEntry nodes, resetting entryCount to 0
    void clear();

    // Inserts a new ID -> MemoryBlock* mapping.
    // Rejects non-positive IDs, null block pointers, and duplicate active IDs.
    // Returns true on success; false on failure.
    bool insert(int id, MemoryBlock* block);

    // Searches for an allocation ID and returns the borrowed MemoryBlock*, or nullptr if not found
    MemoryBlock* search(int id) const;

    // Removes and deletes the HashEntry matching id.
    // Does NOT delete the borrowed MemoryBlock*.
    // Returns true if the entry was found and removed; false otherwise.
    bool remove(int id);

    // Accessors
    int getEntryCount() const { return entryCount_; }
    int getBucketCount() const { return bucketCount_; }
    bool isEmpty() const { return entryCount_ == 0; }
    bool contains(int id) const { return search(id) != nullptr; }
    HashEntry* getBucketHead(int index) const {
        if (index < 0 || index >= bucketCount_) return nullptr;
        return buckets_[index];
    }
};

#endif // HASH_TABLE_H

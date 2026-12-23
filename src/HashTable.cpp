#include "HashTable.h"

HashTable::HashTable(int bucketCount)
    : bucketCount_(bucketCount > 0 ? bucketCount : 101),
      buckets_(new HashEntry*[bucketCount_]),
      entryCount_(0) {
    for (int i = 0; i < bucketCount_; ++i) {
        buckets_[i] = nullptr;
    }
}

HashTable::~HashTable() {
    clear();
    delete[] buckets_;
    buckets_ = nullptr;
    bucketCount_ = 0;
}

void HashTable::clear() {
    if (buckets_ == nullptr) {
        return;
    }

    // Traverse each bucket chain and delete only HashEntry nodes
    // The borrowed MemoryBlock pointers are never deleted here.
    for (int i = 0; i < bucketCount_; ++i) {
        HashEntry* current = buckets_[i];
        while (current != nullptr) {
            HashEntry* nextEntry = current->next;
            delete current;
            current = nextEntry;
        }
        buckets_[i] = nullptr;
    }
    entryCount_ = 0;
}

bool HashTable::insert(int id, MemoryBlock* block) {
    if (id <= 0 || block == nullptr) {
        return false;
    }

    int bucket = hash(id);

    // Check for duplicate active key in this bucket chain
    HashEntry* current = buckets_[bucket];
    while (current != nullptr) {
        if (current->allocationID == id) {
            return false; // Duplicate active ID rejected
        }
        current = current->next;
    }

    // Prepend new entry to the chain for O(1) insertion
    HashEntry* newEntry = new HashEntry(id, block, buckets_[bucket]);
    buckets_[bucket] = newEntry;
    entryCount_++;

    return true;
}

MemoryBlock* HashTable::search(int id) const {
    if (id <= 0 || buckets_ == nullptr) {
        return nullptr;
    }

    int bucket = hash(id);
    HashEntry* current = buckets_[bucket];
    while (current != nullptr) {
        if (current->allocationID == id) {
            return current->block;
        }
        current = current->next;
    }
    return nullptr;
}

bool HashTable::remove(int id) {
    if (id <= 0 || buckets_ == nullptr) {
        return false;
    }

    int bucket = hash(id);
    HashEntry* current = buckets_[bucket];
    HashEntry* prev = nullptr;

    while (current != nullptr) {
        if (current->allocationID == id) {
            if (prev == nullptr) {
                // Entry is at the head of the bucket chain
                buckets_[bucket] = current->next;
            } else {
                // Entry is in the middle or tail of the chain
                prev->next = current->next;
            }

            // Delete the HashEntry node. Crucially, the borrowed MemoryBlock is NOT deleted.
            delete current;
            entryCount_--;
            return true;
        }
        prev = current;
        current = current->next;
    }

    return false; // ID not found in table
}

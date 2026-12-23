#ifndef MEMORY_MANAGER_H
#define MEMORY_MANAGER_H

#include "MemoryBlock.h"
#include "DoublyLinkedList.h"
#include "HashTable.h"
#include "Statistics.h"
#include "HistoryQueue.h"
#include <string>

// High-level manager coordinating simulated memory operations.
// Owns the memory layout via DoublyLinkedList and active allocations via HashTable.
// Decouples all raw pointer manipulations from the CLI interface.
class MemoryManager {
private:
    int capacity_;
    bool isInitialized_;
    Strategy currentStrategy_;
    DoublyLinkedList layout_;
    HashTable allocations_;
    HistoryQueue history_;

    void recordAllocationHistory(int id, int size, Strategy strategy, AllocResult result);
    void recordDeallocationHistory(int id, bool succeeded);

public:
    MemoryManager();
    ~MemoryManager();

    // Disable copy construction and copy assignment
    MemoryManager(const MemoryManager&) = delete;
    MemoryManager& operator=(const MemoryManager&) = delete;

    // Initializes simulated memory with a given positive capacity.
    // Creates a single free block [0, capacity) and clears the hash table.
    bool initialize(int capacity);

    // Resets memory state, releasing all blocks and clearing the hash table.
    void reset();

    // Strategy configuration
    void setStrategy(Strategy s) { currentStrategy_ = s; }
    Strategy getStrategy() const { return currentStrategy_; }
    static const char* getStrategyName(Strategy s);
    const char* getCurrentStrategyName() const { return getStrategyName(currentStrategy_); }

    // AllocResult helper functions
    static const char* getAllocResultCode(AllocResult res);
    static const char* getAllocResultMessage(AllocResult res);

    // Allocates a memory block for an active ID using the specified strategy.
    // If nodesInspected is non-null, records the number of list nodes examined during search.
    AllocResult allocate(int id, int size, Strategy strategy, int* nodesInspected = nullptr);

    // Overload using the configured currentStrategy_
    AllocResult allocate(int id, int size, int* nodesInspected = nullptr) {
        return allocate(id, size, currentStrategy_, nodesInspected);
    }

    // Deallocates the block associated with the active allocation ID.
    // Removes the hash entry first, marks block free, and coalesces adjacent free neighbors in O(1).
    // Returns true if successfully deallocated; false if ID not found or uninitialized.
    bool deallocate(int id);

    // Packs allocated blocks toward address zero without changing their node identities.
    // Returns the number of allocated blocks whose start address changed, or -1 if unavailable.
    int compact();

    const HistoryQueue& getHistory() const { return history_; }

    // Computes aggregate layout metrics in a single O(B) pass
    MemoryStatistics getStatistics() const;

    // Formats and displays memory statistics to stdout
    void displayStatistics() const;

    // Checks whether an allocation ID is currently active in memory (average O(1) via HashTable)
    bool isIDActive(int id) const;

    // Finds a block by active allocation ID (average O(1) via HashTable); returns nullptr if not found
    MemoryBlock* findBlockByID(int id) const;

    // Validates all layout and hash table invariants: continuity, positive sizes, total capacity,
    // ascending addresses, no adjacent free blocks, link consistency, and ID cross-verification.
    // Optionally populates errorMsg with a detailed diagnosis on failure.
    // Returns true if all invariants hold; false otherwise.
    bool validateMemory(std::string* errorMsg = nullptr) const;

    // Prints the formatted memory map table to stdout in address order.
    void displayMemoryMap() const;

    // State inspectors
    bool isInitialized() const { return isInitialized_; }
    int getCapacity() const { return capacity_; }
    const DoublyLinkedList& getLayout() const { return layout_; }
    DoublyLinkedList& getLayout() { return layout_; }
    const HashTable& getAllocations() const { return allocations_; }
    HashTable& getAllocations() { return allocations_; }
};

#endif // MEMORY_MANAGER_H

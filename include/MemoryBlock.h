#ifndef MEMORY_BLOCK_H
#define MEMORY_BLOCK_H

// Reserved identifier indicating that a memory block is currently unallocated
static const int FREE_ID = -1;

// Node representing a contiguous segment of simulated memory in the address space
struct MemoryBlock {
    int startAddress;    // First address unit in the block [startAddress, startAddress + size)
    int size;            // Number of address units, strictly positive (size > 0)
    bool isFree;         // Flag indicating whether block is free (true) or allocated (false)
    int allocationID;    // FREE_ID (-1) when free; unique positive ID when allocated
    MemoryBlock* prev;   // Pointer to predecessor in ascending address order
    MemoryBlock* next;   // Pointer to successor in ascending address order

    MemoryBlock(int start = 0, int sz = 0, bool free = true, int id = FREE_ID)
        : startAddress(start),
          size(sz),
          isFree(free),
          allocationID(id),
          prev(nullptr),
          next(nullptr) {}
};

// Allocation strategies to choose a suitable free block
enum Strategy {
    FIRST_FIT,
    BEST_FIT,
    WORST_FIT
};

// Result codes returned by allocation operations to classify success or specific failure causes
enum AllocResult {
    SUCCESS,
    INVALID_SIZE,
    INVALID_ID,
    NOT_INITIALIZED,
    DUPLICATE_ID,
    EXCEEDS_CAPACITY,
    INSUFFICIENT_FREE_MEMORY,
    EXTERNAL_FRAGMENTATION
};

#endif // MEMORY_BLOCK_H

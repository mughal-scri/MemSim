#ifndef STATISTICS_H
#define STATISTICS_H

// Snapshot of memory metrics computed from the current layout.
// Read-only aggregation: does not mutate the memory layout or hash table.
struct MemoryStatistics {
    int totalMemory;                     // Configured total address space units
    int allocatedMemory;                 // Sum of all allocated block sizes
    int freeMemory;                      // Sum of all free block sizes
    int activeAllocations;               // Count of currently active allocated blocks
    int freeBlockCount;                  // Count of currently disjoint free blocks
    int largestFreeBlock;                // Size of the largest contiguous free block (0 if none)
    double utilizationPercent;           // (allocatedMemory / totalMemory) * 100.0
    double externalFragmentationPercent; // (1.0 - largestFreeBlock / freeMemory) * 100.0
    bool hasFreeMemory;                  // True if freeMemory > 0; false if completely exhausted (N/A)

    MemoryStatistics()
        : totalMemory(0),
          allocatedMemory(0),
          freeMemory(0),
          activeAllocations(0),
          freeBlockCount(0),
          largestFreeBlock(0),
          utilizationPercent(0.0),
          externalFragmentationPercent(0.0),
          hasFreeMemory(false) {}
};

#endif // STATISTICS_H

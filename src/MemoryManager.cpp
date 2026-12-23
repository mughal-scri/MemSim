#include "MemoryManager.h"
#include <iostream>
#include <iomanip>
#include <string>

MemoryManager::MemoryManager()
    : capacity_(0),
      isInitialized_(false),
      currentStrategy_(FIRST_FIT),
      layout_(),
      allocations_(),
      history_() {}

MemoryManager::~MemoryManager() {
    reset();
}

const char* MemoryManager::getStrategyName(Strategy s) {
    switch (s) {
        case FIRST_FIT: return "First Fit";
        case BEST_FIT:  return "Best Fit";
        case WORST_FIT: return "Worst Fit";
    }
    return "Unknown";
}

const char* MemoryManager::getAllocResultCode(AllocResult res) {
    switch (res) {
        case SUCCESS:                  return "SUCCESS";
        case INVALID_SIZE:            return "INVALID_SIZE";
        case INVALID_ID:              return "INVALID_ID";
        case NOT_INITIALIZED:         return "NOT_INITIALIZED";
        case DUPLICATE_ID:            return "DUPLICATE_ID";
        case EXCEEDS_CAPACITY:        return "EXCEEDS_CAPACITY";
        case INSUFFICIENT_FREE_MEMORY: return "INSUFFICIENT_FREE_MEMORY";
        case EXTERNAL_FRAGMENTATION:  return "EXTERNAL_FRAGMENTATION";
    }
    return "UNKNOWN";
}

const char* MemoryManager::getAllocResultMessage(AllocResult res) {
    switch (res) {
        case SUCCESS:                  return "Allocation successful.";
        case INVALID_SIZE:            return "Size must be positive.";
        case INVALID_ID:              return "Allocation ID must be positive.";
        case NOT_INITIALIZED:         return "Memory has not been initialized.";
        case DUPLICATE_ID:            return "Allocation ID already in use.";
        case EXCEEDS_CAPACITY:        return "Request exceeds total capacity.";
        case INSUFFICIENT_FREE_MEMORY: return "Insufficient free memory.";
        case EXTERNAL_FRAGMENTATION:  return "Allocation failed due to external fragmentation.";
    }
    return "Unknown allocation result.";
}

bool MemoryManager::initialize(int capacity) {
    // Validate positive capacity before changing state
    if (capacity <= 0) {
        return false;
    }

    history_.clear();
    // Reset old allocations first to ensure no stale pointers
    allocations_.clear();
    layout_.init(capacity);
    capacity_ = capacity;
    isInitialized_ = true;

    // Verify invariants immediately upon initialization
    if (!validateMemory()) {
        reset();
        return false;
    }

    return true;
}

void MemoryManager::reset() {
    // Clear hash table first, then clear the layout list so the hash table
    // never holds dangling pointers during list node deallocation.
    allocations_.clear();
    layout_.clear();
    capacity_ = 0;
    isInitialized_ = false;
}

MemoryBlock* MemoryManager::findBlockByID(int id) const {
    if (id == FREE_ID || !isInitialized_) {
        return nullptr;
    }
    return allocations_.search(id);
}

bool MemoryManager::isIDActive(int id) const {
    return allocations_.contains(id);
}

void MemoryManager::recordAllocationHistory(int id, int size, Strategy strategy, AllocResult result) {
    const MemoryStatistics stats = getStatistics();
    HistoryEntry entry;
    entry.operation = HISTORY_ALLOCATE;
    entry.allocationID = id;
    entry.size = size;
    entry.strategy = strategy;
    switch (result) {
        case SUCCESS: entry.outcome = HISTORY_SUCCESS; break;
        case INVALID_SIZE: entry.outcome = HISTORY_INVALID_SIZE; break;
        case INVALID_ID: entry.outcome = HISTORY_INVALID_ID; break;
        case NOT_INITIALIZED: entry.outcome = HISTORY_NOT_INITIALIZED; break;
        case DUPLICATE_ID: entry.outcome = HISTORY_DUPLICATE_ID; break;
        case EXCEEDS_CAPACITY: entry.outcome = HISTORY_EXCEEDS_CAPACITY; break;
        case INSUFFICIENT_FREE_MEMORY: entry.outcome = HISTORY_INSUFFICIENT_FREE_MEMORY; break;
        case EXTERNAL_FRAGMENTATION: entry.outcome = HISTORY_EXTERNAL_FRAGMENTATION; break;
    }
    entry.fragmentationAfter = stats.externalFragmentationPercent;
    entry.hasFreeMemory = stats.hasFreeMemory;
    history_.record(entry);
}

void MemoryManager::recordDeallocationHistory(int id, bool succeeded) {
    const MemoryStatistics stats = getStatistics();
    HistoryEntry entry;
    entry.operation = HISTORY_DEALLOCATE;
    entry.allocationID = id;
    entry.size = 0;
    entry.strategy = currentStrategy_;
    entry.outcome = succeeded ? HISTORY_SUCCESS : (isInitialized_ ? HISTORY_UNKNOWN_ID : HISTORY_NOT_INITIALIZED);
    entry.fragmentationAfter = stats.externalFragmentationPercent;
    entry.hasFreeMemory = stats.hasFreeMemory;
    history_.record(entry);
}

AllocResult MemoryManager::allocate(int id, int size, Strategy strategy, int* nodesInspected) {
    if (nodesInspected != nullptr) {
        *nodesInspected = 0;
    }

    // 1. Validation before mutation
    if (!isInitialized_) {
        recordAllocationHistory(id, size, strategy, NOT_INITIALIZED);
        return NOT_INITIALIZED;
    }
    if (size <= 0) {
        recordAllocationHistory(id, size, strategy, INVALID_SIZE);
        return INVALID_SIZE;
    }
    if (id <= 0) {
        recordAllocationHistory(id, size, strategy, INVALID_ID);
        return INVALID_ID;
    }
    if (isIDActive(id)) {
        recordAllocationHistory(id, size, strategy, DUPLICATE_ID);
        return DUPLICATE_ID;
    }
    if (size > capacity_) {
        recordAllocationHistory(id, size, strategy, EXCEEDS_CAPACITY);
        return EXCEEDS_CAPACITY;
    }

    // 2. Search for a suitable free block using chosen strategy
    MemoryBlock* chosen = nullptr;
    int inspectedCount = 0;

    MemoryBlock* current = layout_.getHead();
    while (current != nullptr) {
        inspectedCount++;
        if (strategy == FIRST_FIT) {
            if (current->isFree && current->size >= size) {
                chosen = current;
                break; // First Fit: stop immediately at first match
            }
        } else if (strategy == BEST_FIT) {
            if (current->isFree && current->size >= size) {
                // Best Fit: smallest adequate block.
                // Strict '<' preserves earlier node on tie (lower start address).
                if (chosen == nullptr || current->size < chosen->size) {
                    chosen = current;
                }
            }
        } else if (strategy == WORST_FIT) {
            if (current->isFree && current->size >= size) {
                // Worst Fit: largest adequate block.
                // Strict '>' preserves earlier node on tie (lower start address).
                if (chosen == nullptr || current->size > chosen->size) {
                    chosen = current;
                }
            }
        }
        current = current->next;
    }

    if (nodesInspected != nullptr) {
        *nodesInspected = inspectedCount;
    }

    // 3. Failure classification if no block was found
    if (chosen == nullptr) {
        int totalFree = 0;
        int largestFree = 0;
        MemoryBlock* cur = layout_.getHead();
        while (cur != nullptr) {
            if (cur->isFree) {
                totalFree += cur->size;
                if (cur->size > largestFree) {
                    largestFree = cur->size;
                }
            }
            cur = cur->next;
        }

        if (totalFree < size) {
            recordAllocationHistory(id, size, strategy, INSUFFICIENT_FREE_MEMORY);
            return INSUFFICIENT_FREE_MEMORY;
        } else {
            recordAllocationHistory(id, size, strategy, EXTERNAL_FRAGMENTATION);
            return EXTERNAL_FRAGMENTATION;
        }
    }

    // 4. Allocation and Splitting
    if (chosen->size == size) {
        // Exact fit: do not create a zero-size block
        chosen->isFree = false;
        chosen->allocationID = id;
    } else {
        // Block is larger than request: shrink chosen block and insert new free remainder
        int remainderSize = chosen->size - size;
        int remainderStart = chosen->startAddress + size;

        chosen->size = size;
        chosen->isFree = false;
        chosen->allocationID = id;

        // Insert free remainder immediately after the newly allocated block
        layout_.insertAfter(chosen, remainderStart, remainderSize, true, FREE_ID);
    }

    // 5. Insert ID -> block mapping into the HashTable
    allocations_.insert(id, chosen);
    recordAllocationHistory(id, size, strategy, SUCCESS);

    return SUCCESS;
}

bool MemoryManager::deallocate(int id) {
    if (!isInitialized_ || id <= 0) {
        recordDeallocationHistory(id, false);
        return false;
    }

    // 1. Hash lookup: find the block associated with the ID
    MemoryBlock* block = allocations_.search(id);
    if (block == nullptr) {
        recordDeallocationHistory(id, false);
        return false; // Unknown or already released ID
    }

    // 2. Remove hash entry FIRST before altering or deleting any block
    // This ensures no dangling pointer can exist in the hash table.
    allocations_.remove(id);

    // 3. Mark the block as free
    block->isFree = true;
    block->allocationID = FREE_ID;

    // 4. Coalescing: merge with predecessor if free
    MemoryBlock* survivor = block;
    if (survivor->prev != nullptr && survivor->prev->isFree) {
        MemoryBlock* prevNode = survivor->prev;
        // Expand predecessor to encompass current block's address space
        prevNode->size += survivor->size;
        // Unlink and delete current block; predecessor survives
        layout_.remove(survivor);
        survivor = prevNode;
    }

    // 5. Coalescing: merge with successor if free
    if (survivor->next != nullptr && survivor->next->isFree) {
        MemoryBlock* nextNode = survivor->next;
        // Expand survivor to encompass successor's address space
        survivor->size += nextNode->size;
        // Unlink and delete successor node
        layout_.remove(nextNode);
    }

    recordDeallocationHistory(id, true);

    return true;
}

int MemoryManager::compact() {
    if (!isInitialized_) {
        HistoryEntry entry;
        entry.operation = HISTORY_COMPACT;
        entry.strategy = currentStrategy_;
        entry.outcome = HISTORY_NOT_INITIALIZED;
        history_.record(entry);
        return -1;
    }

    // Refuse to rewrite a layout that already violates the manager's invariants.
    if (!validateMemory()) {
        return -1;
    }

    int nextAddress = 0;
    int movedBlocks = 0;
    MemoryBlock* current = layout_.getHead();
    while (current != nullptr) {
        MemoryBlock* next = current->next;
        if (current->isFree) {
            // Free nodes own no hash entry, so deleting them cannot invalidate an ID lookup.
            layout_.remove(current);
        } else {
            if (current->startAddress != nextAddress) {
                ++movedBlocks;
                current->startAddress = nextAddress;
            }
            nextAddress += current->size;
        }
        current = next;
    }

    const int freeSpace = capacity_ - nextAddress;
    if (freeSpace > 0) {
        layout_.append(nextAddress, freeSpace, true, FREE_ID);
    }

    HistoryEntry entry;
    entry.operation = HISTORY_COMPACT;
    entry.size = movedBlocks;
    entry.strategy = currentStrategy_;
    entry.outcome = HISTORY_SUCCESS;
    const MemoryStatistics stats = getStatistics();
    entry.fragmentationAfter = stats.externalFragmentationPercent;
    entry.hasFreeMemory = stats.hasFreeMemory;
    history_.record(entry);
    return movedBlocks;
}

MemoryStatistics MemoryManager::getStatistics() const {
    MemoryStatistics stats;
    if (!isInitialized_ || capacity_ <= 0) {
        return stats;
    }

    stats.totalMemory = capacity_;
    int allocatedSum = 0;
    int freeSum = 0;
    int activeCount = 0;
    int freeCount = 0;
    int maxFree = 0;

    MemoryBlock* current = layout_.getHead();
    while (current != nullptr) {
        if (current->isFree) {
            freeCount++;
            freeSum += current->size;
            if (current->size > maxFree) {
                maxFree = current->size;
            }
        } else {
            activeCount++;
            allocatedSum += current->size;
        }
        current = current->next;
    }

    stats.allocatedMemory = allocatedSum;
    stats.freeMemory = freeSum;
    stats.activeAllocations = activeCount;
    stats.freeBlockCount = freeCount;
    stats.largestFreeBlock = maxFree;

    if (stats.totalMemory > 0) {
        stats.utilizationPercent = (static_cast<double>(stats.allocatedMemory) / stats.totalMemory) * 100.0;
    } else {
        stats.utilizationPercent = 0.0;
    }

    if (stats.freeMemory > 0) {
        stats.hasFreeMemory = true;
        stats.externalFragmentationPercent =
            (1.0 - (static_cast<double>(stats.largestFreeBlock) / stats.freeMemory)) * 100.0;
    } else {
        stats.hasFreeMemory = false;
        stats.externalFragmentationPercent = 0.0;
    }

    return stats;
}

void MemoryManager::displayStatistics() const {
    if (!isInitialized_) {
        std::cout << "Memory has not been initialized yet.\n";
        return;
    }

    MemoryStatistics stats = getStatistics();

    std::cout << "\n================ Memory Statistics ================\n";
    std::cout << std::left << std::setw(28) << "Total Memory:"
              << stats.totalMemory << " units\n";
    std::cout << std::left << std::setw(28) << "Allocated Memory:"
              << stats.allocatedMemory << " units\n";
    std::cout << std::left << std::setw(28) << "Total Free Memory:"
              << stats.freeMemory << " units\n";
    std::cout << std::left << std::setw(28) << "Active Allocations:"
              << stats.activeAllocations << "\n";
    std::cout << std::left << std::setw(28) << "Free Block Count:"
              << stats.freeBlockCount << "\n";
    std::cout << std::left << std::setw(28) << "Largest Free Block:"
              << stats.largestFreeBlock << " units\n";

    std::cout << std::fixed << std::setprecision(1);
    std::cout << std::left << std::setw(28) << "Memory Utilization:"
              << stats.utilizationPercent << "%\n";

    std::cout << std::left << std::setw(28) << "External Fragmentation:";
    if (stats.hasFreeMemory) {
        std::cout << stats.externalFragmentationPercent << "%\n";
    } else {
        std::cout << "N/A (no free memory)\n";
    }
    std::cout << "===================================================\n";
}

bool MemoryManager::validateMemory(std::string* errorMsg) const {
    auto reportError = [errorMsg](const std::string& msg) {
        if (errorMsg != nullptr) {
            *errorMsg = msg;
        }
        return false;
    };

    if (!isInitialized_) {
        return reportError("Memory is not initialized.");
    }

    if (capacity_ <= 0) {
        return reportError("Configured capacity must be strictly positive.");
    }

    MemoryBlock* head = layout_.getHead();
    MemoryBlock* tail = layout_.getTail();

    if (head == nullptr || tail == nullptr) {
        return reportError("Memory layout is empty despite being initialized.");
    }

    // Invariant 1: First block must begin at address 0
    if (head->startAddress != 0) {
        return reportError("First block must begin at address 0 (actual: " +
                           std::to_string(head->startAddress) + ").");
    }

    // Invariant 12a: Head's prev pointer must be nullptr
    if (head->prev != nullptr) {
        return reportError("Head node's prev pointer must be nullptr.");
    }

    // Invariant 12b: Tail's next pointer must be nullptr
    if (tail->next != nullptr) {
        return reportError("Tail node's next pointer must be nullptr.");
    }

    int sumSize = 0;
    int visitedCount = 0;
    int allocatedCount = 0;
    MemoryBlock* current = head;
    MemoryBlock* lastVisited = nullptr;

    while (current != nullptr) {
        visitedCount++;

        // Invariant 2: Every block must have size > 0
        if (current->size <= 0) {
            return reportError("Block at address " + std::to_string(current->startAddress) +
                               " has non-positive size (" + std::to_string(current->size) + ").");
        }

        if (current->startAddress < 0) {
            return reportError("Block has negative start address: " + std::to_string(current->startAddress));
        }

        // Invariant 8, 9, 10: Allocation ID and Hash Table consistency
        if (current->isFree) {
            if (current->allocationID != FREE_ID) {
                return reportError("Free block at address " + std::to_string(current->startAddress) +
                                   " has non-free allocation ID " + std::to_string(current->allocationID) + ".");
            }
        } else {
            allocatedCount++;
            if (current->allocationID == FREE_ID) {
                return reportError("Allocated block at address " + std::to_string(current->startAddress) +
                                   " has invalid FREE_ID.");
            }
            // Invariant 9: Every allocated block must have a matching hash entry pointing back to it
            MemoryBlock* mappedBlock = allocations_.search(current->allocationID);
            if (mappedBlock == nullptr) {
                return reportError("Allocated block ID " + std::to_string(current->allocationID) +
                                   " not found in hash table.");
            }
            if (mappedBlock != current) {
                return reportError("Hash table entry for ID " + std::to_string(current->allocationID) +
                                   " points to an incorrect block pointer.");
            }
        }

        // Invariant 12c: Bidirectional link consistency between adjacent pairs
        if (current->prev != nullptr && current->prev->next != current) {
            return reportError("Link inconsistency: current->prev->next does not point to current at address " +
                               std::to_string(current->startAddress) + ".");
        }
        if (current->next != nullptr && current->next->prev != current) {
            return reportError("Link inconsistency: current->next->prev does not point to current at address " +
                               std::to_string(current->startAddress) + ".");
        }

        // Invariants for adjacent blocks: continuity, ordering, and coalescing
        if (current->next != nullptr) {
            // Invariants 3 & 5: Continuity (no overlaps and no gaps: cur.start + cur.size == next.start)
            if (current->startAddress + current->size != current->next->startAddress) {
                return reportError("Discontinuity detected: block at [" +
                                   std::to_string(current->startAddress) + ", " +
                                   std::to_string(current->startAddress + current->size) +
                                   ") does not meet next block starting at " +
                                   std::to_string(current->next->startAddress) + ".");
            }

            // Invariant 4: Blocks must be sorted strictly ascending by start address
            if (current->startAddress >= current->next->startAddress) {
                return reportError("Blocks are not strictly in ascending address order.");
            }

            // Invariant 7: No two adjacent blocks can both be free (coalescing rule)
            if (current->isFree && current->next->isFree) {
                return reportError("Adjacent free blocks detected without coalescing at address " +
                                   std::to_string(current->startAddress) + " and " +
                                   std::to_string(current->next->startAddress) + ".");
            }
        }

        sumSize += current->size;
        lastVisited = current;
        current = current->next;
    }

    // Invariant 12d: Traversal from head must terminate at tail
    if (lastVisited != tail) {
        return reportError("List traversal from head did not terminate at the recorded tail.");
    }

    // Node count consistency
    if (visitedCount != layout_.getCount()) {
        return reportError("Block count mismatch: traversal visited " + std::to_string(visitedCount) +
                           " nodes, but list count is " + std::to_string(layout_.getCount()) + ".");
    }

    // Invariant 6: Sum of all block sizes must equal the total capacity
    if (sumSize != capacity_) {
        return reportError("Sum of block sizes (" + std::to_string(sumSize) +
                           ") does not equal configured capacity (" + std::to_string(capacity_) + ").");
    }

    // Invariant 11: Number of hash entries equals number of allocated blocks
    if (allocations_.getEntryCount() != allocatedCount) {
        return reportError("Hash entry count (" + std::to_string(allocations_.getEntryCount()) +
                           ") does not match allocated block count (" + std::to_string(allocatedCount) + ").");
    }

    // Cross-check: every entry in every bucket must point to an allocated block with matching ID
    for (int b = 0; b < allocations_.getBucketCount(); ++b) {
        HashEntry* entry = allocations_.getBucketHead(b);
        while (entry != nullptr) {
            if (entry->block == nullptr) {
                return reportError("Hash entry ID " + std::to_string(entry->allocationID) + " has null block pointer.");
            }
            if (entry->block->isFree) {
                return reportError("Hash entry ID " + std::to_string(entry->allocationID) + " points to a free block.");
            }
            if (entry->block->allocationID != entry->allocationID) {
                return reportError("Hash entry ID " + std::to_string(entry->allocationID) +
                                   " does not match block allocationID (" +
                                   std::to_string(entry->block->allocationID) + ").");
            }
            entry = entry->next;
        }
    }

    return true;
}

void MemoryManager::displayMemoryMap() const {
    if (!isInitialized_) {
        std::cout << "Memory has not been initialized yet.\n";
        return;
    }

    int idWidth = 2;
    int startWidth = 5;
    int endWidth = 4;
    int sizeWidth = 4;
    int statusWidth = 6;

    MemoryBlock* current = layout_.getHead();
    while (current != nullptr) {
        const int endAddress = current->startAddress + current->size;
        const std::string idText = current->isFree ? "-" : std::to_string(current->allocationID);
        const std::string startText = std::to_string(current->startAddress);
        const std::string endText = std::to_string(endAddress);
        const std::string sizeText = std::to_string(current->size);
        const std::string statusText = current->isFree ? "Free" : "Allocated";
        if (static_cast<int>(idText.size()) > idWidth) idWidth = static_cast<int>(idText.size());
        if (static_cast<int>(startText.size()) > startWidth) startWidth = static_cast<int>(startText.size());
        if (static_cast<int>(endText.size()) > endWidth) endWidth = static_cast<int>(endText.size());
        if (static_cast<int>(sizeText.size()) > sizeWidth) sizeWidth = static_cast<int>(sizeText.size());
        if (static_cast<int>(statusText.size()) > statusWidth) statusWidth = static_cast<int>(statusText.size());
        current = current->next;
    }

    const auto printBorder = [idWidth, startWidth, endWidth, sizeWidth, statusWidth]() {
        std::cout << '+' << std::string(static_cast<std::size_t>(idWidth + 2), '-')
                  << '+' << std::string(static_cast<std::size_t>(startWidth + 2), '-')
                  << '+' << std::string(static_cast<std::size_t>(endWidth + 2), '-')
                  << '+' << std::string(static_cast<std::size_t>(sizeWidth + 2), '-')
                  << '+' << std::string(static_cast<std::size_t>(statusWidth + 2), '-') << "+\n";
    };
    printBorder();
    std::cout << "| " << std::left << std::setw(idWidth) << "ID"
              << " | " << std::setw(startWidth) << "Start"
              << " | " << std::setw(endWidth) << "End*"
              << " | " << std::setw(sizeWidth) << "Size"
              << " | " << std::setw(statusWidth) << "Status" << " |\n";
    printBorder();

    current = layout_.getHead();
    while (current != nullptr) {
        const int endAddress = current->startAddress + current->size;
        const std::string idText = current->isFree ? "-" : std::to_string(current->allocationID);
        const std::string statusText = current->isFree ? "Free" : "Allocated";
        std::cout << "| " << std::left << std::setw(idWidth) << idText
                  << " | " << std::setw(startWidth) << current->startAddress
                  << " | " << std::setw(endWidth) << endAddress
                  << " | " << std::setw(sizeWidth) << current->size
                  << " | " << std::setw(statusWidth) << statusText << " |\n";
        current = current->next;
    }

    printBorder();
    std::cout << "*End is exclusive.\n";
}

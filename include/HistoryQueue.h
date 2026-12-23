#ifndef HISTORY_QUEUE_H
#define HISTORY_QUEUE_H

#include "MemoryBlock.h"

enum HistoryOperation {
    HISTORY_ALLOCATE,
    HISTORY_DEALLOCATE,
    HISTORY_COMPACT
};

enum HistoryOutcome {
    HISTORY_SUCCESS,
    HISTORY_INVALID_SIZE,
    HISTORY_INVALID_ID,
    HISTORY_NOT_INITIALIZED,
    HISTORY_DUPLICATE_ID,
    HISTORY_EXCEEDS_CAPACITY,
    HISTORY_INSUFFICIENT_FREE_MEMORY,
    HISTORY_EXTERNAL_FRAGMENTATION,
    HISTORY_UNKNOWN_ID
};

struct HistoryEntry {
    unsigned long sequenceNumber;
    HistoryOperation operation;
    int allocationID;
    int size;
    Strategy strategy;
    HistoryOutcome outcome;
    double fragmentationAfter;
    bool hasFreeMemory;

    HistoryEntry()
        : sequenceNumber(0), operation(HISTORY_ALLOCATE), allocationID(0), size(0),
          strategy(FIRST_FIT), outcome(HISTORY_SUCCESS), fragmentationAfter(0.0),
          hasFreeMemory(false) {}
};

class HistoryQueue {
public:
    static const int CAPACITY = 20;

    HistoryQueue();
    void clear();
    void record(const HistoryEntry& entry);
    int size() const;
    const HistoryEntry* at(int oldestFirstIndex) const;

private:
    HistoryEntry entries_[CAPACITY];
    int oldestIndex_;
    int count_;
    unsigned long nextSequence_;
};

#endif

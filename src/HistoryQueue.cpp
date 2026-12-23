#include "HistoryQueue.h"

HistoryQueue::HistoryQueue()
    : oldestIndex_(0), count_(0), nextSequence_(1) {}

void HistoryQueue::clear() {
    oldestIndex_ = 0;
    count_ = 0;
    nextSequence_ = 1;
}

void HistoryQueue::record(const HistoryEntry& entry) {
    int writeIndex;
    if (count_ < CAPACITY) {
        writeIndex = (oldestIndex_ + count_) % CAPACITY;
        ++count_;
    } else {
        writeIndex = oldestIndex_;
        oldestIndex_ = (oldestIndex_ + 1) % CAPACITY;
    }
    entries_[writeIndex] = entry;
    entries_[writeIndex].sequenceNumber = nextSequence_++;
}

int HistoryQueue::size() const {
    return count_;
}

const HistoryEntry* HistoryQueue::at(int oldestFirstIndex) const {
    if (oldestFirstIndex < 0 || oldestFirstIndex >= count_) {
        return nullptr;
    }
    return &entries_[(oldestIndex_ + oldestFirstIndex) % CAPACITY];
}

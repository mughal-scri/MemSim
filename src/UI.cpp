#include "UI.h"
#include <iostream>
#include <iomanip>
#include <string>
#include <sstream>

bool UI::plainMode_ = false;

void UI::configure(bool plainMode) {
    plainMode_ = plainMode;
}

bool UI::isPlainMode() {
    return plainMode_;
}

std::string UI::paint(const std::string& text, const char* ansiCode) {
    if (plainMode_) {
        return text;
    }
    return std::string(ansiCode) + text + "\033[0m";
}

std::string UI::success(const std::string& text) {
    return paint(std::string(plainMode_ ? "[OK] " : "✔ ") + text, "\033[32m");
}

std::string UI::warning(const std::string& text) {
    return paint(std::string(plainMode_ ? "[!] " : "▲ ") + text, "\033[33m");
}

std::string UI::failure(const std::string& text) {
    return paint(std::string(plainMode_ ? "[FAIL] " : "✘ ") + text, "\033[31m");
}

std::string UI::heading(const std::string& text) {
    return paint(text, "\033[1;36m");
}

static std::string blockGlyph(const MemoryBlock* block, bool plainMode, int colorIndex) {
    if (block->isFree) {
        return plainMode ? "." : std::string("\033[2m░\033[0m");
    }
    const char digit = static_cast<char>('0' + (block->allocationID % 10));
    if (plainMode) {
        return std::string(1, digit);
    }
    const char* colors[] = {"\033[34m", "\033[35m", "\033[36m"};
    return std::string(colors[colorIndex % 3]) + digit + "\033[0m";
}

std::string UI::renderMemoryBar(const MemoryManager& manager, bool* hiddenBlocks) {
    if (hiddenBlocks != nullptr) {
        *hiddenBlocks = false;
    }
    if (!manager.isInitialized() || manager.getLayout().getHead() == nullptr) {
        return std::string();
    }

    const int barWidth = 50;
    const int blockCount = manager.getLayout().getCount();
    const int capacity = manager.getCapacity();
    std::string bar;

    if (blockCount <= barWidth) {
        MemoryBlock* blocks[barWidth];
        int widths[barWidth];
        long long remainders[barWidth];
        bool awarded[barWidth];
        MemoryBlock* current = manager.getLayout().getHead();
        for (int i = 0; i < blockCount; ++i) {
            blocks[i] = current;
            widths[i] = 1;
            awarded[i] = false;
            current = current->next;
        }

        const int proportionalCells = barWidth - blockCount;
        int assigned = blockCount;
        for (int i = 0; i < blockCount; ++i) {
            const long long scaled = static_cast<long long>(proportionalCells) * blocks[i]->size;
            const int extra = static_cast<int>(scaled / capacity);
            widths[i] += extra;
            remainders[i] = scaled % capacity;
            assigned += extra;
        }
        while (assigned < barWidth) {
            int best = -1;
            for (int i = 0; i < blockCount; ++i) {
                if (!awarded[i] && (best < 0 || remainders[i] > remainders[best])) {
                    best = i;
                }
            }
            ++widths[best];
            awarded[best] = true;
            ++assigned;
        }

        int allocatedColorIndex = 0;
        for (int i = 0; i < blockCount; ++i) {
            const std::string glyph = blockGlyph(blocks[i], plainMode_, allocatedColorIndex);
            for (int cell = 0; cell < widths[i]; ++cell) {
                bar += glyph;
            }
            if (!blocks[i]->isFree) ++allocatedColorIndex;
        }
        return bar;
    }

    if (hiddenBlocks != nullptr) {
        *hiddenBlocks = true;
    }
    MemoryBlock* current = manager.getLayout().getHead();
    int allocatedColorIndex = 0;
    for (int cell = 0; cell < barWidth; ++cell) {
        const long long address = (static_cast<long long>(2 * cell + 1) * capacity) / (2 * barWidth);
        while (current->next != nullptr && address >= current->startAddress + current->size) {
            if (!current->isFree) ++allocatedColorIndex;
            current = current->next;
        }
        bar += blockGlyph(current, plainMode_, allocatedColorIndex);
    }
    return bar;
}

void UI::clearScreen() {
    if (!plainMode_) {
        std::cout << "\033[2J\033[H";
    }
}

std::string UI::fragmentationLabel(const MemoryStatistics& stats) {
    if (!stats.hasFreeMemory) return "N/A";
    if (stats.externalFragmentationPercent <= 0.0) return "NONE";
    if (stats.externalFragmentationPercent < 25.0) return "LOW";
    if (stats.externalFragmentationPercent < 50.0) return "MODERATE";
    return "HIGH";
}

std::string UI::percentBar(double percent) {
    if (percent < 0.0) percent = 0.0;
    if (percent > 100.0) percent = 100.0;
    const int filled = static_cast<int>((percent * 20.0 + 50.0) / 100.0);
    const std::string full = plainMode_ ? "#" : "█";
    const std::string empty = plainMode_ ? "." : "░";
    std::string result;
    for (int i = 0; i < filled; ++i) result += full;
    for (int i = filled; i < 20; ++i) result += empty;
    return result;
}

void UI::printHome(const MemoryManager& manager) {
    const std::string top = plainMode_ ? "+----------------------------------------------------------+"
                                      : "╭──────────────────────────────────────────────────────────╮";
    const std::string bottom = plainMode_ ? "+----------------------------------------------------------+"
                                         : "╰──────────────────────────────────────────────────────────╯";
    std::cout << top << "\n";
    std::cout << (plainMode_ ? "|  MemSim - Dynamic Memory Simulator                       |\n"
                             : "│  MemSim · Dynamic Memory Simulator                       │\n");
    if (manager.isInitialized()) {
        MemoryStatistics stats = manager.getStatistics();
        std::ostringstream status;
        status << "|  " << manager.getCurrentStrategyName() << " | " << stats.allocatedMemory
               << " / " << stats.totalMemory << " used | " << stats.freeBlockCount << " free blocks";
        std::string line = status.str();
        const std::size_t target = 60;
        if (line.size() < target - 2) line.append(target - 2 - line.size(), ' ');
        if (line.size() > target - 2) line = line.substr(0, target - 5) + "...";
        std::cout << (plainMode_ ? "| " : "│ ") << line.substr(2) << (plainMode_ ? " |\n" : " │\n");
        bool hidden = false;
        std::cout << "\n  " << renderMemoryBar(manager, &hidden) << "\n";
        if (hidden) std::cout << "  Small blocks are hidden in the proportional bar.\n";
    } else {
        std::cout << (plainMode_ ? "|  Not initialized                                           |\n"
                                 : "│  Not initialized                                           │\n");
        std::cout << "\n  No memory yet. Press 1 to start.\n";
    }
    std::cout << bottom << "\n\n"
              << "  Actions  [1] Initialize  [2] Allocate  [3] Free\n"
              << "  View     [4] Map         [5] Stats     [6] History\n"
              << "  Explore  [7] Compare     [8] Demo      [9] Strategy\n"
              << "            [10] Compact Memory                 [0] Exit\n";
    std::cout << "  > ";
}

void UI::printMap(const MemoryManager& manager) {
    std::cout << heading("MEMORY MAP") << "\n";
    if (manager.isInitialized()) {
        bool hidden = false;
        std::cout << "  " << renderMemoryBar(manager, &hidden) << "\n";
        if (hidden) std::cout << "  Small blocks are hidden in the proportional bar.\n";
    }
    manager.displayMemoryMap();
}

void UI::printStatistics(const MemoryManager& manager) {
    if (!manager.isInitialized()) {
        printMessage("Memory has not been initialized.", false);
        return;
    }
    const MemoryStatistics stats = manager.getStatistics();
    std::cout << heading("MEMORY STATISTICS") << "\n  " << renderMemoryBar(manager) << "\n";
    std::cout << "  Used           " << percentBar(stats.utilizationPercent) << "  "
              << std::fixed << std::setprecision(1) << stats.utilizationPercent << "%\n";
    std::cout << "  Fragmentation  ";
    if (stats.hasFreeMemory) {
        std::cout << percentBar(stats.externalFragmentationPercent) << "  "
                  << std::fixed << std::setprecision(1) << stats.externalFragmentationPercent << "%  ";
        const std::string label = fragmentationLabel(stats);
        if (label == "HIGH") std::cout << failure(label);
        else if (label == "MODERATE") std::cout << warning(label);
        else std::cout << success(label);
    } else {
        std::cout << "N/A";
    }
    std::cout << "\n  " << stats.allocatedMemory << " used | " << stats.freeMemory
              << " free | largest gap " << stats.largestFreeBlock << " | "
              << stats.freeBlockCount << " gaps\n";
}

static const char* historyOutcomeName(HistoryOutcome outcome) {
    switch (outcome) {
        case HISTORY_SUCCESS: return "OK";
        case HISTORY_INVALID_SIZE: return "invalid size";
        case HISTORY_INVALID_ID: return "invalid ID";
        case HISTORY_NOT_INITIALIZED: return "not initialized";
        case HISTORY_DUPLICATE_ID: return "duplicate ID";
        case HISTORY_EXCEEDS_CAPACITY: return "over capacity";
        case HISTORY_INSUFFICIENT_FREE_MEMORY: return "insufficient memory";
        case HISTORY_EXTERNAL_FRAGMENTATION: return "fragmentation";
        case HISTORY_UNKNOWN_ID: return "unknown ID";
    }
    return "unknown";
}

void UI::printHistory(const MemoryManager& manager) {
    const HistoryQueue& history = manager.getHistory();
    std::cout << heading("OPERATION HISTORY") << "\n";
    if (history.size() == 0) {
        std::cout << "  No operations recorded.\n";
        return;
    }
    std::cout << "  #   OP       ID      SIZE    STRATEGY     RESULT\n";
    for (int i = 0; i < history.size(); ++i) {
        const HistoryEntry* entry = history.at(i);
        const char* operationName = entry->operation == HISTORY_ALLOCATE ? "ALLOC" :
                                    (entry->operation == HISTORY_DEALLOCATE ? "FREE " : "COMPACT");
        std::cout << "  " << entry->sequenceNumber << "  "
                  << operationName << "    "
                  << entry->allocationID << "      " << entry->size << "       "
                  << MemoryManager::getStrategyName(entry->strategy) << "  "
                  << historyOutcomeName(entry->outcome) << "\n";
    }

    std::cout << "\n  Fragmentation trend (oldest to newest):\n  ";
    for (int i = 0; i < history.size(); ++i) {
        const HistoryEntry* entry = history.at(i);
        if (!entry->hasFreeMemory) {
            std::cout << "N/A ";
            continue;
        }
        int cells = static_cast<int>((entry->fragmentationAfter + 5.0) / 10.0);
        if (cells < 0) cells = 0;
        if (cells > 10) cells = 10;
        const char full = plainMode_ ? '#' : '*';
        const char empty = plainMode_ ? '.' : '.';
        for (int j = 0; j < cells; ++j) std::cout << full;
        for (int j = cells; j < 10; ++j) std::cout << empty;
        std::cout << ' ';
    }
    std::cout << "\n";
}

static std::string allocationProgress(const StrategySimResult& result, bool plainMode) {
    const int total = result.allocationAttempts;
    const int filled = total == 0 ? 0 : (7 * result.successfulAllocations) / total;
    const std::string full = plainMode ? "#" : "█";
    const std::string empty = plainMode ? "." : "░";
    std::string bar;
    for (int i = 0; i < filled; ++i) bar += full;
    for (int i = filled; i < 7; ++i) bar += empty;
    return bar;
}

static std::string failureSummary(const StrategySimResult& result) {
    const char* names[ALLOCATION_FAILURE_COUNT] = {
        "invalid size", "invalid ID", "not initialized", "duplicate ID",
        "over capacity", "insufficient memory", "fragmentation"
    };
    std::ostringstream summary;
    bool first = true;
    for (int i = 0; i < ALLOCATION_FAILURE_COUNT; ++i) {
        if (result.allocationFailureCounts[i] > 0) {
            if (!first) summary << ", ";
            summary << result.allocationFailureCounts[i] << ' ' << names[i];
            first = false;
        }
    }
    if (result.failedDeallocations > 0) {
        if (!first) summary << ", ";
        summary << result.failedDeallocations << " unknown ID";
        first = false;
    }
    if (first) summary << "none";
    return summary.str();
}

static void printWrappedFailures(const std::string& summary) {
    std::cout << "    Failures: ";
    std::size_t start = 0;
    std::size_t lineLength = 14;
    while (start < summary.size()) {
        std::size_t end = summary.find(", ", start);
        if (end == std::string::npos) end = summary.size();
        const std::size_t partLength = end - start;
        if (lineLength + partLength + (lineLength > 14 ? 2 : 0) > 78) {
            std::cout << "\n      ";
            lineLength = 6;
        }
        if (lineLength > 14) {
            std::cout << ", ";
            lineLength += 2;
        }
        std::cout << summary.substr(start, partLength);
        lineLength += partLength;
        start = end + (end < summary.size() ? 2 : 0);
    }
    std::cout << "\n";
}

void UI::printComparisonSummary(const ComparisonResults& results) {
    const StrategySimResult* strategies[3] = {
        &results.firstFit, &results.bestFit, &results.worstFit
    };
    std::cout << heading("COMPARISON: THIS WORKLOAD") << "\n"
              << "  Strategy   ALLOCATIONS OK   USED   SEARCH COST   FAILURES\n";
    for (int i = 0; i < 3; ++i) {
        const StrategySimResult& result = *strategies[i];
        std::cout << "  " << result.strategyName << "  " << allocationProgress(result, plainMode_)
                  << "  " << result.successfulAllocations << '/' << result.allocationAttempts
                  << "  " << std::fixed << std::setprecision(0) << result.utilizationPercent << "%"
                  << "  " << result.totalNodesInspected << " nodes\n";
        printWrappedFailures(failureSummary(result));
    }
    int best = results.firstFit.successfulAllocations;
    if (results.bestFit.successfulAllocations > best) best = results.bestFit.successfulAllocations;
    if (results.worstFit.successfulAllocations > best) best = results.worstFit.successfulAllocations;
    std::cout << "  Best for this workload: ";
    bool first = true;
    int winnerCount = 0;
    for (int i = 0; i < 3; ++i) {
        if (strategies[i]->successfulAllocations == best) {
            if (!first) std::cout << " = ";
            std::cout << strategies[i]->strategyName;
            first = false;
            ++winnerCount;
        }
    }
    if (winnerCount > 1) std::cout << " (tie)";
    std::cout << "\n  Detailed metrics are available on request.\n";
}

void UI::printChange(const std::string& title,
                     const std::string& beforeBar,
                     const MemoryStatistics& beforeStats,
                     const MemoryManager& manager) {
    const MemoryStatistics afterStats = manager.getStatistics();
    std::cout << success(title) << "\n\n";
    std::cout << "  BEFORE  " << (beforeBar.empty() ? "No memory" : beforeBar) << "\n";
    std::cout << "  AFTER   " << (manager.isInitialized() ? renderMemoryBar(manager) : "No memory") << "\n\n";
    std::cout << "  Free memory     " << beforeStats.freeMemory << " -> " << afterStats.freeMemory << "\n";
    std::cout << "  Largest block   " << beforeStats.largestFreeBlock << " -> " << afterStats.largestFreeBlock << "\n";
    std::cout << "  Fragmentation   ";
    if (beforeStats.hasFreeMemory) std::cout << std::fixed << std::setprecision(1) << beforeStats.externalFragmentationPercent << "%";
    else std::cout << "N/A";
    std::cout << " -> ";
    if (afterStats.hasFreeMemory) std::cout << std::fixed << std::setprecision(1) << afterStats.externalFragmentationPercent << "%";
    else std::cout << "N/A";
    std::cout << "  " << fragmentationLabel(afterStats) << "\n";
}

void UI::printCompaction(int movedBlocks,
                         const std::string& beforeBar,
                         const MemoryStatistics& beforeStats,
                         const MemoryManager& manager) {
    if (movedBlocks < 0) {
        printMessage("Memory is not initialized or its layout is invalid.", false);
        return;
    }
    const MemoryStatistics afterStats = manager.getStatistics();
    std::cout << success("COMPACTION COMPLETE") << "\n"
              << "  Allocated blocks moved: " << movedBlocks << "\n"
              << "  BEFORE " << beforeBar << "\n"
              << "  AFTER  " << renderMemoryBar(manager) << "\n"
              << "  Largest free block: " << beforeStats.largestFreeBlock
              << " -> " << afterStats.largestFreeBlock << "\n";
}

void UI::printAllocationFailure(const MemoryManager& manager,
                                int id,
                                int size,
                                AllocResult result) {
    const MemoryStatistics stats = manager.getStatistics();
    std::cout << failure("CANNOT ALLOCATE " + std::to_string(size) + " UNITS FOR ID " + std::to_string(id)) << "\n";
    std::cout << "  Why    " << MemoryManager::getAllocResultMessage(result) << "\n";
    std::cout << "  Type   " << MemoryManager::getAllocResultCode(result) << "\n";
    if (result == EXTERNAL_FRAGMENTATION) {
        std::cout << "  Try    At most " << stats.largestFreeBlock << " units, or free a neighbouring block.\n";
    } else if (result == INSUFFICIENT_FREE_MEMORY) {
        std::cout << "  Try    Free a block, or request at most " << stats.freeMemory << " units.\n";
    } else if (result == EXCEEDS_CAPACITY) {
        std::cout << "  Try    Request at most " << stats.totalMemory << " units.\n";
    } else if (result == DUPLICATE_ID) {
        std::cout << "  Try    Choose an ID that is not in use.\n";
    } else if (result == INVALID_ID) {
        std::cout << "  Try    Use a positive allocation ID.\n";
    } else if (result == INVALID_SIZE) {
        std::cout << "  Try    Use a positive whole-number size.\n";
    } else {
        std::cout << "  Try    Initialize memory first.\n";
    }
    std::cout << "  " << renderMemoryBar(manager) << "\n";
}

void UI::printFreeFailure(int id) {
    std::cout << failure("CANNOT FREE ID " + std::to_string(id)) << "\n"
              << "  Why    Allocation ID was not found or was already released.\n"
              << "  Try    Enter an ID shown as allocated in the map.\n";
}

void UI::printMessage(const std::string& message, bool isSuccess) {
    std::cout << (isSuccess ? success(message) : failure(message)) << "\n";
}

#ifndef UI_H
#define UI_H

#include "MemoryManager.h"
#include "Simulation.h"
#include <string>

class UI {
public:
    static void configure(bool plainMode);
    static bool isPlainMode();

    static std::string success(const std::string& text);
    static std::string warning(const std::string& text);
    static std::string failure(const std::string& text);
    static std::string heading(const std::string& text);

    static std::string renderMemoryBar(const MemoryManager& manager, bool* hiddenBlocks = nullptr);
    static void clearScreen();

    static void printHome(const MemoryManager& manager);
    static void printMap(const MemoryManager& manager);
    static void printStatistics(const MemoryManager& manager);
    static void printHistory(const MemoryManager& manager);
    static void printComparisonSummary(const ComparisonResults& results);
    static void printChange(const std::string& title,
                            const std::string& beforeBar,
                            const MemoryStatistics& beforeStats,
                            const MemoryManager& manager);
    static void printCompaction(int movedBlocks,
                                const std::string& beforeBar,
                                const MemoryStatistics& beforeStats,
                                const MemoryManager& manager);
    static void printAllocationFailure(const MemoryManager& manager,
                                       int id,
                                       int size,
                                       AllocResult result);
    static void printFreeFailure(int id);
    static void printMessage(const std::string& message, bool isSuccess);

private:
    static bool plainMode_;
    static std::string paint(const std::string& text, const char* ansiCode);
    static std::string fragmentationLabel(const MemoryStatistics& stats);
    static std::string percentBar(double percent);
};

#endif

#ifndef SIMULATION_H
#define SIMULATION_H

#include "MemoryManager.h"
#include <string>

enum SimulationOpType {
    SIM_ALLOC,
    SIM_DEALLOC
};

struct SimulationOp {
    SimulationOpType type;
    int id;
    int size; // 0 for DEALLOC
};

enum AllocationFailureIndex {
    FAILURE_INVALID_SIZE,
    FAILURE_INVALID_ID,
    FAILURE_NOT_INITIALIZED,
    FAILURE_DUPLICATE_ID,
    FAILURE_EXCEEDS_CAPACITY,
    FAILURE_INSUFFICIENT_MEMORY,
    FAILURE_EXTERNAL_FRAGMENTATION,
    ALLOCATION_FAILURE_COUNT
};

struct StrategySimResult {
    Strategy strategy;
    std::string strategyName;
    int totalOps;
    int successfulOps;
    int failedOps;
    int totalNodesInspected;
    int freeBlockCount;
    int largestFreeBlock;
    int totalFreeMemory;
    int allocatedMemory;
    int totalMemory;
    double utilizationPercent;
    double externalFragmentationPercent;
    bool hasFragmentation; // false if totalFreeMemory == 0
    long long durationMicroseconds;
    int allocationAttempts;
    int successfulAllocations;
    int allocationFailureCounts[ALLOCATION_FAILURE_COUNT];
    int failedDeallocations;

    StrategySimResult()
        : strategy(FIRST_FIT), strategyName(), totalOps(0), successfulOps(0), failedOps(0),
          totalNodesInspected(0), freeBlockCount(0), largestFreeBlock(0), totalFreeMemory(0),
          allocatedMemory(0), totalMemory(0), utilizationPercent(0.0),
          externalFragmentationPercent(0.0), hasFragmentation(false), durationMicroseconds(0),
          allocationAttempts(0), successfulAllocations(0), failedDeallocations(0) {
        for (int i = 0; i < ALLOCATION_FAILURE_COUNT; ++i) allocationFailureCounts[i] = 0;
    }
};

struct ComparisonResults {
    StrategySimResult firstFit;
    StrategySimResult bestFit;
    StrategySimResult worstFit;
};

class Simulation {
public:
    // Replay a sequence of operations on a fresh MemoryManager with the specified strategy.
    // Gathers performance metrics and invariant checks after every step.
    static StrategySimResult simulateStrategy(Strategy strategy,
                                              int capacity,
                                              const SimulationOp* ops,
                                              int opCount,
                                              bool verbose = false);

    // Run the standard reference workload (capacity 100, 6 operations)
    // with step-by-step reporting and side-by-side comparison.
    static void runReferenceSimulation(bool verbose = true);

    // Run comparison across FIRST_FIT, BEST_FIT, and WORST_FIT on fresh MemoryManager instances.
    static ComparisonResults compare(int capacity,
                                     const SimulationOp* ops,
                                     int opCount,
                                     bool verbose = false);
    static ComparisonResults runComparison(int capacity,
                                           const SimulationOp* ops,
                                           int opCount,
                                           bool verbose = false);

    // Print side-by-side comparison table across allocation strategies.
    static void printComparisonTable(const StrategySimResult& ff,
                                     const StrategySimResult& bf,
                                     const StrategySimResult& wf);
};

#endif // SIMULATION_H

#include "Simulation.h"
#include <iostream>
#include <iomanip>
#include <chrono>

static int failureIndexFor(AllocResult result) {
    switch (result) {
        case INVALID_SIZE: return FAILURE_INVALID_SIZE;
        case INVALID_ID: return FAILURE_INVALID_ID;
        case NOT_INITIALIZED: return FAILURE_NOT_INITIALIZED;
        case DUPLICATE_ID: return FAILURE_DUPLICATE_ID;
        case EXCEEDS_CAPACITY: return FAILURE_EXCEEDS_CAPACITY;
        case INSUFFICIENT_FREE_MEMORY: return FAILURE_INSUFFICIENT_MEMORY;
        case EXTERNAL_FRAGMENTATION: return FAILURE_EXTERNAL_FRAGMENTATION;
        case SUCCESS: break;
    }
    return -1;
}

StrategySimResult Simulation::simulateStrategy(Strategy strategy,
                                               int capacity,
                                               const SimulationOp* ops,
                                               int opCount,
                                               bool verbose) {
    StrategySimResult result;
    result.strategy = strategy;
    result.strategyName = (strategy == FIRST_FIT ? "First Fit" :
                          (strategy == BEST_FIT  ? "Best Fit"  : "Worst Fit"));
    result.totalOps = opCount;
    result.successfulOps = 0;
    result.failedOps = 0;
    result.totalNodesInspected = 0;

    // Always create a fresh MemoryManager per strategy for isolated comparison
    MemoryManager mgr;
    mgr.initialize(capacity);
    mgr.setStrategy(strategy);

    if (verbose) {
        std::cout << "\n========================================\n"
                  << "  Simulating Strategy: " << result.strategyName << "\n"
                  << "  Initial Capacity:    " << capacity << "\n"
                  << "========================================\n";
    }

    auto startTime = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < opCount; ++i) {
        const SimulationOp& op = ops[i];
        if (op.type == SIM_ALLOC) {
            ++result.allocationAttempts;
            int inspected = 0;
            AllocResult allocRes = mgr.allocate(op.id, op.size, &inspected);
            result.totalNodesInspected += inspected;

            if (allocRes == SUCCESS) {
                result.successfulOps++;
                ++result.successfulAllocations;
                if (verbose) {
                    std::cout << "Step " << (i + 1) << ": ALLOC ID=" << op.id
                              << " Size=" << op.size
                              << " -> SUCCESS (Inspected: " << inspected << ")\n";
                }
            } else {
                result.failedOps++;
                const int failureIndex = failureIndexFor(allocRes);
                if (failureIndex >= 0) ++result.allocationFailureCounts[failureIndex];
                if (verbose) {
                    std::cout << "Step " << (i + 1) << ": ALLOC ID=" << op.id
                              << " Size=" << op.size
                              << " -> FAILED: " << MemoryManager::getAllocResultMessage(allocRes)
                              << " (Inspected: " << inspected << ")\n";
                }
            }
        } else if (op.type == SIM_DEALLOC) {
            bool deallocRes = mgr.deallocate(op.id);
            if (deallocRes) {
                result.successfulOps++;
                if (verbose) {
                    std::cout << "Step " << (i + 1) << ": DEALLOC ID=" << op.id
                              << " -> SUCCESS (Coalesced)\n";
                }
            } else {
                result.failedOps++;
                ++result.failedDeallocations;
                if (verbose) {
                    std::cout << "Step " << (i + 1) << ": DEALLOC ID=" << op.id
                              << " -> FAILED (ID not found)\n";
                }
            }
        }

        // Validate memory invariants after each mutation
        std::string err;
        if (mgr.isInitialized() && !mgr.validateMemory(&err)) {
            std::cerr << "CRITICAL: Memory invariant violated during simulation: " << err << "\n";
        }

        if (verbose) {
            mgr.displayMemoryMap();
        }
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    result.durationMicroseconds = std::chrono::duration_cast<std::chrono::microseconds>(endTime - startTime).count();

    MemoryStatistics stats = mgr.getStatistics();
    result.freeBlockCount = stats.freeBlockCount;
    result.largestFreeBlock = stats.largestFreeBlock;
    result.totalFreeMemory = stats.freeMemory;
    result.allocatedMemory = stats.allocatedMemory;
    result.totalMemory = stats.totalMemory;
    result.utilizationPercent = stats.utilizationPercent;
    result.externalFragmentationPercent = stats.externalFragmentationPercent;
    result.hasFragmentation = stats.hasFreeMemory;

    return result;
}

void Simulation::printComparisonTable(const StrategySimResult& ff,
                                     const StrategySimResult& bf,
                                     const StrategySimResult& wf) {
    const int colMetricWidth = 28;
    const int colValWidth = 11;

    auto printBorder = [&]() {
        std::cout << "+" << std::string(colMetricWidth + 2, '-')
                  << "+" << std::string(colValWidth + 2, '-')
                  << "+" << std::string(colValWidth + 2, '-')
                  << "+" << std::string(colValWidth + 2, '-')
                  << "+\n";
    };

    std::cout << "\n";
    printBorder();
    std::cout << "| " << std::left << std::setw(colMetricWidth) << "Metric"
              << " | " << std::left << std::setw(colValWidth) << "First Fit"
              << " | " << std::left << std::setw(colValWidth) << "Best Fit"
              << " | " << std::left << std::setw(colValWidth) << "Worst Fit"
              << " |\n";
    printBorder();

    auto printRowInt = [&](const std::string& metric, int valFF, int valBF, int valWF) {
        std::cout << "| " << std::left << std::setw(colMetricWidth) << metric
                  << " | " << std::right << std::setw(colValWidth) << valFF
                  << " | " << std::right << std::setw(colValWidth) << valBF
                  << " | " << std::right << std::setw(colValWidth) << valWF
                  << " |\n";
    };

    auto printRowPercent = [&](const std::string& metric, double valFF, double valBF, double valWF) {
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "| " << std::left << std::setw(colMetricWidth) << metric
                  << " | " << std::right << std::setw(colValWidth - 1) << valFF << "%"
                  << " | " << std::right << std::setw(colValWidth - 1) << valBF << "%"
                  << " | " << std::right << std::setw(colValWidth - 1) << valWF << "%"
                  << " |\n";
    };

    printRowInt("Ops requested", ff.totalOps, bf.totalOps, wf.totalOps);
    printRowInt("Ops successful", ff.successfulOps, bf.successfulOps, wf.successfulOps);
    printRowInt("Allocations successful", ff.successfulAllocations, bf.successfulAllocations, wf.successfulAllocations);
    printRowInt("Ops failed", ff.failedOps, bf.failedOps, wf.failedOps);
    printRowInt("Frees failed: unknown ID", ff.failedDeallocations, bf.failedDeallocations, wf.failedDeallocations);
    const char* failureNames[ALLOCATION_FAILURE_COUNT] = {
        "Alloc fail: size", "Alloc fail: ID", "Alloc fail: not init", "Alloc fail: duplicate",
        "Alloc fail: over cap", "Alloc fail: insufficient", "Alloc fail: fragmentation"
    };
    for (int i = 0; i < ALLOCATION_FAILURE_COUNT; ++i) {
        printRowInt(failureNames[i],
                    ff.allocationFailureCounts[i], bf.allocationFailureCounts[i],
                    wf.allocationFailureCounts[i]);
    }
    printRowInt("Search cost: nodes", ff.totalNodesInspected, bf.totalNodesInspected, wf.totalNodesInspected);
    printRowInt("Allocated memory", ff.allocatedMemory, bf.allocatedMemory, wf.allocatedMemory);
    printRowInt("Total free memory", ff.totalFreeMemory, bf.totalFreeMemory, wf.totalFreeMemory);
    printRowInt("Free-block count", ff.freeBlockCount, bf.freeBlockCount, wf.freeBlockCount);
    printRowInt("Largest free block", ff.largestFreeBlock, bf.largestFreeBlock, wf.largestFreeBlock);
    printRowPercent("Memory Utilization", ff.utilizationPercent, bf.utilizationPercent, wf.utilizationPercent);

    // External fragmentation row
    std::cout << "| " << std::left << std::setw(colMetricWidth) << "External fragmentation";
    if (ff.hasFragmentation) {
        std::cout << " | " << std::right << std::setw(colValWidth - 1) << std::fixed << std::setprecision(2) << ff.externalFragmentationPercent << "%";
    } else {
        std::cout << " | " << std::right << std::setw(colValWidth) << "N/A";
    }
    if (bf.hasFragmentation) {
        std::cout << " | " << std::right << std::setw(colValWidth - 1) << std::fixed << std::setprecision(2) << bf.externalFragmentationPercent << "%";
    } else {
        std::cout << " | " << std::right << std::setw(colValWidth) << "N/A";
    }
    if (wf.hasFragmentation) {
        std::cout << " | " << std::right << std::setw(colValWidth - 1) << std::fixed << std::setprecision(2) << wf.externalFragmentationPercent << "%";
    } else {
        std::cout << " | " << std::right << std::setw(colValWidth) << "N/A";
    }
    std::cout << " |\n";

    // Optional execution time row (supplementary)
    std::cout << "| " << std::left << std::setw(colMetricWidth) << "Execution time (us)*"
              << " | " << std::right << std::setw(colValWidth - 3) << ff.durationMicroseconds << " us"
              << " | " << std::right << std::setw(colValWidth - 3) << bf.durationMicroseconds << " us"
              << " | " << std::right << std::setw(colValWidth - 3) << wf.durationMicroseconds << " us"
              << " |\n";

    printBorder();
    std::cout << "*Execution time is supplementary (micro-benchmarks on small workloads are subject to OS jitter).\n";
}

ComparisonResults Simulation::compare(int capacity,
                                      const SimulationOp* ops,
                                      int opCount,
                                      bool verbose) {
    ComparisonResults results;
    results.firstFit = simulateStrategy(FIRST_FIT, capacity, ops, opCount, verbose);
    results.bestFit = simulateStrategy(BEST_FIT, capacity, ops, opCount, verbose);
    results.worstFit = simulateStrategy(WORST_FIT, capacity, ops, opCount, verbose);
    return results;
}

ComparisonResults Simulation::runComparison(int capacity,
                                            const SimulationOp* ops,
                                            int opCount,
                                            bool verbose) {
    std::cout << "\n==========================================================\n"
              << "        ALGORITHM COMPARISON ACROSS STRATEGIES            \n"
              << "==========================================================\n";
    const ComparisonResults results = compare(capacity, ops, opCount, verbose);
    std::cout << "\n================ Final Comparison Summary ================\n";
    printComparisonTable(results.firstFit, results.bestFit, results.worstFit);
    return results;
}

void Simulation::runReferenceSimulation(bool verbose) {
    std::cout << "\n==========================================================\n"
              << "          AUTOMATIC ACADEMIC REFERENCE SIMULATION         \n"
              << "  Workload (Capacity 100):                                \n"
              << "    1. ALLOC ID 1, Size 20                                \n"
              << "    2. ALLOC ID 2, Size 15                                \n"
              << "    3. ALLOC ID 3, Size 25                                \n"
              << "    4. DEALLOC ID 2                                       \n"
              << "    5. ALLOC ID 4, Size 10                                \n"
              << "    6. ALLOC ID 5, Size 30                                \n"
              << "==========================================================\n";

    const int REF_OP_COUNT = 6;
    SimulationOp refOps[REF_OP_COUNT] = {
        { SIM_ALLOC, 1, 20 },
        { SIM_ALLOC, 2, 15 },
        { SIM_ALLOC, 3, 25 },
        { SIM_DEALLOC, 2, 0 },
        { SIM_ALLOC, 4, 10 },
        { SIM_ALLOC, 5, 30 }
    };

    runComparison(100, refOps, REF_OP_COUNT, verbose);
}

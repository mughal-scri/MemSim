#include "MemoryManager.h"
#include "Simulation.h"
#include "Input.h"
#include "UI.h"
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

static void reportInvariantStatus(const MemoryManager& manager) {
    if (!manager.isInitialized()) return;
    std::string error;
    if (!manager.validateMemory(&error)) {
        UI::printMessage("INVARIANT FAILURE: " + error, false);
    }
}

static void reportEndOfInput() {
    std::cout << "\nEnd of input. Exiting MemSim.\n";
}

static bool continueAfterScreen() {
    std::string line;
    if (Input::readLine(line, "\nPress Enter to continue...") == INPUT_END) {
        reportEndOfInput();
        return false;
    }
    std::cout << "\n";
    UI::clearScreen();
    return true;
}

static InputResult readIntOrShowError(int& value, const std::string& prompt, const std::string& error) {
    const InputResult result = Input::readInt(value, prompt);
    if (result != INPUT_END) std::cout << "\n";
    if (result == INPUT_END) return INPUT_END;
    if (result == INPUT_INVALID) {
        UI::printMessage(error, false);
    }
    return result;
}

enum CustomWorkloadResult {
    CUSTOM_WORKLOAD_READY,
    CUSTOM_WORKLOAD_CANCELLED,
    CUSTOM_WORKLOAD_END
};

static CustomWorkloadResult readCustomWorkload(int& capacity, SimulationOp* operations, int& count) {
    count = 0;
    while (true) {
        const InputResult result = Input::readInt(capacity, "Capacity (positive integer): ");
        if (result == INPUT_END) return CUSTOM_WORKLOAD_END;
        std::cout << "\n";
        if (result == INPUT_OK && capacity > 0) break;
        UI::printMessage("Capacity must be a positive whole number.", false);
    }

    std::cout << "Enter A <id> <size> or F <id>; type run or cancel.\n";
    while (true) {
        std::string line;
        if (Input::readLine(line, "> ") == INPUT_END) return CUSTOM_WORKLOAD_END;
        std::cout << "\n";
        if (line == "run") return CUSTOM_WORKLOAD_READY;
        if (line == "cancel") return CUSTOM_WORKLOAD_CANCELLED;

        std::istringstream parser(line);
        char operation = '\0';
        int id = 0;
        int size = 0;
        std::string extra;
        bool valid = static_cast<bool>(parser >> operation >> id);
        if (valid && operation == 'A') {
            valid = static_cast<bool>(parser >> size) && !(parser >> extra);
            if (valid && count < 50) operations[count++] = SimulationOp{SIM_ALLOC, id, size};
        } else if (valid && operation == 'F') {
            valid = !(parser >> extra);
            if (valid && count < 50) operations[count++] = SimulationOp{SIM_DEALLOC, id, 0};
        } else {
            valid = false;
        }
        if (!valid) {
            UI::printMessage("Invalid operation. Use A <id> <size> or F <id>.", false);
        } else if (count == 50 && operation == 'A') {
            // The entry was accepted as the fiftieth operation; further entries are rejected below.
            UI::printMessage("Workload contains 50 operations; type run or cancel to continue.", false);
        } else if (count == 50 && operation == 'F') {
            UI::printMessage("Workload contains 50 operations; type run or cancel to continue.", false);
        }
        if (count >= 50) {
            while (true) {
                std::string finalLine;
                if (Input::readLine(finalLine, "50-operation limit; type run or cancel: ") == INPUT_END) {
                    return CUSTOM_WORKLOAD_END;
                }
                std::cout << "\n";
                if (finalLine == "run") return CUSTOM_WORKLOAD_READY;
                if (finalLine == "cancel") return CUSTOM_WORKLOAD_CANCELLED;
                UI::printMessage("The operation limit has been reached.", false);
            }
        }
    }
}

static bool showComparison(const ComparisonResults& results) {
    UI::printComparisonSummary(results);
    std::string details;
    if (Input::readLine(details, "Show detailed metrics? (y/n): ") == INPUT_END) return false;
    std::cout << "\n";
    if (details == "y" || details == "Y" || details == "yes" || details == "YES") {
        Simulation::printComparisonTable(results.firstFit, results.bestFit, results.worstFit);
    }
    return true;
}

static bool runStepThroughDemo(Strategy strategy) {
    const SimulationOp workload[6] = {
        {SIM_ALLOC, 1, 20}, {SIM_ALLOC, 2, 15}, {SIM_ALLOC, 3, 25},
        {SIM_DEALLOC, 2, 0}, {SIM_ALLOC, 4, 10}, {SIM_ALLOC, 5, 30}
    };
    MemoryManager demo;
    if (!demo.initialize(100)) return true;
    demo.setStrategy(strategy);
    std::cout << UI::heading(std::string("STEP-THROUGH DEMO: ") + demo.getCurrentStrategyName()) << "\n";
    bool skip = false;

    for (int i = 0; i < 6 && !skip; ++i) {
        const SimulationOp& operation = workload[i];
        const std::string beforeBar = UI::renderMemoryBar(demo);
        const MemoryStatistics beforeStats = demo.getStatistics();
        if (operation.type == SIM_ALLOC) {
            const AllocResult result = demo.allocate(operation.id, operation.size);
            reportInvariantStatus(demo);
            if (result == SUCCESS) {
                UI::printChange("STEP " + std::to_string(i + 1) + ": ALLOCATED ID " +
                                std::to_string(operation.id), beforeBar, beforeStats, demo);
            } else {
                UI::printAllocationFailure(demo, operation.id, operation.size, result);
            }
        } else {
            if (demo.deallocate(operation.id)) {
                reportInvariantStatus(demo);
                UI::printChange("STEP " + std::to_string(i + 1) + ": FREED ID " +
                                std::to_string(operation.id), beforeBar, beforeStats, demo);
            } else {
                reportInvariantStatus(demo);
                UI::printFreeFailure(operation.id);
            }
        }

        while (true) {
            std::string response;
            if (Input::readLine(response, "Press Enter for next step, or s to skip to comparison: ") == INPUT_END) {
                return false;
            }
            std::cout << "\n";
            if (response.empty()) {
                UI::clearScreen();
                break;
            }
            if (response == "s" || response == "S") {
                skip = true;
                UI::clearScreen();
                break;
            }
            UI::printMessage("Press Enter to continue or type s to skip.", false);
        }
    }

    const ComparisonResults results = Simulation::compare(100, workload, 6, false);
    UI::printComparisonSummary(results);
    std::string details;
    if (Input::readLine(details, "Show detailed metrics? (y/n): ") == INPUT_END) return false;
    std::cout << "\n";
    if (details == "y" || details == "Y" || details == "yes" || details == "YES") {
        Simulation::printComparisonTable(results.firstFit, results.bestFit, results.worstFit);
    }
    return true;
}

int main(int argc, char* argv[]) {
    MemoryManager manager;
    bool plainMode = std::getenv("NO_COLOR") != nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--plain") plainMode = true;
    }
    UI::configure(plainMode);

    while (true) {
        UI::printHome(manager);
        int choice = -1;
        const InputResult menuResult = Input::readInt(choice, "");
        if (menuResult == INPUT_END) {
            std::cout << "\nEnd of input. Exiting MemSim.\n";
            break;
        }
        if (menuResult == INPUT_INVALID) {
            UI::printMessage("Enter a whole-number menu choice.", false);
            if (!continueAfterScreen()) break;
            continue;
        }
        if (choice == 0) {
            std::cout << "Exiting MemSim. Goodbye!\n";
            break;
        }

        switch (choice) {
            case 1: {
                if (manager.isInitialized()) {
                    std::string confirm;
                    if (Input::readLine(confirm, "Reset and discard existing allocations? (y/n): ") == INPUT_END) {
                        reportEndOfInput();
                        return 0;
                    }
                    std::cout << "\n";
                    for (std::size_t i = 0; i < confirm.size(); ++i) {
                        if (confirm[i] >= 'A' && confirm[i] <= 'Z') confirm[i] = static_cast<char>(confirm[i] - 'A' + 'a');
                    }
                    if (confirm != "y" && confirm != "yes") {
                        UI::printMessage("Reset canceled.", false);
                        break;
                    }
                }
                int capacity = 0;
                const InputResult result = Input::readInt(capacity, "Enter total memory capacity: ");
                if (result == INPUT_END) { reportEndOfInput(); return 0; }
                std::cout << "\n";
                if (result == INPUT_INVALID || capacity <= 0) {
                    UI::printMessage("Capacity must be a positive whole number.", false);
                    break;
                }
                const std::string beforeBar = UI::renderMemoryBar(manager);
                const MemoryStatistics beforeStats = manager.getStatistics();
                if (manager.initialize(capacity)) {
                    UI::printChange("INITIALIZED MEMORY: " + std::to_string(capacity) + " UNITS",
                                    beforeBar, beforeStats, manager);
                } else {
                    UI::printMessage("Could not initialize memory.", false);
                }
                break;
            }
            case 2: {
                int id = 0;
                const InputResult idResult = readIntOrShowError(id, "Enter Allocation ID: ", "Enter a whole-number ID.");
                if (idResult == INPUT_END) { reportEndOfInput(); return 0; }
                if (idResult == INPUT_INVALID) break;
                int size = 0;
                const InputResult sizeResult = readIntOrShowError(size, "Enter size to allocate: ", "Enter a whole-number size.");
                if (sizeResult == INPUT_END) { reportEndOfInput(); return 0; }
                if (sizeResult == INPUT_INVALID) break;
                const std::string beforeBar = UI::renderMemoryBar(manager);
                const MemoryStatistics beforeStats = manager.getStatistics();
                int inspected = 0;
                const AllocResult result = manager.allocate(id, size, &inspected);
                reportInvariantStatus(manager);
                if (result == SUCCESS) {
                    UI::printChange("ALLOCATED ID " + std::to_string(id) + " (" + std::to_string(size) + " units)",
                                    beforeBar, beforeStats, manager);
                } else {
                    UI::printAllocationFailure(manager, id, size, result);
                }
                break;
            }
            case 3: {
                int id = 0;
                const InputResult idResult = readIntOrShowError(id, "Enter Allocation ID to free: ", "Enter a whole-number ID.");
                if (idResult == INPUT_END) { reportEndOfInput(); return 0; }
                if (idResult == INPUT_INVALID) break;
                const std::string beforeBar = UI::renderMemoryBar(manager);
                const MemoryStatistics beforeStats = manager.getStatistics();
                if (manager.deallocate(id)) {
                    reportInvariantStatus(manager);
                    UI::printChange("FREED ID " + std::to_string(id), beforeBar, beforeStats, manager);
                } else {
                    reportInvariantStatus(manager);
                    UI::printFreeFailure(id);
                }
                break;
            }
            case 4:
                UI::printMap(manager);
                break;
            case 5:
                UI::printStatistics(manager);
                break;
            case 6:
                UI::printHistory(manager);
                break;
            case 7: {
                std::cout << "Compare workload: [1] Reference [2] Fragmentation stress\n"
                          << "                 [3] Strategy difference [4] Custom\n  > ";
                int workload = 0;
                const InputResult result = Input::readInt(workload, "");
                if (result == INPUT_END) { reportEndOfInput(); return 0; }
                std::cout << "\n";
                if (result == INPUT_INVALID || workload < 1 || workload > 4) {
                    UI::printMessage("Choose workload 1, 2, 3, or 4.", false);
                    break;
                }
                SimulationOp operations[50];
                int capacity = 100;
                int operationCount = 0;
                if (workload == 1) {
                    const SimulationOp reference[6] = {{SIM_ALLOC, 1, 20}, {SIM_ALLOC, 2, 15},
                        {SIM_ALLOC, 3, 25}, {SIM_DEALLOC, 2, 0}, {SIM_ALLOC, 4, 10}, {SIM_ALLOC, 5, 30}};
                    operationCount = 6;
                    for (int i = 0; i < operationCount; ++i) operations[i] = reference[i];
                } else if (workload == 2) {
                    const SimulationOp stress[8] = {{SIM_ALLOC, 1, 20}, {SIM_ALLOC, 2, 20},
                        {SIM_ALLOC, 3, 20}, {SIM_ALLOC, 4, 20}, {SIM_ALLOC, 5, 20},
                        {SIM_DEALLOC, 2, 0}, {SIM_DEALLOC, 4, 0}, {SIM_ALLOC, 6, 30}};
                    operationCount = 8;
                    for (int i = 0; i < operationCount; ++i) operations[i] = stress[i];
                } else if (workload == 3) {
                    const SimulationOp strategyDifference[9] = {
                        {SIM_ALLOC, 1, 30}, {SIM_ALLOC, 2, 10}, {SIM_ALLOC, 3, 20},
                        {SIM_ALLOC, 4, 10}, {SIM_ALLOC, 5, 30}, {SIM_DEALLOC, 1, 0},
                        {SIM_DEALLOC, 3, 0}, {SIM_ALLOC, 6, 15}, {SIM_ALLOC, 7, 25}
                    };
                    operationCount = 9;
                    for (int i = 0; i < operationCount; ++i) operations[i] = strategyDifference[i];
                } else {
                    const CustomWorkloadResult customResult = readCustomWorkload(capacity, operations, operationCount);
                    if (customResult == CUSTOM_WORKLOAD_END) { reportEndOfInput(); return 0; }
                    if (customResult == CUSTOM_WORKLOAD_CANCELLED) {
                        UI::printMessage("Custom workload canceled.", false);
                        break;
                    }
                }
                const ComparisonResults results = Simulation::compare(capacity, operations, operationCount, false);
                if (!showComparison(results)) { reportEndOfInput(); return 0; }
                break;
            }
            case 8:
                if (!runStepThroughDemo(manager.getStrategy())) { reportEndOfInput(); return 0; }
                break;
            case 9: {
                std::cout << "Strategy: [1] First Fit [2] Best Fit [3] Worst Fit\n  > ";
                int strategy = 0;
                const InputResult result = Input::readInt(strategy, "");
                if (result == INPUT_END) { reportEndOfInput(); return 0; }
                std::cout << "\n";
                if (result == INPUT_INVALID || strategy < 1 || strategy > 3) {
                    UI::printMessage("Choose strategy 1, 2, or 3.", false);
                    break;
                }
                manager.setStrategy(strategy == 1 ? FIRST_FIT : (strategy == 2 ? BEST_FIT : WORST_FIT));
                UI::printMessage("Strategy set to " + std::string(manager.getCurrentStrategyName()) + ".", true);
                break;
            }
            case 10: {
                const std::string beforeBar = UI::renderMemoryBar(manager);
                const MemoryStatistics beforeStats = manager.getStatistics();
                const int movedBlocks = manager.compact();
                if (movedBlocks >= 0) reportInvariantStatus(manager);
                UI::printCompaction(movedBlocks, beforeBar, beforeStats, manager);
                break;
            }
            default:
                UI::printMessage("Choose a menu option from 0 to 10.", false);
                break;
        }

        if (!continueAfterScreen()) break;
    }
    return 0;
}

#include "MemoryManager.h"
#include "HashTable.h"
#include "Simulation.h"
#include "UI.h"
#include "HistoryQueue.h"
#include <iostream>
#include <string>
#include <cmath>
#include <sstream>

static int gFailures = 0;
static int gChecks = 0;

#define CHECK(cond) do { \
    ++gChecks; \
    if (!(cond)) { \
        std::cout << "FAIL: " #cond " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
        ++gFailures; \
    } \
} while (0)

#define CHECK_NEAR(val, exp, eps) do { \
    ++gChecks; \
    if (std::abs((val) - (exp)) > (eps)) { \
        std::cout << "FAIL: " #val " (" << (val) << ") != " #exp " (" << (exp) << ") at " << __LINE__ << "\n"; \
        ++gFailures; \
    } \
} while (0)

// Helper function to verify bidirectional link consistency on any DoublyLinkedList
static void verifyListIntegrity(const DoublyLinkedList& list) {
    if (list.isEmpty()) {
        CHECK(list.getHead() == nullptr);
        CHECK(list.getTail() == nullptr);
        CHECK(list.getCount() == 0);
        return;
    }

    CHECK(list.getHead() != nullptr);
    CHECK(list.getTail() != nullptr);
    CHECK(list.getHead()->prev == nullptr);
    CHECK(list.getTail()->next == nullptr);

    int forwardCount = 0;
    MemoryBlock* cur = list.getHead();
    MemoryBlock* last = nullptr;
    while (cur != nullptr) {
        forwardCount++;
        if (cur->prev != nullptr) {
            CHECK(cur->prev->next == cur);
        }
        if (cur->next != nullptr) {
            CHECK(cur->next->prev == cur);
        }
        last = cur;
        cur = cur->next;
    }
    CHECK(forwardCount == list.getCount());
    CHECK(last == list.getTail());

    // Backward traversal
    int backwardCount = 0;
    cur = list.getTail();
    last = nullptr;
    while (cur != nullptr) {
        backwardCount++;
        last = cur;
        cur = cur->prev;
    }
    CHECK(backwardCount == list.getCount());
    CHECK(last == list.getHead());
}

// ==================== Foundation Tests ====================

void testMemoryBlockDefaults() {
    std::cout << "[Test] MemoryBlock Defaults\n";
    MemoryBlock block;
    CHECK(block.startAddress == 0);
    CHECK(block.size == 0);
    CHECK(block.isFree == true);
    CHECK(block.allocationID == FREE_ID);
    CHECK(block.prev == nullptr);
    CHECK(block.next == nullptr);

    MemoryBlock customBlock(10, 25, false, 101);
    CHECK(customBlock.startAddress == 10);
    CHECK(customBlock.size == 25);
    CHECK(customBlock.isFree == false);
    CHECK(customBlock.allocationID == 101);
    CHECK(customBlock.prev == nullptr);
    CHECK(customBlock.next == nullptr);
}

void testDoublyLinkedListInitAndClear() {
    std::cout << "[Test] DoublyLinkedList init and clear\n";
    DoublyLinkedList list;
    CHECK(list.isEmpty());
    CHECK(list.getCount() == 0);
    CHECK(list.getHead() == nullptr);
    CHECK(list.getTail() == nullptr);

    // Initializing with non-positive capacity should remain empty
    list.init(0);
    CHECK(list.isEmpty());
    list.init(-10);
    CHECK(list.isEmpty());

    // Initialize with positive capacity
    list.init(100);
    CHECK(!list.isEmpty());
    CHECK(list.getCount() == 1);
    CHECK(list.getHead() != nullptr);
    CHECK(list.getTail() != nullptr);
    CHECK(list.getHead() == list.getTail());

    MemoryBlock* node = list.getHead();
    CHECK(node->startAddress == 0);
    CHECK(node->size == 100);
    CHECK(node->isFree == true);
    CHECK(node->allocationID == FREE_ID);
    CHECK(node->prev == nullptr);
    CHECK(node->next == nullptr);

    verifyListIntegrity(list);

    // Clear list
    list.clear();
    CHECK(list.isEmpty());
    CHECK(list.getCount() == 0);
    CHECK(list.getHead() == nullptr);
    CHECK(list.getTail() == nullptr);

    verifyListIntegrity(list);
}

void testMemoryManagerInitialize() {
    std::cout << "[Test] Initialize capacity 100\n";
    MemoryManager mgr;
    CHECK(!mgr.isInitialized());
    CHECK(mgr.getCapacity() == 0);

    // Reject non-positive capacities
    CHECK(!mgr.initialize(0));
    CHECK(!mgr.isInitialized());
    CHECK(!mgr.initialize(-50));
    CHECK(!mgr.isInitialized());

    // Valid initialization
    CHECK(mgr.initialize(100));
    CHECK(mgr.isInitialized());
    CHECK(mgr.getCapacity() == 100);

    const DoublyLinkedList& layout = mgr.getLayout();
    CHECK(layout.getCount() == 1);
    CHECK(!layout.isEmpty());

    MemoryBlock* head = layout.getHead();
    CHECK(head != nullptr);
    CHECK(head->startAddress == 0);
    CHECK(head->size == 100);
    CHECK(head->isFree == true);
    CHECK(head->allocationID == FREE_ID);
    // Address convention: end = start + size = 100 (exclusive)
    CHECK(head->startAddress + head->size == 100);
    CHECK(head->prev == nullptr);
    CHECK(head->next == nullptr);

    verifyListIntegrity(layout);
}

void testMemoryManagerResetAndReinit() {
    std::cout << "[Test] MemoryManager reset and re-initialization\n";
    MemoryManager mgr;
    mgr.initialize(50);
    CHECK(mgr.isInitialized());
    CHECK(mgr.getCapacity() == 50);

    // Reset
    mgr.reset();
    CHECK(!mgr.isInitialized());
    CHECK(mgr.getCapacity() == 0);
    CHECK(mgr.getLayout().isEmpty());

    // Re-initialize with different capacity
    CHECK(mgr.initialize(250));
    CHECK(mgr.isInitialized());
    CHECK(mgr.getCapacity() == 250);
    CHECK(mgr.getLayout().getCount() == 1);
    CHECK(mgr.getLayout().getHead()->size == 250);

    verifyListIntegrity(mgr.getLayout());
}

void testMemoryMapLargeValuesStayAligned() {
    std::cout << "[Test] Memory map aligns capacity 2000000 and ID 100000\n";
    MemoryManager manager;
    CHECK(manager.initialize(2000000));
    CHECK(manager.allocate(100000, 1999999) == SUCCESS);
    CHECK(manager.validateMemory());

    std::ostringstream captured;
    std::streambuf* oldOutput = std::cout.rdbuf(captured.rdbuf());
    manager.displayMemoryMap();
    std::cout.rdbuf(oldOutput);

    const std::string output = captured.str();
    CHECK(output.find("100000") != std::string::npos);
    CHECK(output.find("2000000") != std::string::npos);

    std::istringstream lines(output);
    std::string line;
    std::size_t tableWidth = 0;
    int tableRows = 0;
    while (std::getline(lines, line)) {
        if (line.empty() || (line[0] != '+' && line[0] != '|')) {
            continue;
        }
        if (tableWidth == 0) {
            tableWidth = line.size();
        }
        CHECK(line.size() == tableWidth);
        ++tableRows;
    }
    CHECK(tableRows == 6);
}

void testThemeAndMemoryBar() {
    std::cout << "[Test] Theme and memory bar cases\n";
    UI::configure(true);
    MemoryManager manager;
    CHECK(manager.initialize(100));
    bool hidden = false;
    std::string bar = UI::renderMemoryBar(manager, &hidden);
    CHECK(bar.size() == 50);
    CHECK(bar.find_first_not_of('.') == std::string::npos);
    CHECK(!hidden);

    CHECK(manager.allocate(1, 100) == SUCCESS);
    CHECK(manager.validateMemory());
    bar = UI::renderMemoryBar(manager, &hidden);
    CHECK(bar.size() == 50);
    CHECK(bar.find_first_not_of('1') == std::string::npos);

    MemoryManager oneUnit;
    CHECK(oneUnit.initialize(1));
    CHECK(oneUnit.allocate(7, 1) == SUCCESS);
    CHECK(oneUnit.validateMemory());
    CHECK(UI::renderMemoryBar(oneUnit).size() == 50);
    CHECK(UI::renderMemoryBar(oneUnit).find_first_not_of('7') == std::string::npos);

    MemoryManager huge;
    CHECK(huge.initialize(2000000));
    CHECK(huge.allocate(4, 1999999) == SUCCESS);
    CHECK(huge.validateMemory());
    CHECK(UI::renderMemoryBar(huge).size() == 50);

    MemoryManager many;
    CHECK(many.initialize(101));
    for (int id = 1; id <= 51; ++id) {
        CHECK(many.allocate(id, 1) == SUCCESS);
        CHECK(many.validateMemory());
    }
    for (int id = 2; id <= 50; id += 2) {
        CHECK(many.deallocate(id));
        CHECK(many.validateMemory());
    }
    bar = UI::renderMemoryBar(many, &hidden);
    CHECK(hidden);
    CHECK(bar.size() == 50);

    CHECK(UI::success("done").find("[OK]") == 0);
    CHECK(UI::success("done").find('\033') == std::string::npos);
    std::ostringstream clearOutput;
    std::streambuf* oldOutput = std::cout.rdbuf(clearOutput.rdbuf());
    UI::clearScreen();
    std::cout.rdbuf(oldOutput);
    CHECK(clearOutput.str().empty());

    UI::configure(false);
    CHECK(UI::success("done").find('\033') == 0);
    MemoryManager colorBlocks;
    CHECK(colorBlocks.initialize(6));
    CHECK(colorBlocks.allocate(1, 1) == SUCCESS);
    CHECK(colorBlocks.allocate(2, 1) == SUCCESS);
    CHECK(colorBlocks.allocate(3, 1) == SUCCESS);
    CHECK(colorBlocks.deallocate(2));
    const std::string coloredBar = UI::renderMemoryBar(colorBlocks);
    const std::size_t blueBlock = coloredBar.find("\033[34m1");
    const std::size_t magentaBlock = coloredBar.find("\033[35m3");
    CHECK(blueBlock != std::string::npos);
    CHECK(magentaBlock != std::string::npos);
    CHECK(blueBlock < magentaBlock);
    std::ostringstream coloredClear;
    oldOutput = std::cout.rdbuf(coloredClear.rdbuf());
    UI::clearScreen();
    std::cout.rdbuf(oldOutput);
    CHECK(coloredClear.str() == "\033[2J\033[H");
    UI::configure(true);
}

void testHistoryQueueAndManagerRecording() {
    std::cout << "[Test] History queue empty, partial, full, wrap-around, manager recording\n";
    HistoryQueue queue;
    CHECK(queue.size() == 0);
    CHECK(queue.at(0) == nullptr);

    HistoryEntry entry;
    for (int i = 0; i < 3; ++i) {
        entry.allocationID = i + 1;
        queue.record(entry);
    }
    CHECK(queue.size() == 3);
    CHECK(queue.at(0)->sequenceNumber == 1);
    CHECK(queue.at(2)->allocationID == 3);

    queue.clear();
    for (int i = 0; i < HistoryQueue::CAPACITY; ++i) {
        entry.allocationID = i + 1;
        queue.record(entry);
    }
    CHECK(queue.size() == HistoryQueue::CAPACITY);
    CHECK(queue.at(0)->sequenceNumber == 1);
    CHECK(queue.at(19)->allocationID == 20);
    entry.allocationID = 21;
    queue.record(entry);
    CHECK(queue.size() == HistoryQueue::CAPACITY);
    CHECK(queue.at(0)->sequenceNumber == 2);
    CHECK(queue.at(0)->allocationID == 2);
    CHECK(queue.at(19)->sequenceNumber == 21);
    CHECK(queue.at(20) == nullptr);

    MemoryManager manager;
    CHECK(manager.initialize(100));
    CHECK(manager.getHistory().size() == 0);
    CHECK(manager.allocate(1, 40) == SUCCESS);
    CHECK(manager.validateMemory());
    CHECK(manager.getHistory().size() == 1);
    CHECK(manager.getHistory().at(0)->outcome == HISTORY_SUCCESS);
    CHECK(manager.getHistory().at(0)->operation == HISTORY_ALLOCATE);
    CHECK(manager.allocate(1, 10) == DUPLICATE_ID);
    CHECK(manager.getHistory().at(1)->outcome == HISTORY_DUPLICATE_ID);
    CHECK(!manager.deallocate(99));
    CHECK(manager.getHistory().at(2)->outcome == HISTORY_UNKNOWN_ID);
    CHECK(manager.deallocate(1));
    CHECK(manager.validateMemory());
    CHECK(manager.getHistory().at(3)->operation == HISTORY_DEALLOCATE);
    CHECK(manager.getHistory().at(3)->outcome == HISTORY_SUCCESS);
    CHECK(manager.initialize(50));
    CHECK(manager.getHistory().size() == 0);
}

void testComparisonAndFailureCounts() {
    std::cout << "[Test] Comparison allocation results and categorized failures\n";
    const SimulationOp strategyDifference[9] = {
        {SIM_ALLOC, 1, 30}, {SIM_ALLOC, 2, 10}, {SIM_ALLOC, 3, 20},
        {SIM_ALLOC, 4, 10}, {SIM_ALLOC, 5, 30}, {SIM_DEALLOC, 1, 0},
        {SIM_DEALLOC, 3, 0}, {SIM_ALLOC, 6, 15}, {SIM_ALLOC, 7, 25}
    };
    const ComparisonResults results = Simulation::compare(100, strategyDifference, 9, false);
    CHECK(results.firstFit.successfulOps == 8);
    CHECK(results.bestFit.successfulOps == 9);
    CHECK(results.worstFit.successfulOps == 8);
    CHECK(results.firstFit.successfulAllocations == 6);
    CHECK(results.bestFit.successfulAllocations == 7);
    CHECK(results.worstFit.successfulAllocations == 6);
    CHECK(results.firstFit.totalNodesInspected == 22);
    CHECK(results.bestFit.totalNodesInspected == 26);
    CHECK(results.worstFit.totalNodesInspected == 26);
    CHECK(results.firstFit.utilizationPercent == 65.0);
    CHECK(results.bestFit.utilizationPercent == 90.0);
    CHECK(results.worstFit.utilizationPercent == 65.0);
    CHECK(std::abs(results.firstFit.externalFragmentationPercent - 42.86) < 0.01);
    CHECK(std::abs(results.bestFit.externalFragmentationPercent - 50.0) < 0.01);
    CHECK(std::abs(results.worstFit.externalFragmentationPercent - 42.86) < 0.01);

    const SimulationOp failures[] = {
        {SIM_ALLOC, 1, -1}, {SIM_ALLOC, 0, 1}, {SIM_ALLOC, 1, 101},
        {SIM_ALLOC, 1, 30}, {SIM_ALLOC, 2, 10}, {SIM_ALLOC, 3, 20},
        {SIM_ALLOC, 4, 10}, {SIM_ALLOC, 5, 30}, {SIM_DEALLOC, 1, 0},
        {SIM_DEALLOC, 3, 0}, {SIM_ALLOC, 6, 35}, {SIM_ALLOC, 7, 60},
        {SIM_ALLOC, 2, 5}, {SIM_DEALLOC, 99, 0}
    };
    const StrategySimResult result = Simulation::simulateStrategy(FIRST_FIT, 100, failures, 14, false);
    CHECK(result.allocationFailureCounts[FAILURE_INVALID_SIZE] == 1);
    CHECK(result.allocationFailureCounts[FAILURE_INVALID_ID] == 1);
    CHECK(result.allocationFailureCounts[FAILURE_EXCEEDS_CAPACITY] == 1);
    CHECK(result.allocationFailureCounts[FAILURE_EXTERNAL_FRAGMENTATION] == 1);
    CHECK(result.allocationFailureCounts[FAILURE_INSUFFICIENT_MEMORY] == 1);
    CHECK(result.allocationFailureCounts[FAILURE_DUPLICATE_ID] == 1);
    CHECK(result.failedDeallocations == 1);
    CHECK(result.allocationAttempts == 11);
    CHECK(result.successfulAllocations == 5);
    const SimulationOp uninitializedAllocation = {SIM_ALLOC, 1, 1};
    const StrategySimResult uninitialized = Simulation::simulateStrategy(FIRST_FIT, 0,
                                                                         &uninitializedAllocation, 1, false);
    CHECK(uninitialized.allocationFailureCounts[FAILURE_NOT_INITIALIZED] == 1);
}

void testMemoryCompaction() {
    std::cout << "[Test] Compaction: fragmentation, edge cases, history, pointer stability\n";
    MemoryManager uninitialized;
    CHECK(uninitialized.compact() == -1);
    CHECK(uninitialized.getHistory().size() == 1);
    CHECK(uninitialized.getHistory().at(0)->operation == HISTORY_COMPACT);
    CHECK(uninitialized.getHistory().at(0)->outcome == HISTORY_NOT_INITIALIZED);

    MemoryManager empty;
    CHECK(empty.initialize(100));
    CHECK(empty.compact() == 0);
    CHECK(empty.validateMemory());
    CHECK(empty.getLayout().getCount() == 1);
    CHECK(empty.getLayout().getHead()->isFree);
    CHECK(empty.getLayout().getHead()->size == 100);

    MemoryManager manager;
    CHECK(manager.initialize(100));
    CHECK(manager.allocate(1, 25) == SUCCESS);
    CHECK(manager.allocate(2, 15) == SUCCESS);
    CHECK(manager.allocate(3, 25) == SUCCESS);
    CHECK(manager.allocate(4, 10) == SUCCESS);
    CHECK(manager.allocate(5, 25) == SUCCESS);
    MemoryBlock* id3Before = manager.findBlockByID(3);
    MemoryBlock* id5Before = manager.findBlockByID(5);
    CHECK(manager.deallocate(2));
    CHECK(manager.deallocate(4));
    CHECK(manager.getStatistics().largestFreeBlock == 15);
    CHECK(manager.allocate(6, 20) == EXTERNAL_FRAGMENTATION);
    CHECK(manager.validateMemory());

    CHECK(manager.compact() == 2);
    CHECK(manager.validateMemory());
    CHECK(manager.getHistory().at(manager.getHistory().size() - 1)->operation == HISTORY_COMPACT);
    CHECK(manager.getHistory().at(manager.getHistory().size() - 1)->size == 2);
    CHECK(manager.findBlockByID(3) == id3Before);
    CHECK(manager.findBlockByID(5) == id5Before);
    CHECK(id3Before->startAddress == 25);
    CHECK(id5Before->startAddress == 50);
    CHECK(manager.getStatistics().largestFreeBlock == 25);
    CHECK(manager.allocate(6, 20) == SUCCESS);
    CHECK(manager.validateMemory());
    CHECK(manager.getHistory().at(manager.getHistory().size() - 1)->operation == HISTORY_ALLOCATE);

    MemoryManager full;
    CHECK(full.initialize(40));
    CHECK(full.allocate(1, 20) == SUCCESS);
    CHECK(full.allocate(2, 20) == SUCCESS);
    CHECK(full.compact() == 0);
    CHECK(full.validateMemory());
    CHECK(full.getStatistics().largestFreeBlock == 0);

    MemoryManager alreadyCompact;
    CHECK(alreadyCompact.initialize(100));
    CHECK(alreadyCompact.allocate(1, 30) == SUCCESS);
    CHECK(alreadyCompact.allocate(2, 20) == SUCCESS);
    CHECK(alreadyCompact.compact() == 0);
    CHECK(alreadyCompact.validateMemory());
    CHECK(alreadyCompact.getLayout().getHead()->startAddress == 0);
    CHECK(alreadyCompact.findBlockByID(2)->startAddress == 30);
    CHECK(alreadyCompact.getHistory().at(alreadyCompact.getHistory().size() - 1)->operation == HISTORY_COMPACT);
}

// ==================== DoublyLinkedList Tests ====================

void testListInsertHead() {
    std::cout << "[Test] DoublyLinkedList insertHead\n";
    DoublyLinkedList list;

    MemoryBlock* b1 = list.insertHead(20, 10, true, FREE_ID);
    CHECK(b1 != nullptr);
    CHECK(list.getCount() == 1);
    CHECK(list.getHead() == b1);
    CHECK(list.getTail() == b1);
    CHECK(b1->prev == nullptr);
    CHECK(b1->next == nullptr);
    verifyListIntegrity(list);

    // Prepend second node
    MemoryBlock* b0 = list.insertHead(0, 20, false, 1);
    CHECK(b0 != nullptr);
    CHECK(list.getCount() == 2);
    CHECK(list.getHead() == b0);
    CHECK(list.getTail() == b1);
    CHECK(b0->prev == nullptr);
    CHECK(b0->next == b1);
    CHECK(b1->prev == b0);
    CHECK(b1->next == nullptr);
    verifyListIntegrity(list);
}

void testListInsertAfter() {
    std::cout << "[Test] DoublyLinkedList insertAfter (middle and tail)\n";
    DoublyLinkedList list;

    // insertAfter on empty list with null target should initialize list
    MemoryBlock* b0 = list.insertAfter(nullptr, 0, 30, true, FREE_ID);
    CHECK(b0 != nullptr);
    CHECK(list.getCount() == 1);
    CHECK(list.getHead() == b0);
    CHECK(list.getTail() == b0);
    verifyListIntegrity(list);

    // insertAfter on non-empty list with null target should fail safely
    CHECK(list.insertAfter(nullptr, 10, 10) == nullptr);
    CHECK(list.getCount() == 1);

    // Insert at tail: after b0
    MemoryBlock* b2 = list.insertAfter(b0, 50, 50, true, FREE_ID);
    CHECK(b2 != nullptr);
    CHECK(list.getCount() == 2);
    CHECK(list.getHead() == b0);
    CHECK(list.getTail() == b2);
    CHECK(b0->next == b2);
    CHECK(b2->prev == b0);
    CHECK(b2->next == nullptr);
    verifyListIntegrity(list);

    // Insert in the middle: after b0, before b2
    MemoryBlock* b1 = list.insertAfter(b0, 30, 20, false, 2);
    CHECK(b1 != nullptr);
    CHECK(list.getCount() == 3);
    CHECK(list.getHead() == b0);
    CHECK(list.getTail() == b2);
    // Sequence must be b0 <-> b1 <-> b2
    CHECK(b0->next == b1);
    CHECK(b1->prev == b0);
    CHECK(b1->next == b2);
    CHECK(b2->prev == b1);
    CHECK(b2->next == nullptr);
    verifyListIntegrity(list);
}

void testListAppend() {
    std::cout << "[Test] DoublyLinkedList append\n";
    DoublyLinkedList list;

    MemoryBlock* a = list.append(0, 10, false, 1);
    CHECK(a != nullptr);
    CHECK(list.getCount() == 1);
    CHECK(list.getHead() == a);
    CHECK(list.getTail() == a);

    MemoryBlock* b = list.append(10, 20, false, 2);
    CHECK(b != nullptr);
    CHECK(list.getCount() == 2);
    CHECK(list.getHead() == a);
    CHECK(list.getTail() == b);
    CHECK(a->next == b);
    CHECK(b->prev == a);

    MemoryBlock* c = list.append(30, 30, true, FREE_ID);
    CHECK(c != nullptr);
    CHECK(list.getCount() == 3);
    CHECK(list.getHead() == a);
    CHECK(list.getTail() == c);
    CHECK(b->next == c);
    CHECK(c->prev == b);
    verifyListIntegrity(list);
}

void testListRemove() {
    std::cout << "[Test] DoublyLinkedList remove (head, middle, tail, sole)\n";
    DoublyLinkedList list;

    // Removing nullptr should fail gracefully
    CHECK(!list.remove(nullptr));

    // Setup 4 nodes: A <-> B <-> C <-> D
    MemoryBlock* a = list.append(0, 10, false, 1);
    MemoryBlock* b = list.append(10, 20, false, 2);
    MemoryBlock* c = list.append(30, 30, false, 3);
    MemoryBlock* d = list.append(60, 40, true, FREE_ID);
    CHECK(list.getCount() == 4);
    verifyListIntegrity(list);

    // Case 1: Remove middle node (C)
    // Remaining: A <-> B <-> D
    CHECK(list.remove(c));
    CHECK(list.getCount() == 3);
    CHECK(list.getHead() == a);
    CHECK(list.getTail() == d);
    CHECK(b->next == d);
    CHECK(d->prev == b);
    verifyListIntegrity(list);

    // Case 2: Remove head node (A)
    // Remaining: B <-> D
    CHECK(list.remove(a));
    CHECK(list.getCount() == 2);
    CHECK(list.getHead() == b);
    CHECK(list.getTail() == d);
    CHECK(b->prev == nullptr);
    CHECK(b->next == d);
    CHECK(d->prev == b);
    CHECK(d->next == nullptr);
    verifyListIntegrity(list);

    // Case 3: Remove tail node (D)
    // Remaining: B
    CHECK(list.remove(d));
    CHECK(list.getCount() == 1);
    CHECK(list.getHead() == b);
    CHECK(list.getTail() == b);
    CHECK(b->prev == nullptr);
    CHECK(b->next == nullptr);
    verifyListIntegrity(list);

    // Case 4: Remove sole remaining node (B)
    // Remaining: empty list
    CHECK(list.remove(b));
    CHECK(list.getCount() == 0);
    CHECK(list.isEmpty());
    CHECK(list.getHead() == nullptr);
    CHECK(list.getTail() == nullptr);
    verifyListIntegrity(list);
}

void testListStressCycle() {
    std::cout << "[Test] DoublyLinkedList multiple insert & remove cycles\n";
    DoublyLinkedList list;

    // Insert 10 nodes sequentially
    for (int i = 0; i < 10; ++i) {
        list.append(i * 10, 10, (i % 2 == 0), (i % 2 == 0 ? FREE_ID : i));
    }
    CHECK(list.getCount() == 10);
    verifyListIntegrity(list);

    // Remove even-indexed positions from the head
    MemoryBlock* cur = list.getHead();
    int idx = 0;
    while (cur != nullptr) {
        MemoryBlock* next = cur->next;
        if (idx % 2 == 0) {
            list.remove(cur);
        }
        cur = next;
        idx++;
    }
    CHECK(list.getCount() == 5);
    verifyListIntegrity(list);

    // Clear remaining
    list.clear();
    CHECK(list.isEmpty());
    verifyListIntegrity(list);
}

// ==================== validateMemory() Tests ====================

void testValidateMemoryBasics() {
    std::cout << "[Test] validateMemory() basic checks\n";
    MemoryManager mgr;
    std::string err;

    // Uninitialized memory must fail validation
    CHECK(!mgr.validateMemory(&err));
    CHECK(!err.empty());

    // Freshly initialized memory must pass validation
    CHECK(mgr.initialize(100));
    err.clear();
    CHECK(mgr.validateMemory(&err));
    CHECK(err.empty());
}

void testValidateMemoryMultiBlockValid() {
    std::cout << "[Test] validateMemory() on valid multi-block layout\n";
    MemoryManager mgr;
    mgr.initialize(100);

    // Construct valid layout manually:
    // [0, 20) ID 1 (Allocated)
    // [20, 50) FREE
    // [50, 80) ID 2 (Allocated)
    // [80, 100) FREE
    DoublyLinkedList& layout = mgr.getLayout();
    MemoryBlock* b0 = layout.getHead();
    b0->size = 20;
    b0->isFree = false;
    b0->allocationID = 1;

    MemoryBlock* b1 = layout.insertAfter(b0, 20, 30, true, FREE_ID);
    MemoryBlock* b2 = layout.insertAfter(b1, 50, 30, false, 2);
    layout.insertAfter(b2, 80, 20, true, FREE_ID);

    // Register allocated blocks in hash table
    mgr.getAllocations().insert(1, b0);
    mgr.getAllocations().insert(2, b2);

    std::string err;
    CHECK(mgr.validateMemory(&err));
    CHECK(err.empty());
}

void testValidateMemoryInvariants() {
    std::cout << "[Test] validateMemory() catching each invariant violation\n";
    std::string err;

    // 1. First block start != 0
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.getLayout().getHead()->startAddress = 5;
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("First block must begin at address 0") != std::string::npos);
    }

    // 2. Non-positive size
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.getLayout().getHead()->size = 0;
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("non-positive size") != std::string::npos);
    }

    // 3. Free block with non-FREE ID
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.getLayout().getHead()->isFree = true;
        mgr.getLayout().getHead()->allocationID = 101;
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("has non-free allocation ID") != std::string::npos);
    }

    // 4. Allocated block with FREE_ID
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.getLayout().getHead()->isFree = false;
        mgr.getLayout().getHead()->allocationID = FREE_ID;
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("has invalid FREE_ID") != std::string::npos);
    }

    // 5. Gap between adjacent blocks
    {
        MemoryManager mgr;
        mgr.initialize(100);
        MemoryBlock* b0 = mgr.getLayout().getHead();
        b0->size = 40;
        b0->isFree = false;
        b0->allocationID = 1;
        mgr.getAllocations().insert(1, b0);
        // Next block starts at 50 instead of 40 (gap of 10)
        mgr.getLayout().insertAfter(b0, 50, 50, true, FREE_ID);
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("Discontinuity detected") != std::string::npos);
    }

    // 6. Overlap between adjacent blocks
    {
        MemoryManager mgr;
        mgr.initialize(100);
        MemoryBlock* b0 = mgr.getLayout().getHead();
        b0->size = 50;
        b0->isFree = false;
        b0->allocationID = 1;
        mgr.getAllocations().insert(1, b0);
        // Next block starts at 40 instead of 50 (overlap of 10)
        mgr.getLayout().insertAfter(b0, 40, 60, true, FREE_ID);
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("Discontinuity detected") != std::string::npos);
    }

    // 7. Adjacent free blocks (coalescing violation)
    {
        MemoryManager mgr;
        mgr.initialize(100);
        MemoryBlock* b0 = mgr.getLayout().getHead();
        b0->size = 40;
        b0->isFree = true;
        b0->allocationID = FREE_ID;
        mgr.getLayout().insertAfter(b0, 40, 60, true, FREE_ID);
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("Adjacent free blocks detected without coalescing") != std::string::npos);
    }

    // 8. Size sum != capacity
    {
        MemoryManager mgr;
        mgr.initialize(100);
        MemoryBlock* b0 = mgr.getLayout().getHead();
        b0->size = 30;
        b0->isFree = false;
        b0->allocationID = 1;
        mgr.getAllocations().insert(1, b0);
        mgr.getLayout().insertAfter(b0, 30, 40, true, FREE_ID); // total = 70 != 100
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("does not equal configured capacity") != std::string::npos);
    }

    // 9. Broken link consistency (cur->next->prev != cur)
    {
        MemoryManager mgr;
        mgr.initialize(100);
        MemoryBlock* b0 = mgr.getLayout().getHead();
        b0->size = 50;
        b0->isFree = false;
        b0->allocationID = 1;
        mgr.getAllocations().insert(1, b0);
        MemoryBlock* b1 = mgr.getLayout().insertAfter(b0, 50, 50, true, FREE_ID);
        b1->prev = nullptr; // corrupt link
        err.clear();
        CHECK(!mgr.validateMemory(&err));
        CHECK(err.find("Link inconsistency") != std::string::npos);
        b1->prev = b0; // restore to allow clean destructor
    }
}

// ==================== First Fit Allocate Tests ====================

void testAllocateValidation() {
    std::cout << "[Test] Allocate input validation and failure codes\n";
    MemoryManager mgr;

    // Uninitialized allocation fails
    CHECK(mgr.allocate(1, 20) == NOT_INITIALIZED);

    mgr.initialize(100);

    // Non-positive size rejected
    CHECK(mgr.allocate(1, 0) == INVALID_SIZE);
    CHECK(mgr.allocate(1, -15) == INVALID_SIZE);
    CHECK(mgr.getLayout().getCount() == 1);
    CHECK(mgr.validateMemory());

    // Non-positive IDs have their own result code.
    CHECK(mgr.allocate(0, 20) == INVALID_ID);
    CHECK(mgr.allocate(-1, 20) == INVALID_ID);

    // Request exceeds capacity
    CHECK(mgr.allocate(1, 101) == EXCEEDS_CAPACITY);
    CHECK(mgr.getLayout().getCount() == 1);
    CHECK(mgr.validateMemory());

    // Successful allocation
    CHECK(mgr.allocate(1, 40) == SUCCESS);
    CHECK(mgr.validateMemory());

    // Duplicate active ID rejected
    CHECK(mgr.allocate(1, 20) == DUPLICATE_ID);
    CHECK(mgr.validateMemory());
}

void testAllocateFirstFitAndSplitting() {
    std::cout << "[Test] First Fit allocation & splitting\n";
    MemoryManager mgr;
    mgr.initialize(100);

    int inspected = 0;
    // Allocate 20 units -> Allocated [0, 20) + Free remainder [20, 100)
    CHECK(mgr.allocate(1, 20, FIRST_FIT, &inspected) == SUCCESS);
    CHECK(inspected == 1); // 1 block examined
    CHECK(mgr.getLayout().getCount() == 2);
    CHECK(mgr.validateMemory());

    MemoryBlock* b0 = mgr.getLayout().getHead();
    CHECK(b0->startAddress == 0);
    CHECK(b0->size == 20);
    CHECK(!b0->isFree);
    CHECK(b0->allocationID == 1);

    MemoryBlock* b1 = b0->next;
    CHECK(b1 != nullptr);
    CHECK(b1->startAddress == 20);
    CHECK(b1->size == 80);
    CHECK(b1->isFree);
    CHECK(b1->allocationID == FREE_ID);
    CHECK(b1 == mgr.getLayout().getTail());

    // Allocate second block: ID 2 size 30 into the 80-unit remainder
    CHECK(mgr.allocate(2, 30, FIRST_FIT, &inspected) == SUCCESS);
    CHECK(inspected == 2); // examined b0 (alloc), then b1 (fits)
    CHECK(mgr.getLayout().getCount() == 3);
    CHECK(mgr.validateMemory());

    MemoryBlock* b2 = b0->next;
    CHECK(b2->startAddress == 20);
    CHECK(b2->size == 30);
    CHECK(!b2->isFree);
    CHECK(b2->allocationID == 2);

    MemoryBlock* b3 = b2->next;
    CHECK(b3 != nullptr);
    CHECK(b3->startAddress == 50);
    CHECK(b3->size == 50);
    CHECK(b3->isFree);

    // Exact fit: allocate exact size 50 into remaining free block
    CHECK(mgr.allocate(3, 50, FIRST_FIT, &inspected) == SUCCESS);
    CHECK(inspected == 3); // examined b0, b2, then b3
    CHECK(mgr.getLayout().getCount() == 3); // No zero-size block created!
    CHECK(mgr.validateMemory());

    MemoryBlock* tail = mgr.getLayout().getTail();
    CHECK(tail->startAddress == 50);
    CHECK(tail->size == 50);
    CHECK(!tail->isFree);
    CHECK(tail->allocationID == 3);
}

void testAllocateFailureClassification() {
    std::cout << "[Test] Failure classification\n";
    MemoryManager mgr;
    mgr.initialize(100);

    // Fill memory: 30 + 40 + 30
    CHECK(mgr.allocate(1, 30) == SUCCESS);
    CHECK(mgr.allocate(2, 40) == SUCCESS);
    CHECK(mgr.allocate(3, 30) == SUCCESS);
    CHECK(mgr.validateMemory());

    // When memory is full, any request fails with INSUFFICIENT_FREE_MEMORY
    CHECK(mgr.allocate(4, 10) == INSUFFICIENT_FREE_MEMORY);

    // Free block 1 [0, 30) and block 3 [70, 100) manually for test scenario
    MemoryBlock* b1 = mgr.getLayout().getHead();
    b1->isFree = true;
    b1->allocationID = FREE_ID;
    mgr.getAllocations().remove(1);

    MemoryBlock* b3 = mgr.getLayout().getTail();
    b3->isFree = true;
    b3->allocationID = FREE_ID;
    mgr.getAllocations().remove(3);
    CHECK(mgr.validateMemory());

    // Layout: [0, 30) FREE | [30, 70) ALLOC ID 2 | [70, 100) FREE
    // Total free = 60, Largest free = 30.

    // Request size 40: total free (60) >= 40, but largest (30) < 40 -> EXTERNAL_FRAGMENTATION
    CHECK(mgr.allocate(4, 40) == EXTERNAL_FRAGMENTATION);

    // Request size 70: total free (60) < 70 -> INSUFFICIENT_FREE_MEMORY
    CHECK(mgr.allocate(4, 70) == INSUFFICIENT_FREE_MEMORY);

    // Request size 150: > capacity (100) -> EXCEEDS_CAPACITY
    CHECK(mgr.allocate(4, 150) == EXCEEDS_CAPACITY);

    // Request size 25: fits in the first gap [0, 30) -> SUCCESS
    int inspected = 0;
    CHECK(mgr.allocate(4, 25, FIRST_FIT, &inspected) == SUCCESS);
    CHECK(inspected == 1);
    CHECK(mgr.validateMemory());
}

// ==================== Custom HashTable Tests ====================

void testHashTableIsolatedBasics() {
    std::cout << "[Test] Isolated HashTable basic operations\n";
    HashTable table(11);
    CHECK(table.isEmpty());
    CHECK(table.getEntryCount() == 0);
    CHECK(table.getBucketCount() == 11);

    MemoryBlock dummy1(0, 20, false, 1);
    MemoryBlock dummy2(20, 30, false, 2);

    // Insertion
    CHECK(table.insert(1, &dummy1));
    CHECK(!table.isEmpty());
    CHECK(table.getEntryCount() == 1);
    CHECK(table.contains(1));
    CHECK(table.search(1) == &dummy1);

    // Duplicate rejection
    CHECK(!table.insert(1, &dummy2));
    CHECK(table.getEntryCount() == 1);

    // Invalid parameters
    CHECK(!table.insert(0, &dummy1));
    CHECK(!table.insert(-5, &dummy1));
    CHECK(!table.insert(3, nullptr));

    // Search non-existent
    CHECK(table.search(99) == nullptr);
    CHECK(!table.contains(99));

    // Second valid insertion
    CHECK(table.insert(2, &dummy2));
    CHECK(table.getEntryCount() == 2);
    CHECK(table.search(2) == &dummy2);

    // Removal
    CHECK(table.remove(1));
    CHECK(table.getEntryCount() == 1);
    CHECK(table.search(1) == nullptr);
    CHECK(!table.contains(1));
    CHECK(table.search(2) == &dummy2);

    // Removing non-existent
    CHECK(!table.remove(1));
    CHECK(!table.remove(99));

    // Remove remaining
    CHECK(table.remove(2));
    CHECK(table.isEmpty());
    CHECK(table.getEntryCount() == 0);

    // Clear
    CHECK(table.insert(10, &dummy1));
    CHECK(table.insert(20, &dummy2));
    CHECK(table.getEntryCount() == 2);
    table.clear();
    CHECK(table.isEmpty());
    CHECK(table.getEntryCount() == 0);
}

void testHashTableCollisions() {
    std::cout << "[Test] HashTable forced collisions and separate chaining\n";
    // Force collisions using a tiny table of 3 buckets: id % 3 maps keys
    HashTable table(3);
    CHECK(table.getBucketCount() == 3);

    // All these keys produce hash(id) == 3 % 3 == 6 % 3 == 9 % 3 == 12 % 3 == 0 (bucket 0)
    MemoryBlock b3(0, 10, false, 3);
    MemoryBlock b6(10, 10, false, 6);
    MemoryBlock b9(20, 10, false, 9);
    MemoryBlock b12(30, 10, false, 12);
    MemoryBlock b15(40, 10, false, 15);

    CHECK(table.insert(3, &b3));
    CHECK(table.insert(6, &b6));
    CHECK(table.insert(9, &b9));
    CHECK(table.insert(12, &b12));
    CHECK(table.insert(15, &b15));
    CHECK(table.getEntryCount() == 5);

    // Verify all 5 keys reside in the same bucket 0 chain
    int bucket0Count = 0;
    HashEntry* cur = table.getBucketHead(0);
    while (cur != nullptr) {
        bucket0Count++;
        cur = cur->next;
    }
    CHECK(bucket0Count == 5);
    CHECK(table.getBucketHead(1) == nullptr);
    CHECK(table.getBucketHead(2) == nullptr);

    // Verify search finds all collided keys
    CHECK(table.search(3) == &b3);
    CHECK(table.search(6) == &b6);
    CHECK(table.search(9) == &b9);
    CHECK(table.search(12) == &b12);
    CHECK(table.search(15) == &b15);

    // Remove middle key (9) from the collision chain
    CHECK(table.remove(9));
    CHECK(table.getEntryCount() == 4);
    CHECK(table.search(9) == nullptr);
    CHECK(table.search(3) == &b3);
    CHECK(table.search(6) == &b6);
    CHECK(table.search(12) == &b12);
    CHECK(table.search(15) == &b15);

    // Remove head key of bucket 0 (15, since we prepended)
    CHECK(table.remove(15));
    CHECK(table.getEntryCount() == 3);
    CHECK(table.search(15) == nullptr);
    CHECK(table.search(3) == &b3);
    CHECK(table.search(6) == &b6);
    CHECK(table.search(12) == &b12);

    // Remove tail key of bucket 0 (3, the first inserted)
    CHECK(table.remove(3));
    CHECK(table.getEntryCount() == 2);
    CHECK(table.search(3) == nullptr);
    CHECK(table.search(6) == &b6);
    CHECK(table.search(12) == &b12);

    // Clean remaining
    CHECK(table.remove(6));
    CHECK(table.remove(12));
    CHECK(table.isEmpty());
}

void testHashTableMemoryManagerIntegration() {
    std::cout << "[Test] HashTable & MemoryManager integration\n";
    MemoryManager mgr;
    mgr.initialize(100);

    CHECK(mgr.allocate(101, 25) == SUCCESS);
    CHECK(mgr.allocate(102, 35) == SUCCESS);
    CHECK(mgr.allocate(103, 15) == SUCCESS);

    // Hash table should have exactly 3 entries
    CHECK(mgr.getAllocations().getEntryCount() == 3);

    // ID lookup via hash table
    MemoryBlock* blk101 = mgr.findBlockByID(101);
    CHECK(blk101 != nullptr);
    CHECK(blk101->startAddress == 0);
    CHECK(blk101->size == 25);
    CHECK(blk101->allocationID == 101);

    MemoryBlock* blk102 = mgr.findBlockByID(102);
    CHECK(blk102 != nullptr);
    CHECK(blk102->startAddress == 25);
    CHECK(blk102->size == 35);

    MemoryBlock* blk103 = mgr.findBlockByID(103);
    CHECK(blk103 != nullptr);
    CHECK(blk103->startAddress == 60);
    CHECK(blk103->size == 15);

    CHECK(mgr.findBlockByID(999) == nullptr);
    CHECK(mgr.isIDActive(101));
    CHECK(mgr.isIDActive(102));
    CHECK(mgr.isIDActive(103));
    CHECK(!mgr.isIDActive(999));

    // Full invariant verification
    CHECK(mgr.validateMemory());

    // Reset clears hash table and layout cleanly
    mgr.reset();
    CHECK(mgr.getAllocations().isEmpty());
    CHECK(mgr.getLayout().isEmpty());
}

// ==================== Deallocate and Coalescing Tests ====================

void testDeallocateBasicAndValidation() {
    std::cout << "[Test] Deallocate basic validation\n";
    MemoryManager mgr;

    // Uninitialized deallocation rejected
    CHECK(!mgr.deallocate(1));

    mgr.initialize(100);

    // Non-existent ID rejected
    CHECK(!mgr.deallocate(1));
    CHECK(!mgr.deallocate(0));
    CHECK(!mgr.deallocate(-1));
    CHECK(mgr.validateMemory());

    // Allocate single block filling whole memory
    CHECK(mgr.allocate(1, 100) == SUCCESS);
    CHECK(mgr.getAllocations().getEntryCount() == 1);
    CHECK(mgr.getLayout().getCount() == 1);
    CHECK(mgr.validateMemory());

    // Deallocate valid ID
    CHECK(mgr.deallocate(1));
    CHECK(mgr.getAllocations().isEmpty());
    CHECK(!mgr.isIDActive(1));
    CHECK(mgr.getLayout().getCount() == 1);

    MemoryBlock* head = mgr.getLayout().getHead();
    CHECK(head->isFree);
    CHECK(head->allocationID == FREE_ID);
    CHECK(head->startAddress == 0);
    CHECK(head->size == 100);
    CHECK(mgr.validateMemory());

    // Deallocate already released ID rejected
    CHECK(!mgr.deallocate(1));
    CHECK(mgr.validateMemory());

    // ID reuse check: released ID can be used again
    CHECK(mgr.allocate(1, 50) == SUCCESS);
    CHECK(mgr.isIDActive(1));
    CHECK(mgr.validateMemory());
}

void testDeallocateCoalescingAllFourCases() {
    std::cout << "[Test] Coalescing all 4 cases\n";

    // Case 1: Neither neighbor is free
    // Layout: [0, 20) ID 1 | [20, 50) ID 2 | [50, 80) ID 3 | [80, 100) FREE
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.allocate(1, 20);
        mgr.allocate(2, 30);
        mgr.allocate(3, 30);
        CHECK(mgr.getLayout().getCount() == 4);

        // Release ID 2 (between ID 1 and ID 3) -> Neither neighbor is free
        CHECK(mgr.deallocate(2));
        CHECK(mgr.getLayout().getCount() == 4); // Still 4 blocks
        CHECK(mgr.validateMemory());

        MemoryBlock* b2 = mgr.getLayout().getHead()->next;
        CHECK(b2->startAddress == 20);
        CHECK(b2->size == 30);
        CHECK(b2->isFree);
        CHECK(b2->allocationID == FREE_ID);
    }

    // Case 2: Prev-only free
    // Layout: [0, 20) FREE | [20, 60) ID 2 | [60, 100) ID 3
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.allocate(1, 20);
        mgr.allocate(2, 40);
        mgr.allocate(3, 40);
        mgr.deallocate(1); // [0, 20) is now FREE

        // Release ID 2 -> Prev is free [0, 20), Next is ID 3 [60, 100)
        CHECK(mgr.deallocate(2));
        CHECK(mgr.getLayout().getCount() == 2);
        CHECK(mgr.validateMemory());

        MemoryBlock* head = mgr.getLayout().getHead();
        CHECK(head->startAddress == 0);
        CHECK(head->size == 60); // 20 + 40
        CHECK(head->isFree);
        CHECK(head->next->allocationID == 3);
        CHECK(head->next->startAddress == 60);
    }

    // Case 3: Next-only free
    // Layout: [0, 40) ID 1 | [40, 70) ID 2 | [70, 100) FREE
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.allocate(1, 40);
        mgr.allocate(2, 30);
        // [70, 100) is free remainder

        // Release ID 2 -> Prev is ID 1 [0, 40), Next is FREE [70, 100)
        CHECK(mgr.deallocate(2));
        CHECK(mgr.getLayout().getCount() == 2);
        CHECK(mgr.validateMemory());

        MemoryBlock* tail = mgr.getLayout().getTail();
        CHECK(tail->startAddress == 40);
        CHECK(tail->size == 60); // 30 + 30
        CHECK(tail->isFree);
        CHECK(mgr.getLayout().getHead()->allocationID == 1);
    }

    // Case 4: Both neighbors free
    // Layout: [0, 25) FREE | [25, 60) ID 2 | [60, 100) FREE
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.allocate(1, 25);
        mgr.allocate(2, 35);
        // Remainder [60, 100) is free
        mgr.deallocate(1); // [0, 25) becomes free

        // Release ID 2 -> Prev is FREE [0, 25), Next is FREE [60, 100)
        CHECK(mgr.deallocate(2));
        CHECK(mgr.getLayout().getCount() == 1); // Fully coalesced back into 1 block!
        CHECK(mgr.validateMemory());

        MemoryBlock* head = mgr.getLayout().getHead();
        CHECK(head->startAddress == 0);
        CHECK(head->size == 100); // 25 + 35 + 40
        CHECK(head->isFree);
        CHECK(head == mgr.getLayout().getTail());
    }
}

void testRepeatedAllocateFreeCycles() {
    std::cout << "[Test] Repeated allocate/free cycles\n";
    MemoryManager mgr;
    mgr.initialize(120);

    // Cycle through 10 iterations of allocating 4 blocks and freeing them in mixed order
    for (int iter = 0; iter < 10; ++iter) {
        CHECK(mgr.allocate(1, 30) == SUCCESS);
        CHECK(mgr.allocate(2, 20) == SUCCESS);
        CHECK(mgr.allocate(3, 40) == SUCCESS);
        CHECK(mgr.allocate(4, 30) == SUCCESS);
        CHECK(mgr.validateMemory());

        // Free in mixed order: 2, 4, 1, 3
        CHECK(mgr.deallocate(2));
        CHECK(mgr.validateMemory());
        CHECK(mgr.deallocate(4));
        CHECK(mgr.validateMemory());
        CHECK(mgr.deallocate(1));
        CHECK(mgr.validateMemory());
        CHECK(mgr.deallocate(3));
        CHECK(mgr.validateMemory());

        // Memory should be back to 1 free block of size 120
        CHECK(mgr.getLayout().getCount() == 1);
        CHECK(mgr.getLayout().getHead()->size == 120);
        CHECK(mgr.getLayout().getHead()->isFree);
        CHECK(mgr.getAllocations().isEmpty());
    }
}

// ==================== Best Fit, Worst Fit & Comparison Tests ====================

void testStrategySelectionDifferences() {
    std::cout << "[Test] Strategy selection differences (First vs Best vs Worst Fit)\n";

    auto setupMemory = [](MemoryManager& mgr) {
        mgr.initialize(130);
        mgr.allocate(1, 10);
        mgr.allocate(201, 30);
        mgr.allocate(2, 10);
        mgr.allocate(202, 20);
        mgr.allocate(3, 10);
        // remainder [80, 130) is free 50
        mgr.deallocate(201); // [10, 40) free 30
        mgr.deallocate(202); // [50, 70) free 20
    };

    // 1. First Fit for request size 15:
    // Should pick the FIRST adequate block: [10, 40) size 30 at address 10
    {
        MemoryManager mgr;
        setupMemory(mgr);
        int inspected = 0;
        CHECK(mgr.allocate(99, 15, FIRST_FIT, &inspected) == SUCCESS);
        CHECK(inspected == 2); // examined ID 1 (alloc), then [10, 40) (fits)
        MemoryBlock* blk = mgr.findBlockByID(99);
        CHECK(blk != nullptr);
        CHECK(blk->startAddress == 10);
        CHECK(blk->size == 15);
        CHECK(mgr.validateMemory());
    }

    // 2. Best Fit for request size 15:
    // Adequate blocks: [10, 40) size 30, [50, 70) size 20, [80, 130) size 50.
    // Smallest adequate block is [50, 70) size 20 at address 50!
    {
        MemoryManager mgr;
        setupMemory(mgr);
        int inspected = 0;
        CHECK(mgr.allocate(99, 15, BEST_FIT, &inspected) == SUCCESS);
        CHECK(inspected == 6); // Best Fit scans ALL 6 blocks in the list
        MemoryBlock* blk = mgr.findBlockByID(99);
        CHECK(blk != nullptr);
        CHECK(blk->startAddress == 50);
        CHECK(blk->size == 15);
        CHECK(mgr.validateMemory());
    }

    // 3. Worst Fit for request size 15:
    // Adequate blocks: [10, 40) size 30, [50, 70) size 20, [80, 130) size 50.
    // Largest adequate block is [80, 130) size 50 at address 80!
    {
        MemoryManager mgr;
        setupMemory(mgr);
        int inspected = 0;
        CHECK(mgr.allocate(99, 15, WORST_FIT, &inspected) == SUCCESS);
        CHECK(inspected == 6); // Worst Fit scans ALL 6 blocks in the list
        MemoryBlock* blk = mgr.findBlockByID(99);
        CHECK(blk != nullptr);
        CHECK(blk->startAddress == 80);
        CHECK(blk->size == 15);
        CHECK(mgr.validateMemory());
    }
}

void testStrategyTieBreaking() {
    std::cout << "[Test] Tie-breaking by lower start address\n";
    auto setupTiedMemory = [](MemoryManager& mgr) {
        mgr.initialize(70);
        mgr.allocate(1, 10);
        mgr.allocate(101, 25);
        mgr.allocate(2, 10);
        // remainder [45, 70) is free 25
        mgr.deallocate(101); // [10, 35) is free 25
    };

    // Best Fit: both blocks have size 25; tie-break chooses earlier block at startAddress 10
    {
        MemoryManager mgr;
        setupTiedMemory(mgr);
        CHECK(mgr.allocate(99, 20, BEST_FIT) == SUCCESS);
        MemoryBlock* blk = mgr.findBlockByID(99);
        CHECK(blk != nullptr);
        CHECK(blk->startAddress == 10);
        CHECK(mgr.validateMemory());
    }

    // Worst Fit: both blocks have size 25 (max); tie-break chooses earlier block at startAddress 10
    {
        MemoryManager mgr;
        setupTiedMemory(mgr);
        CHECK(mgr.allocate(99, 20, WORST_FIT) == SUCCESS);
        MemoryBlock* blk = mgr.findBlockByID(99);
        CHECK(blk != nullptr);
        CHECK(blk->startAddress == 10);
        CHECK(mgr.validateMemory());
    }
}

void testReferenceWorkloadAllStrategies() {
    std::cout << "[Test] Reference workload test for FF, BF, WF\n";

    auto runWorkload = [](MemoryManager& mgr, Strategy strat, int expectedTotalInspected) {
        mgr.initialize(100);
        mgr.setStrategy(strat);

        int ins = 0;
        int totalIns = 0;

        // 1) alloc ID1 size 20
        CHECK(mgr.allocate(1, 20, strat, &ins) == SUCCESS);
        totalIns += ins;

        // 2) alloc ID2 size 15
        CHECK(mgr.allocate(2, 15, strat, &ins) == SUCCESS);
        totalIns += ins;

        // 3) alloc ID3 size 25
        CHECK(mgr.allocate(3, 25, strat, &ins) == SUCCESS);
        totalIns += ins;

        // 4) dealloc ID2
        CHECK(mgr.deallocate(2));

        // 5) alloc ID4 size 10
        CHECK(mgr.allocate(4, 10, strat, &ins) == SUCCESS);
        totalIns += ins;

        // 6) alloc ID5 size 30
        CHECK(mgr.allocate(5, 30, strat, &ins) == SUCCESS);
        totalIns += ins;

        CHECK(totalIns == expectedTotalInspected);
        CHECK(mgr.validateMemory());
    };

    // 1. First Fit: 13 total nodes inspected
    {
        MemoryManager mgr;
        runWorkload(mgr, FIRST_FIT, 13);
        MemoryBlock* cur = mgr.getLayout().getHead();
        CHECK(cur->startAddress == 0 && cur->size == 20 && cur->allocationID == 1);
        cur = cur->next;
        CHECK(cur->startAddress == 20 && cur->size == 10 && cur->allocationID == 4);
        cur = cur->next;
        CHECK(cur->startAddress == 30 && cur->size == 5 && cur->isFree);
        cur = cur->next;
        CHECK(cur->startAddress == 35 && cur->size == 25 && cur->allocationID == 3);
        cur = cur->next;
        CHECK(cur->startAddress == 60 && cur->size == 30 && cur->allocationID == 5);
        cur = cur->next;
        CHECK(cur->startAddress == 90 && cur->size == 10 && cur->isFree);
        CHECK(cur->next == nullptr);
    }

    // 2. Best Fit: 15 total nodes inspected, same layout as FF
    {
        MemoryManager mgr;
        runWorkload(mgr, BEST_FIT, 15);
        MemoryBlock* cur = mgr.getLayout().getHead();
        CHECK(cur->startAddress == 0 && cur->size == 20 && cur->allocationID == 1);
        cur = cur->next;
        CHECK(cur->startAddress == 20 && cur->size == 10 && cur->allocationID == 4);
        cur = cur->next;
        CHECK(cur->startAddress == 30 && cur->size == 5 && cur->isFree);
        cur = cur->next;
        CHECK(cur->startAddress == 35 && cur->size == 25 && cur->allocationID == 3);
        cur = cur->next;
        CHECK(cur->startAddress == 60 && cur->size == 30 && cur->allocationID == 5);
        cur = cur->next;
        CHECK(cur->startAddress == 90 && cur->size == 10 && cur->isFree);
        CHECK(cur->next == nullptr);
    }

    // 3. Worst Fit: 15 total nodes inspected
    {
        MemoryManager mgr;
        runWorkload(mgr, WORST_FIT, 15);
        MemoryBlock* cur = mgr.getLayout().getHead();
        CHECK(cur->startAddress == 0 && cur->size == 20 && cur->allocationID == 1);
        cur = cur->next;
        CHECK(cur->startAddress == 20 && cur->size == 15 && cur->isFree);
        cur = cur->next;
        CHECK(cur->startAddress == 35 && cur->size == 25 && cur->allocationID == 3);
        cur = cur->next;
        CHECK(cur->startAddress == 60 && cur->size == 10 && cur->allocationID == 4);
        cur = cur->next;
        CHECK(cur->startAddress == 70 && cur->size == 30 && cur->allocationID == 5);
        CHECK(cur->next == nullptr);
    }
}

// ==================== Failure Classification Tests ====================

void testFailureClassificationExhaustive() {
    std::cout << "[Test] Comprehensive failure classification and state immutability\n";

    CHECK(std::string(MemoryManager::getAllocResultCode(SUCCESS)) == "SUCCESS");
    CHECK(std::string(MemoryManager::getAllocResultCode(INVALID_SIZE)) == "INVALID_SIZE");
    CHECK(std::string(MemoryManager::getAllocResultCode(INVALID_ID)) == "INVALID_ID");
    CHECK(std::string(MemoryManager::getAllocResultCode(NOT_INITIALIZED)) == "NOT_INITIALIZED");
    CHECK(std::string(MemoryManager::getAllocResultCode(DUPLICATE_ID)) == "DUPLICATE_ID");
    CHECK(std::string(MemoryManager::getAllocResultCode(EXCEEDS_CAPACITY)) == "EXCEEDS_CAPACITY");
    CHECK(std::string(MemoryManager::getAllocResultCode(INSUFFICIENT_FREE_MEMORY)) == "INSUFFICIENT_FREE_MEMORY");
    CHECK(std::string(MemoryManager::getAllocResultCode(EXTERNAL_FRAGMENTATION)) == "EXTERNAL_FRAGMENTATION");

    CHECK(std::string(MemoryManager::getAllocResultMessage(SUCCESS)) == "Allocation successful.");
    CHECK(std::string(MemoryManager::getAllocResultMessage(INVALID_SIZE)) == "Size must be positive.");
    CHECK(std::string(MemoryManager::getAllocResultMessage(INVALID_ID)) == "Allocation ID must be positive.");
    CHECK(std::string(MemoryManager::getAllocResultMessage(NOT_INITIALIZED)) == "Memory has not been initialized.");
    CHECK(std::string(MemoryManager::getAllocResultMessage(DUPLICATE_ID)) == "Allocation ID already in use.");
    CHECK(std::string(MemoryManager::getAllocResultMessage(EXCEEDS_CAPACITY)) == "Request exceeds total capacity.");
    CHECK(std::string(MemoryManager::getAllocResultMessage(INSUFFICIENT_FREE_MEMORY)) == "Insufficient free memory.");
    CHECK(std::string(MemoryManager::getAllocResultMessage(EXTERNAL_FRAGMENTATION)) == "Allocation failed due to external fragmentation.");

    auto setupFragmentedMemory = [](MemoryManager& mgr) {
        mgr.initialize(100);
        mgr.allocate(1, 10);
        mgr.allocate(101, 10);
        mgr.allocate(2, 25);
        mgr.allocate(102, 10);
        mgr.allocate(3, 35);
        mgr.deallocate(101);
        mgr.deallocate(102);
    };

    Strategy strategies[] = { FIRST_FIT, BEST_FIT, WORST_FIT };

    for (int s = 0; s < 3; ++s) {
        Strategy strat = strategies[s];

        MemoryManager mgr;
        setupFragmentedMemory(mgr);
        CHECK(mgr.getLayout().getCount() == 6);
        CHECK(mgr.validateMemory());

        CHECK(mgr.allocate(99, 0, strat) == INVALID_SIZE);
        CHECK(mgr.allocate(99, -10, strat) == INVALID_SIZE);
        CHECK(mgr.allocate(1, 5, strat) == DUPLICATE_ID);
        CHECK(mgr.allocate(2, 5, strat) == DUPLICATE_ID);
        CHECK(mgr.allocate(3, 5, strat) == DUPLICATE_ID);
        CHECK(mgr.allocate(0, 5, strat) == INVALID_ID);
        CHECK(mgr.allocate(-1, 5, strat) == INVALID_ID);
        CHECK(mgr.allocate(99, 101, strat) == EXCEEDS_CAPACITY);
        CHECK(mgr.allocate(99, 500, strat) == EXCEEDS_CAPACITY);
        CHECK(mgr.allocate(99, 31, strat) == INSUFFICIENT_FREE_MEMORY);
        CHECK(mgr.allocate(99, 75, strat) == INSUFFICIENT_FREE_MEMORY);
        CHECK(mgr.allocate(99, 100, strat) == INSUFFICIENT_FREE_MEMORY);
        CHECK(mgr.allocate(99, 11, strat) == EXTERNAL_FRAGMENTATION);
        CHECK(mgr.allocate(99, 20, strat) == EXTERNAL_FRAGMENTATION);
        CHECK(mgr.allocate(99, 30, strat) == EXTERNAL_FRAGMENTATION);
        CHECK(mgr.getLayout().getCount() == 6);
        CHECK(mgr.validateMemory());

        CHECK(mgr.allocate(99, 10, strat) == SUCCESS);
        CHECK(mgr.validateMemory());
    }

    // Completely full memory
    {
        MemoryManager mgr;
        mgr.initialize(50);
        CHECK(mgr.allocate(1, 50) == SUCCESS);
        CHECK(mgr.validateMemory());
        CHECK(mgr.allocate(2, 1) == INSUFFICIENT_FREE_MEMORY);
        CHECK(mgr.allocate(2, 50) == INSUFFICIENT_FREE_MEMORY);
        CHECK(mgr.allocate(2, 51) == EXCEEDS_CAPACITY);
        CHECK(mgr.validateMemory());
    }
}

// ==================== Memory Statistics Tests ====================

void testMemoryStatistics() {
    std::cout << "[Test] Memory statistics calculations\n";

    // 1. Uninitialized state
    {
        MemoryManager mgr;
        MemoryStatistics stats = mgr.getStatistics();
        CHECK(stats.totalMemory == 0);
        CHECK(stats.allocatedMemory == 0);
        CHECK(stats.freeMemory == 0);
        CHECK(!stats.hasFreeMemory);
    }

    // 2. Freshly initialized (100 capacity, 1 free block of 100)
    {
        MemoryManager mgr;
        mgr.initialize(100);
        MemoryStatistics stats = mgr.getStatistics();
        CHECK(stats.totalMemory == 100);
        CHECK(stats.allocatedMemory == 0);
        CHECK(stats.freeMemory == 100);
        CHECK(stats.activeAllocations == 0);
        CHECK(stats.freeBlockCount == 1);
        CHECK(stats.largestFreeBlock == 100);
        CHECK_NEAR(stats.utilizationPercent, 0.0, 0.01);
        CHECK_NEAR(stats.externalFragmentationPercent, 0.0, 0.01);
        CHECK(stats.hasFreeMemory);
    }

    // 3. Completely full memory
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.allocate(1, 100);
        MemoryStatistics stats = mgr.getStatistics();
        CHECK(stats.totalMemory == 100);
        CHECK(stats.allocatedMemory == 100);
        CHECK(stats.freeMemory == 0);
        CHECK(stats.activeAllocations == 1);
        CHECK(stats.freeBlockCount == 0);
        CHECK(stats.largestFreeBlock == 0);
        CHECK_NEAR(stats.utilizationPercent, 100.0, 0.01);
        CHECK(!stats.hasFreeMemory); // Fragmentation is N/A
    }

    // 4. Hand-worked example:
    // Capacity 100:
    // [0, 20) ID 101 (Allocated 20)
    // [20, 35) FREE (15)
    // [35, 55) ID 102 (Allocated 20)
    // [55, 100) FREE (45)
    // Expected: allocated 40, free 60, largest 45 -> utilization 40.0%, fragmentation 25.0%
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.allocate(101, 20);
        mgr.allocate(999, 15);
        mgr.allocate(102, 20);
        mgr.deallocate(999); // leaves [20, 35) free 15, and [55, 100) free 45

        MemoryStatistics stats = mgr.getStatistics();
        CHECK(stats.totalMemory == 100);
        CHECK(stats.allocatedMemory == 40);
        CHECK(stats.freeMemory == 60);
        CHECK(stats.activeAllocations == 2);
        CHECK(stats.freeBlockCount == 2);
        CHECK(stats.largestFreeBlock == 45);
        CHECK_NEAR(stats.utilizationPercent, 40.0, 0.01);
        // Fragmentation indicator: (1 - 45/60) * 100 = (1 - 0.75) * 100 = 25.0%
        CHECK_NEAR(stats.externalFragmentationPercent, 25.0, 0.01);
        CHECK(stats.hasFreeMemory);
    }

    // 5. Multiple gaps:
    // Layout with 3 gaps: [10, 20) FREE 10, [45, 55) FREE 10, [90, 100) FREE 10
    // Total free = 30, Largest free = 10 -> Fragmentation = (1 - 10/30) * 100 = 66.67%
    {
        MemoryManager mgr;
        mgr.initialize(100);
        mgr.allocate(1, 10);
        mgr.allocate(101, 10);
        mgr.allocate(2, 25);
        mgr.allocate(102, 10);
        mgr.allocate(3, 35);
        mgr.deallocate(101);
        mgr.deallocate(102);

        MemoryStatistics stats = mgr.getStatistics();
        CHECK(stats.totalMemory == 100);
        CHECK(stats.allocatedMemory == 70);
        CHECK(stats.freeMemory == 30);
        CHECK(stats.activeAllocations == 3);
        CHECK(stats.freeBlockCount == 3); // 3 gaps
        CHECK(stats.largestFreeBlock == 10);
        CHECK_NEAR(stats.utilizationPercent, 70.0, 0.01);
        CHECK_NEAR(stats.externalFragmentationPercent, 66.666, 0.01);
    }

    // 6. Reference workload expected statistics:
    // First Fit / Best Fit final stats:
    // Allocated = 85, Free = 15, Free blocks = 2, Largest free = 10, Util = 85.0%, Frag = 33.3%
    // Worst Fit final stats:
    // Allocated = 85, Free = 15, Free blocks = 1, Largest free = 15, Util = 85.0%, Frag = 0.0%
    {
        // First Fit
        MemoryManager mgrFF;
        mgrFF.initialize(100);
        mgrFF.setStrategy(FIRST_FIT);
        mgrFF.allocate(1, 20);
        mgrFF.allocate(2, 15);
        mgrFF.allocate(3, 25);
        mgrFF.deallocate(2);
        mgrFF.allocate(4, 10);
        mgrFF.allocate(5, 30);

        MemoryStatistics statsFF = mgrFF.getStatistics();
        CHECK(statsFF.totalMemory == 100);
        CHECK(statsFF.allocatedMemory == 85);
        CHECK(statsFF.freeMemory == 15);
        CHECK(statsFF.freeBlockCount == 2);
        CHECK(statsFF.largestFreeBlock == 10);
        CHECK_NEAR(statsFF.utilizationPercent, 85.0, 0.01);
        CHECK_NEAR(statsFF.externalFragmentationPercent, 33.333, 0.01);

        // Worst Fit
        MemoryManager mgrWF;
        mgrWF.initialize(100);
        mgrWF.setStrategy(WORST_FIT);
        mgrWF.allocate(1, 20);
        mgrWF.allocate(2, 15);
        mgrWF.allocate(3, 25);
        mgrWF.deallocate(2);
        mgrWF.allocate(4, 10);
        mgrWF.allocate(5, 30);

        MemoryStatistics statsWF = mgrWF.getStatistics();
        CHECK(statsWF.totalMemory == 100);
        CHECK(statsWF.allocatedMemory == 85);
        CHECK(statsWF.freeMemory == 15);
        CHECK(statsWF.freeBlockCount == 1);
        CHECK(statsWF.largestFreeBlock == 15);
        CHECK_NEAR(statsWF.utilizationPercent, 85.0, 0.01);
        CHECK_NEAR(statsWF.externalFragmentationPercent, 0.0, 0.01);
    }
}

void testSimulationAndComparison() {
    std::cout << "[Test] Workload simulation and algorithm comparison\n";

    // 1. Reference workload verification on fresh instances
    const int REF_OP_COUNT = 6;
    SimulationOp refOps[REF_OP_COUNT] = {
        { SIM_ALLOC, 1, 20 },
        { SIM_ALLOC, 2, 15 },
        { SIM_ALLOC, 3, 25 },
        { SIM_DEALLOC, 2, 0 },
        { SIM_ALLOC, 4, 10 },
        { SIM_ALLOC, 5, 30 }
    };

    // First Fit
    StrategySimResult resFF = Simulation::simulateStrategy(FIRST_FIT, 100, refOps, REF_OP_COUNT, false);
    CHECK(resFF.strategy == FIRST_FIT);
    CHECK(resFF.totalOps == 6);
    CHECK(resFF.successfulOps == 6);
    CHECK(resFF.failedOps == 0);
    CHECK(resFF.totalNodesInspected == 13);
    CHECK(resFF.freeBlockCount == 2);
    CHECK(resFF.largestFreeBlock == 10);
    CHECK(resFF.totalFreeMemory == 15);
    CHECK(resFF.allocatedMemory == 85);
    CHECK_NEAR(resFF.utilizationPercent, 85.0, 0.01);
    CHECK_NEAR(resFF.externalFragmentationPercent, 33.333, 0.01);

    // Best Fit
    StrategySimResult resBF = Simulation::simulateStrategy(BEST_FIT, 100, refOps, REF_OP_COUNT, false);
    CHECK(resBF.strategy == BEST_FIT);
    CHECK(resBF.totalOps == 6);
    CHECK(resBF.successfulOps == 6);
    CHECK(resBF.failedOps == 0);
    CHECK(resBF.totalNodesInspected == 15);
    CHECK(resBF.freeBlockCount == 2);
    CHECK(resBF.largestFreeBlock == 10);
    CHECK(resBF.totalFreeMemory == 15);
    CHECK(resBF.allocatedMemory == 85);
    CHECK_NEAR(resBF.utilizationPercent, 85.0, 0.01);
    CHECK_NEAR(resBF.externalFragmentationPercent, 33.333, 0.01);

    // Worst Fit
    StrategySimResult resWF = Simulation::simulateStrategy(WORST_FIT, 100, refOps, REF_OP_COUNT, false);
    CHECK(resWF.strategy == WORST_FIT);
    CHECK(resWF.totalOps == 6);
    CHECK(resWF.successfulOps == 6);
    CHECK(resWF.failedOps == 0);
    CHECK(resWF.totalNodesInspected == 15);
    CHECK(resWF.freeBlockCount == 1);
    CHECK(resWF.largestFreeBlock == 15);
    CHECK(resWF.totalFreeMemory == 15);
    CHECK(resWF.allocatedMemory == 85);
    CHECK_NEAR(resWF.utilizationPercent, 85.0, 0.01);
    CHECK_NEAR(resWF.externalFragmentationPercent, 0.0, 0.01);

    // 2. Fresh state isolation check
    // Re-running on another instance must give identical results and not be affected by earlier runs
    StrategySimResult resFF2 = Simulation::simulateStrategy(FIRST_FIT, 100, refOps, REF_OP_COUNT, false);
    CHECK(resFF2.totalNodesInspected == resFF.totalNodesInspected);
    CHECK(resFF2.freeBlockCount == resFF.freeBlockCount);
    CHECK(resFF2.largestFreeBlock == resFF.largestFreeBlock);

    // 3. Fragmentation Stress Workload test across strategies
    const int FRAG_OP_COUNT = 8;
    SimulationOp fragOps[FRAG_OP_COUNT] = {
        { SIM_ALLOC, 1, 20 },
        { SIM_ALLOC, 2, 20 },
        { SIM_ALLOC, 3, 20 },
        { SIM_ALLOC, 4, 20 },
        { SIM_ALLOC, 5, 20 },
        { SIM_DEALLOC, 2, 0 },
        { SIM_DEALLOC, 4, 0 },
        { SIM_ALLOC, 6, 30 } // Total free = 40, but largest free = 20 -> fails with external frag
    };

    Strategy strategies[3] = { FIRST_FIT, BEST_FIT, WORST_FIT };
    for (int s = 0; s < 3; ++s) {
        StrategySimResult resFrag = Simulation::simulateStrategy(strategies[s], 100, fragOps, FRAG_OP_COUNT, false);
        CHECK(resFrag.totalOps == 8);
        CHECK(resFrag.successfulOps == 7);
        CHECK(resFrag.failedOps == 1);
        CHECK(resFrag.allocatedMemory == 60);
        CHECK(resFrag.totalFreeMemory == 40);
        CHECK(resFrag.largestFreeBlock == 20);
        CHECK(resFrag.freeBlockCount == 2);
        CHECK_NEAR(resFrag.utilizationPercent, 60.0, 0.01);
        CHECK_NEAR(resFrag.externalFragmentationPercent, 50.0, 0.01);
    }
}

int main() {
    std::cout << "================ Running MemSim Tests ================\n";

    // Foundation tests
    testMemoryBlockDefaults();
    testDoublyLinkedListInitAndClear();
    testMemoryManagerInitialize();
    testMemoryManagerResetAndReinit();
    testMemoryMapLargeValuesStayAligned();
    testThemeAndMemoryBar();
    testHistoryQueueAndManagerRecording();
    testComparisonAndFailureCounts();
    testMemoryCompaction();

    // DoublyLinkedList tests
    testListInsertHead();
    testListInsertAfter();
    testListAppend();
    testListRemove();
    testListStressCycle();

    // validateMemory() tests
    testValidateMemoryBasics();
    testValidateMemoryMultiBlockValid();
    testValidateMemoryInvariants();

    // First Fit allocate tests
    testAllocateValidation();
    testAllocateFirstFitAndSplitting();
    testAllocateFailureClassification();

    // Custom HashTable tests
    testHashTableIsolatedBasics();
    testHashTableCollisions();
    testHashTableMemoryManagerIntegration();

    // Deallocate & coalescing tests
    testDeallocateBasicAndValidation();
    testDeallocateCoalescingAllFourCases();
    testRepeatedAllocateFreeCycles();

    // Best Fit, Worst Fit & nodes inspected tests
    testStrategySelectionDifferences();
    testStrategyTieBreaking();
    testReferenceWorkloadAllStrategies();

    // Failure classification tests
    testFailureClassificationExhaustive();

    // Memory statistics tests
    testMemoryStatistics();

    // Simulation & comparison tests
    testSimulationAndComparison();

    std::cout << "======================================================\n";
    std::cout << "Checks executed: " << gChecks << "\n";
    std::cout << "Failures: " << gFailures << "\n";

    if (gFailures == 0) {
        std::cout << "ALL TESTS PASSED!\n";
        return 0;
    } else {
        std::cout << "SOME TESTS FAILED!\n";
        return 1;
    }
}

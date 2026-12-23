# MemSim

[![C++11](https://img.shields.io/badge/C%2B%2B-11-blue.svg)](https://en.cppreference.com/w/cpp/11)
[![Tests](https://img.shields.io/badge/tests-1291%20passed-brightgreen.svg)]()
[![Sanitizers](https://img.shields.io/badge/sanitizers-ASan%20%7C%20UBSan-success.svg)]()
[![License: MIT](https://img.shields.io/badge/License-MIT-lightgrey.svg)](LICENSE)

**MemSim** is a terminal-based dynamic contiguous memory allocation simulator written in standard **C++11**. It models variable-partition allocation strategies (**First Fit**, **Best Fit**, **Worst Fit**), block splitting, immediate neighbor coalescing, external fragmentation analysis, and in-place compaction using custom pointer-based data structures without STL containers in the core model.

---

## Features

- **Allocation strategies:** First Fit, Best Fit, and Worst Fit with deterministic tie-breaking by lowest starting address.
- **Splitting and exact fit:** Splits free blocks when larger than requested and avoids creating zero-size remainder blocks on exact matches.
- **Immediate coalescing:** Merges freed blocks with free left, right, or both neighbors in $O(1)$ time.
- **Memory compaction:** Slides allocated blocks toward address `0` while preserving relative order and reusing existing block nodes so hash-table lookups stay valid.
- **Failure classification:** Distinguishes `INVALID_SIZE`, `INVALID_ID`, `NOT_INITIALIZED`, `DUPLICATE_ID`, `EXCEEDS_CAPACITY`, `INSUFFICIENT_FREE_MEMORY`, and `EXTERNAL_FRAGMENTATION`.
- **Strategy comparison:** Runs built-in workloads (`Reference`, `Fragmentation stress`, `Strategy difference`) or custom workloads (up to 50 operations) on isolated `MemoryManager` instances and prints a side-by-side metrics table.
- **Interactive terminal UI:** Colorized ASCII memory bar, aligned block map, statistics summary, bounded 20-entry operation history, and a step-through demo. Supports `--plain` and `NO_COLOR=1` for uncolored ASCII output without screen clearing.
- **Runtime invariant checking:** `validateMemory()` verifies address continuity, ordering, non-negative bounds, coalescing, block counts, and hash-table consistency.

---

## Architecture

MemSim models a discrete integer address space `[0, capacity)` with half-open block intervals `[start, start + size)`:

```text
                +--------------------------------+
                |         MemoryManager          |
                +---------------+----------------+
                                |
          +---------------------+---------------------+
          | owns                                      | borrows Block*
          v                                           v
+--------------------------+              +--------------------------+
|    DoublyLinkedList      |              |        HashTable         |
|  (Address-Ordered Map)   |              |  (ID -> Block* Lookup)   |
+--------------------------+              +--------------------------+
| [0, 20)  ID=1 (Alloc)    |<-------------| ID 1 -> Block* [0, 20)   |
| [20, 35) FREE            |              |                          |
| [35, 60) ID=3 (Alloc)    |<-------------| ID 3 -> Block* [35, 60)  |
| [60, 100) FREE           |              |                          |
+--------------------------+              +--------------------------+
```

- **`DoublyLinkedList`** owns all `MemoryBlock` nodes and maintains them in strictly ascending address order.
- **`HashTable`** uses separate chaining and owns only `HashEntry` nodes, borrowing `MemoryBlock*` pointers from the list. Entries are removed before a block is modified or freed.
- **`HistoryQueue`** stores the most recent 20 events in a fixed circular array, overwriting the oldest entry when full.

---

## Project Structure

```text
.
├── main.cpp                  # Interactive CLI entry point
├── include/
│   ├── DoublyLinkedList.h
│   ├── HashTable.h
│   ├── HistoryQueue.h
│   ├── Input.h
│   ├── MemoryBlock.h
│   ├── MemoryManager.h
│   ├── Simulation.h
│   ├── Statistics.h
│   └── UI.h
├── src/
│   ├── DoublyLinkedList.cpp
│   ├── HashTable.cpp
│   ├── HistoryQueue.cpp
│   ├── Input.cpp
│   ├── MemoryManager.cpp
│   ├── Simulation.cpp
│   └── UI.cpp
├── tests/
│   └── test_main.cpp         # Unit and integration tests
├── LICENSE
└── README.md
```

---

## Getting Started

### Prerequisites

- A C++11-compatible compiler (`g++` 4.8+ or `clang++` 3.3+)
- Linux or macOS terminal

### Build and Run the Simulator

```bash
g++ -std=c++11 -Wall -Wextra -Wpedantic -g -fsanitize=address,undefined -Iinclude src/*.cpp main.cpp -o memsim
./memsim
```

For plain ASCII output (no ANSI colors or screen clearing):

```bash
./memsim --plain
# or
NO_COLOR=1 ./memsim
```

### Build and Run the Tests

```bash
g++ -std=c++11 -Wall -Wextra -Wpedantic -g -fsanitize=address,undefined -Iinclude src/*.cpp tests/test_main.cpp -o memsim_tests
./memsim_tests
```

The suite executes 1,291 checks covering linked-list operations, hash-table chaining and collisions, splitting, coalescing, strategy tie-breaking, failure classification, statistics, simulation comparisons, compaction pointer stability, history wrap-around, and terminal rendering.

---

## Usage

The interactive menu exposes the following actions:

| Option | Action |
|---|---|
| `1` | Initialize or reset memory capacity |
| `2` | Allocate a block (`id`, `size`) |
| `3` | Free an allocated block (`id`) |
| `4` | Display memory map |
| `5` | Display memory statistics |
| `6` | View recent operation history |
| `7` | Compare First Fit, Best Fit, and Worst Fit on a workload |
| `8` | Run the interactive step-through demo |
| `9` | Switch active allocation strategy |
| `10` | Compact memory |
| `0` | Exit |

For custom comparison workloads (option `7` → `4`), enter a positive capacity followed by operations:

- `A <id> <size>` to allocate
- `F <id>` to free
- `run` to execute the comparison, or `cancel` to abort

Custom workloads accept up to 50 operations.

---

## Example Comparison

On a capacity of **100 units** with the built-in reference workload:

1. `ALLOC ID=1, Size=20`
2. `ALLOC ID=2, Size=15`
3. `ALLOC ID=3, Size=25`
4. `DEALLOC ID=2`
5. `ALLOC ID=4, Size=10`
6. `ALLOC ID=5, Size=30`

| Metric | First Fit | Best Fit | Worst Fit |
|---|---|---|---|
| **Free Blocks** | 2 | 2 | 1 |
| **Largest Free Block** | 10 | 10 | 15 |
| **Utilization** | 85.00% | 85.00% | 85.00% |
| **External Fragmentation** | 33.33% | 33.33% | 0.00% |
| **Nodes Inspected** | 13 | 15 | 15 |

External fragmentation is computed as:

$$
\text{Fragmentation (\%)} = \left(1 - \frac{\text{Largest Free Block}}{\text{Total Free Memory}}\right) \times 100
$$

When total free memory is `0`, fragmentation is reported as `N/A`.

---

## Complexity

Let $B$ be the total number of blocks (allocated and free) and $A$ be the number of active allocations ($A \le B$).

| Operation | Time Complexity | Auxiliary Space |
|---|---|---|
| First Fit search | $O(B)$ worst, $O(1)$ best | $O(1)$ |
| Best Fit / Worst Fit search | $O(B)$ | $O(1)$ |
| Block splitting | $O(1)$ | $O(1)$ |
| Hash lookup / insert / remove | $O(1)$ avg, $O(A)$ worst | $O(1)$ |
| Deallocation and coalescing | $O(1)$ avg | $O(1)$ |
| History record / read | $O(1)$ | $O(1)$ |
| Compaction | $O(B)$ | $O(1)$ |
| Memory map / statistics | $O(B)$ | $O(1)$ |
| Invariant validation | $O(B + A)$ | $O(1)$ |

---

## Scope and Limitations

- Models a single fixed-capacity contiguous address space using integer units.
- Does not simulate paging, segmentation, virtual memory, or hardware alignment padding.
- Intended for simulation and learning rather than replacing system allocators such as `malloc()`.

---

## License

Released under the [MIT License](LICENSE).

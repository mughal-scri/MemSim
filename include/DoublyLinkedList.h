#ifndef DOUBLY_LINKED_LIST_H
#define DOUBLY_LINKED_LIST_H

#include "MemoryBlock.h"

// Custom doubly linked list managing MemoryBlock nodes in ascending address order.
// Invariant: The DoublyLinkedList exclusively owns all MemoryBlock instances and is
// solely responsible for their allocation and deallocation.
class DoublyLinkedList {
private:
    MemoryBlock* head_;
    MemoryBlock* tail_;
    int count_;

public:
    DoublyLinkedList();
    ~DoublyLinkedList();

    // Disable copy construction and copy assignment to enforce single ownership of raw pointers
    DoublyLinkedList(const DoublyLinkedList&) = delete;
    DoublyLinkedList& operator=(const DoublyLinkedList&) = delete;

    // Resets the list and initializes it with a single free block spanning [0, capacity)
    void init(int capacity);

    // Frees all allocated MemoryBlock nodes and resets head, tail, and count
    void clear();

    // Inserts a new node directly after the given target node.
    // If target is nullptr and the list is empty, the new node becomes head and tail.
    // Returns a pointer to the newly allocated MemoryBlock, or nullptr on failure.
    MemoryBlock* insertAfter(MemoryBlock* target, int startAddress, int size, bool isFree = true, int allocationID = FREE_ID);

    // Inserts a new node at the very beginning of the list.
    // Returns a pointer to the new head node.
    MemoryBlock* insertHead(int startAddress, int size, bool isFree = true, int allocationID = FREE_ID);

    // Appends a new node to the end of the list.
    // Returns a pointer to the new tail node.
    MemoryBlock* append(int startAddress, int size, bool isFree = true, int allocationID = FREE_ID);

    // Removes and deletes the specified node from the list, reconnecting neighboring pointers.
    // Returns true if the node was successfully unlinked and freed; false if node is nullptr.
    bool remove(MemoryBlock* node);

    // Accessors
    MemoryBlock* getHead() const { return head_; }
    MemoryBlock* getTail() const { return tail_; }
    int getCount() const { return count_; }
    bool isEmpty() const { return head_ == nullptr; }
};

#endif // DOUBLY_LINKED_LIST_H

#include "DoublyLinkedList.h"

DoublyLinkedList::DoublyLinkedList()
    : head_(nullptr), tail_(nullptr), count_(0) {}

DoublyLinkedList::~DoublyLinkedList() {
    clear();
}

void DoublyLinkedList::clear() {
    // Traverse the list from head to tail. We save current->next before deleting current
    // so we never dereference a freed pointer.
    MemoryBlock* current = head_;
    while (current != nullptr) {
        MemoryBlock* nextNode = current->next;
        delete current;
        current = nextNode;
    }
    head_ = nullptr;
    tail_ = nullptr;
    count_ = 0;
}

void DoublyLinkedList::init(int capacity) {
    // Clear any existing blocks to prevent memory leaks before establishing a new layout
    clear();

    if (capacity <= 0) {
        return;
    }

    // Allocate the single initial free block representing the entire address space [0, capacity).
    // It has neither predecessor nor successor.
    MemoryBlock* initialBlock = new MemoryBlock(0, capacity, true, FREE_ID);
    head_ = initialBlock;
    tail_ = initialBlock;
    count_ = 1;
}

MemoryBlock* DoublyLinkedList::insertHead(int startAddress, int size, bool isFree, int allocationID) {
    MemoryBlock* newNode = new MemoryBlock(startAddress, size, isFree, allocationID);
    if (head_ == nullptr) {
        // List was empty: newNode is both head and tail
        head_ = newNode;
        tail_ = newNode;
    } else {
        // Prepend before current head: newNode becomes the predecessor of head_
        newNode->next = head_;
        head_->prev = newNode;
        head_ = newNode;
    }
    count_++;
    return newNode;
}

MemoryBlock* DoublyLinkedList::insertAfter(MemoryBlock* target, int startAddress, int size, bool isFree, int allocationID) {
    // If target is null, we can only insert if the list is currently empty
    if (target == nullptr) {
        if (head_ == nullptr) {
            return insertHead(startAddress, size, isFree, allocationID);
        }
        return nullptr;
    }

    MemoryBlock* newNode = new MemoryBlock(startAddress, size, isFree, allocationID);

    // Connect newNode to its left neighbor (target) and right neighbor (target->next)
    newNode->prev = target;
    newNode->next = target->next;

    if (target->next != nullptr) {
        // Target is not the tail: update successor's back-pointer to point to newNode
        target->next->prev = newNode;
    } else {
        // Target was the tail: newNode becomes the new tail of the list
        tail_ = newNode;
    }

    // Connect target's forward pointer to newNode
    target->next = newNode;
    count_++;

    return newNode;
}

MemoryBlock* DoublyLinkedList::append(int startAddress, int size, bool isFree, int allocationID) {
    if (tail_ == nullptr) {
        return insertHead(startAddress, size, isFree, allocationID);
    }
    return insertAfter(tail_, startAddress, size, isFree, allocationID);
}

bool DoublyLinkedList::remove(MemoryBlock* node) {
    if (node == nullptr) {
        return false;
    }

    // Rewire predecessor's next pointer
    if (node->prev != nullptr) {
        // Node is not head: bypass node by linking predecessor directly to successor
        node->prev->next = node->next;
    } else {
        // Node is head: successor becomes the new head of the list
        head_ = node->next;
    }

    // Rewire successor's prev pointer
    if (node->next != nullptr) {
        // Node is not tail: bypass node by linking successor directly to predecessor
        node->next->prev = node->prev;
    } else {
        // Node is tail: predecessor becomes the new tail of the list
        tail_ = node->prev;
    }

    // The list owns MemoryBlock nodes; delete node to prevent memory leaks
    delete node;
    count_--;

    return true;
}

#include "ds/DotLinkedList.h"

#include <new>

namespace pacman {

DotLinkedList::DotLinkedList() : head_(nullptr), count_(0) {}

DotLinkedList::~DotLinkedList() {
    free();
}

void DotLinkedList::init() {
    free();
}

bool DotLinkedList::insert(Dot pos) {
    ListNode* node = new (std::nothrow) ListNode;
    if (node == nullptr) {
        return false;
    }
    node->pos = pos;
    node->next = head_;
    head_ = node;
    ++count_;
    return true;
}

bool DotLinkedList::remove(Dot pos) {
    ListNode* prev = nullptr;
    ListNode* cur = head_;
    while (cur != nullptr) {
        if (cur->pos == pos) {
            if (prev == nullptr) {
                head_ = cur->next;
            } else {
                prev->next = cur->next;
            }
            delete cur;
            --count_;
            return true;
        }
        prev = cur;
        cur = cur->next;
    }
    return false;
}

bool DotLinkedList::contains(Dot pos) const {
    ListNode* cur = head_;
    while (cur != nullptr) {
        if (cur->pos == pos) {
            return true;
        }
        cur = cur->next;
    }
    return false;
}

void DotLinkedList::free() {
    ListNode* cur = head_;
    while (cur != nullptr) {
        ListNode* next = cur->next;
        delete cur;
        cur = next;
    }
    head_ = nullptr;
    count_ = 0;
}

}  // namespace pacman

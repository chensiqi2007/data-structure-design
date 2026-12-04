#pragma once

#include <cstddef>

namespace pacman {

struct Dot {
    int r;
    int c;

    Dot() : r(0), c(0) {}
    Dot(int row, int col) : r(row), c(col) {}

    bool operator==(const Dot& other) const {
        return r == other.r && c == other.c;
    }
};

struct ListNode {
    Dot pos;
    ListNode* next;
};

class DotLinkedList {
public:
    DotLinkedList();
    ~DotLinkedList();

    DotLinkedList(const DotLinkedList&) = delete;
    DotLinkedList& operator=(const DotLinkedList&) = delete;

    void init();
    bool insert(Dot pos);
    bool remove(Dot pos);
    bool contains(Dot pos) const;
    int count() const { return count_; }
    void free();

    template <typename Fn>
    void forEach(Fn fn) const {
        ListNode* cur = head_;
        while (cur != nullptr) {
            fn(cur->pos);
            cur = cur->next;
        }
    }

private:
    ListNode* head_;
    int count_;
};

}  // namespace pacman

#pragma once

#include <cstddef>

namespace pacman {

// 循环队列：使用容量 Capacity（实际可存 Capacity - 1 个元素，区分空与满）
template <typename T, std::size_t Capacity>
class CircularQueue {
public:
    static_assert(Capacity > 1, "CircularQueue capacity must be > 1");

    CircularQueue() : front_(0), rear_(0) {}

    void init() {
        front_ = 0;
        rear_ = 0;
    }

    bool empty() const {
        return front_ == rear_;
    }

    bool full() const {
        return (rear_ + 1) % Capacity == front_;
    }

    std::size_t size() const {
        return (rear_ + Capacity - front_) % Capacity;
    }

    bool push(const T& item) {
        if (full()) {
            return false;
        }
        data_[rear_] = item;
        rear_ = (rear_ + 1) % Capacity;
        return true;
    }

    bool pop(T& out) {
        if (empty()) {
            return false;
        }
        out = data_[front_];
        front_ = (front_ + 1) % Capacity;
        return true;
    }

private:
    T data_[Capacity];
    std::size_t front_;
    std::size_t rear_;
};

}  // namespace pacman

#pragma once

#include <cstddef>

namespace pacman {

template <typename T, std::size_t Capacity>
class SeqList {
public:
    static_assert(Capacity > 0, "SeqList capacity must be > 0");

    SeqList() : size_(0) {}

    void init() {
        size_ = 0;
    }

    bool empty() const {
        return size_ == 0;
    }

    bool full() const {
        return size_ >= Capacity;
    }

    std::size_t size() const {
        return size_;
    }

    std::size_t capacity() const {
        return Capacity;
    }

    bool insert(std::size_t index, const T& value) {
        if (full() || index > size_) {
            return false;
        }
        for (std::size_t i = size_; i > index; --i) {
            data_[i] = data_[i - 1];
        }
        data_[index] = value;
        ++size_;
        return true;
    }

    bool append(const T& value) {
        return insert(size_, value);
    }

    bool removeAt(std::size_t index) {
        if (index >= size_) {
            return false;
        }
        for (std::size_t i = index; i + 1 < size_; ++i) {
            data_[i] = data_[i + 1];
        }
        --size_;
        return true;
    }

    T* data() { return data_; }
    const T* data() const { return data_; }

    T& operator[](std::size_t index) { return data_[index]; }
    const T& operator[](std::size_t index) const { return data_[index]; }

private:
    T data_[Capacity];
    std::size_t size_;
};

}  // namespace pacman

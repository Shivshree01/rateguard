#pragma once
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace rg {

// Fixed-capacity ring buffer: once full, each new item overwrites the OLDEST one.
// Used for the bounded traffic history, so logging can never use unbounded memory.
// push O(1), at O(1).
template <class T>
class CircularBuffer {
    std::vector<T> data_;
    std::size_t capacity_;
    std::size_t head_ = 0;  // index of the oldest item once the buffer is full

public:
    explicit CircularBuffer(std::size_t capacity) : capacity_(capacity) {
        if (capacity == 0) throw std::invalid_argument("CircularBuffer capacity must be > 0");
    }

    void push(const T& value) {
        if (data_.size() < capacity_) {
            data_.push_back(value);
        } else {
            data_[head_] = value;
            head_ = (head_ + 1) % capacity_;
        }
    }

    std::size_t size() const { return data_.size(); }
    std::size_t capacity() const { return capacity_; }
    bool empty() const { return data_.empty(); }
    bool full() const { return data_.size() == capacity_; }

    // i = 0 is the oldest item, i = size()-1 the newest.
    const T& at(std::size_t i) const {
        if (i >= data_.size()) throw std::out_of_range("CircularBuffer index out of range");
        return data_[(head_ + i) % data_.size()];
    }

    void clear() { data_.clear(); head_ = 0; }
};

}  // namespace rg
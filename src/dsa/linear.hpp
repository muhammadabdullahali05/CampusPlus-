// Queue (circular array), Stack (dynamic array) and Doubly Linked List.
#pragma once
#include <deque>
#include <vector>

namespace dsa {

// FIFO queue on a circular array; grows by doubling. O(1) enqueue / dequeue.
template <class T>
class Queue {
    std::vector<T> a_;
    size_t head_ = 0, size_ = 0;
public:
    explicit Queue(size_t capacity = 8) : a_(capacity) {}
    void enqueue(const T& item) {
        if (size_ == a_.size()) {
            std::vector<T> b(a_.size() * 2);
            for (size_t i = 0; i < size_; ++i) b[i] = a_[(head_ + i) % a_.size()];
            a_.swap(b); head_ = 0;
        }
        a_[(head_ + size_) % a_.size()] = item;
        ++size_;
    }
    bool dequeue(T& out) {
        if (!size_) return false;
        out = a_[head_]; a_[head_] = T();
        head_ = (head_ + 1) % a_.size(); --size_;
        return true;
    }
    std::vector<T> to_list() const {
        std::vector<T> out;
        for (size_t i = 0; i < size_; ++i) out.push_back(a_[(head_ + i) % a_.size()]);
        return out;
    }
    size_t capacity() const { return a_.size(); }
    size_t head() const { return head_; }
    size_t tail() const { return (head_ + size_) % a_.size(); }
    size_t size() const { return size_; }
};

// LIFO stack on a dynamic array. O(1) push / pop. Optional size limit drops the oldest.
template <class T>
class Stack {
    std::vector<T> a_;
    size_t limit_;
public:
    explicit Stack(size_t limit = 0) : limit_(limit) {}
    void push(const T& item) { a_.push_back(item); if (limit_ && a_.size() > limit_) a_.erase(a_.begin()); }
    bool pop(T& out) { if (a_.empty()) return false; out = a_.back(); a_.pop_back(); return true; }
    const T* peek() const { return a_.empty() ? nullptr : &a_.back(); }
    std::vector<T> to_list() const { return std::vector<T>(a_.rbegin(), a_.rend()); }   // top first
    size_t size() const { return a_.size(); }
};

// Ticket status timeline. O(1) append with head and tail pointers.
template <class T>
class DoublyLinkedList {
    struct Node { T data; Node* prev = nullptr; Node* next = nullptr; explicit Node(const T& d) : data(d) {} };
    Node* head_ = nullptr; Node* tail_ = nullptr; size_t size_ = 0;
public:
    DoublyLinkedList() = default;
    DoublyLinkedList(const DoublyLinkedList& o) { for (auto& x : o.to_vector()) append(x); }
    DoublyLinkedList& operator=(const DoublyLinkedList& o) { if (this != &o) { clear(); for (auto& x : o.to_vector()) append(x); } return *this; }
    ~DoublyLinkedList() { clear(); }
    void clear() { while (head_) { Node* n = head_->next; delete head_; head_ = n; } tail_ = nullptr; size_ = 0; }
    void append(const T& d) {
        Node* n = new Node(d);
        if (!tail_) head_ = tail_ = n;
        else { n->prev = tail_; tail_->next = n; tail_ = n; }
        ++size_;
    }
    std::vector<T> to_vector() const { std::vector<T> v; for (Node* n = head_; n; n = n->next) v.push_back(n->data); return v; }
    std::vector<T> reversed() const { std::vector<T> v; for (Node* n = tail_; n; n = n->prev) v.push_back(n->data); return v; }
    const T* back() const { return tail_ ? &tail_->data : nullptr; }
    size_t size() const { return size_; }
};

}  // namespace dsa

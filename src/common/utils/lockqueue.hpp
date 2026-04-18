#ifndef UTILS_LOCK_QUEUE_H
#define UTILS_LOCK_QUEUE_H

#include <condition_variable>
#include <deque>
#include <mutex>

template<typename T>
class LockQueue {
    public:
        LockQueue(std::size_t starting_size = 0);
        bool empty() const;
        void push_back(T item);
        T pop_front();    
        void clear();
        ~LockQueue() = default;
    private:
        std::deque<T> queue_;
        mutable std::mutex mx_;
        mutable std::condition_variable cv_;
};

template<typename T>
LockQueue<T>::LockQueue(std::size_t starting_size)
: queue_(std::deque<T>(starting_size)) {}

template<typename T>
bool LockQueue<T>::empty() const {
    std::lock_guard<std::mutex> lck(mx_);
    return queue_.empty();
}

template<typename T>
void LockQueue<T>::push_back(T item) {
    std::lock_guard<std::mutex> lck(mx_);
    queue_.push_back(std::move(item));
    cv_.notify_one();
}

template<typename T>
T LockQueue<T>::pop_front() {
    std::unique_lock<std::mutex> lck(mx_);
    if(queue_.empty()) cv_.wait(lck, [this](){ return !queue_.empty();});
    auto ref = std::move(queue_.front());
    queue_.pop_front();
    return std::move(ref);
}

template<typename T>
void LockQueue<T>::clear() {
    std::unique_lock<std::mutex> lck(mx_);
    queue_.clear();
}


#endif //UTILS_LOCK_QUEUE_H
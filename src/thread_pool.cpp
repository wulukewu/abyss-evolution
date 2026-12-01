#include "thread_pool.hpp"

#include <algorithm>
#include <stdexcept>

namespace abyss {

ThreadPool::ThreadPool(std::size_t workers) {
    if (workers == 0 || workers > 64) throw std::invalid_argument("Thread pool requires 1–64 workers");
    workers_.reserve(workers);
    try {
        for (std::size_t id = 0; id < workers; ++id) workers_.emplace_back([this, id] { work(id); });
    } catch (...) {
        stop();
        throw;
    }
}

ThreadPool::~ThreadPool() { stop(); }

void ThreadPool::stop() noexcept {
    {
        std::lock_guard lock(mutex_);
        stopped_ = true;
    }
    ready_.notify_all();
    for (auto& worker : workers_) worker.join();
}

void ThreadPool::run(std::size_t count, Task task) {
    if (count == 0) return;
    std::lock_guard only_caller(caller_);
    std::unique_lock lock(mutex_);
    task_ = std::move(task);
    error_ = nullptr;
    count_ = count;
    active_ = remaining_ = std::min(count, workers_.size());
    ++generation_;
    ready_.notify_all();
    complete_.wait(lock, [this] { return remaining_ == 0; });
    task_ = {};
    if (error_) std::rethrow_exception(error_);
}

void ThreadPool::work(std::size_t worker) {
    std::size_t seen = 0;
    std::unique_lock lock(mutex_);
    while (true) {
        ready_.wait(lock, [&] { return stopped_ || seen != generation_; });
        if (stopped_) return;
        seen = generation_;
        if (worker >= active_) continue;
        const auto base = count_ / active_;
        const auto extra = count_ % active_;
        const auto begin = worker * base + std::min(worker, extra);
        const auto end = begin + base + (worker < extra);
        lock.unlock();
        std::exception_ptr error;
        try {
            task_(worker, begin, end);
        } catch (...) {
            error = std::current_exception();
        }
        lock.lock();
        if (error && !error_) error_ = error;
        if (--remaining_ == 0) complete_.notify_one();
    }
}

}  // namespace abyss

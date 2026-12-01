#pragma once

#include <condition_variable>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace abyss {

// A single synchronous batch at a time. The caller's captured references stay
// valid until every participating worker has completed, including on failure.
class ThreadPool {
public:
    using Task = std::function<void(std::size_t worker, std::size_t begin, std::size_t end)>;

    explicit ThreadPool(std::size_t workers);
    ~ThreadPool();
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    void run(std::size_t count, Task task);

private:
    void work(std::size_t worker);
    void stop() noexcept;

    std::mutex caller_;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::condition_variable complete_;
    Task task_;
    std::exception_ptr error_;
    std::size_t generation_ = 0;
    std::size_t count_ = 0;
    std::size_t active_ = 0;
    std::size_t remaining_ = 0;
    bool stopped_ = false;
    std::vector<std::jthread> workers_;
};

}  // namespace abyss

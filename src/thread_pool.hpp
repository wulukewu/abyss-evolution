/**
 * @file thread_pool.hpp
 * @brief Fixed-size synchronous fork/join worker pool used by the parallel backend.
 */

#pragma once

#include <condition_variable>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace abyss {

/**
 * @brief Runs one synchronous batch at a time across pre-spawned workers.
 *
 * run() blocks until every participating worker finishes its slice; exceptions
 * inside task slices are captured and rethrown on the caller's thread, so the
 * caller's captured references stay valid through completion or failure. The
 * caller must serialize run() calls with the separate `caller_` mutex as the
 * Simulation does.
 */
class ThreadPool {
public:
    /// Slice callable receiving (worker id, begin index, end index) of this batch.
    using Task = std::function<void(std::size_t worker, std::size_t begin, std::size_t end)>;

    /**
     * @brief Spawn exactly `workers` long-lived threads.
     * @param workers Thread count in [1, 64]; anything else throws std::invalid_argument.
     */
    explicit ThreadPool(std::size_t workers);
    /** @brief Signals shutdown and joins all worker threads. */
    ~ThreadPool();
    /** @brief Copying is disabled: the pool owns live threads. */
    ThreadPool(const ThreadPool&) = delete;
    /** @brief Copy assignment is disabled alongside copy construction. */
    ThreadPool& operator=(const ThreadPool&) = delete;
    /**
     * @brief Execute one batch partitioned into contiguous near-equal ranges.
     *
     * At most min(count, worker count) workers participate; each receives one
     * contiguous `[begin, end)` slice covering `[0, count)`. Returns after all
     * slices complete, rethrowing the first recorded exception afterwards.
     *
     * @param count Total items of the batch; zero completes immediately.
     * @param task  Callable executed once per participating worker slice.
     */
    void run(std::size_t count, Task task);

private:
    /** @brief Worker loop consuming generation-scoped batches until stopped. */
    void work(std::size_t worker);
    /** @brief Break workers out of their wait loops for shutdown. */
    void stop() noexcept;

    std::mutex caller_;                  ///< Serializes overlapping run() invocations from one caller family.
    std::mutex mutex_;                   ///< Guards shared batch bookkeeping below.
    std::condition_variable ready_;      ///< Wakes workers when a new batch generation arrives.
    std::condition_variable complete_;   ///< Notifies run() that the last slice finished.
    Task task_;                          ///< Current batch payload; cleared between batches.
    std::exception_ptr error_;           ///< First exception thrown within the current batch.
    std::size_t generation_ = 0;         ///< Increments per accepted batch so idle workers detect fresh work.
    std::size_t count_ = 0;              ///< Item total of the current batch.
    std::size_t active_ = 0;             ///< Workers actually assigned slices this batch.
    std::size_t remaining_ = 0;          ///< Slices not yet completed.
    bool stopped_ = false;               ///< Latched shutdown flag observed by all workers.
    std::vector<std::thread> workers_;   ///< Owned threads spawned in constructor order.
};

}  // namespace abyss

// SPDX-License-Identifier: CC0-1.0
#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace sirkit::synthesis {

struct OracleBatchOptions {
    std::size_t threads = 1;
    std::size_t max_inputs = 1'000'000;
};

namespace detail {

// One calling thread submits batches. Workers stay idle between submissions,
// so consecutive batches can reuse them without retaining the input or oracle.
class OracleWorkers {
public:
    ~OracleWorkers()
    {
        if (workers_.empty()) return;
        {
            std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        ready_.notify_all();
    }

    void run(std::size_t thread_count, const std::function<void()>& consume)
    {
        {
            std::lock_guard lock(mutex_);
            while (workers_.size() < thread_count - 1)
                workers_.emplace_back([this, seen = generation_] { worker(seen); });
            pending_ = workers_.size();
            consume_ = &consume;
            ++generation_;
        }
        ready_.notify_all();
        consume();
        std::unique_lock lock(mutex_);
        done_.wait(lock, [&] { return pending_ == 0; });
        consume_ = nullptr;
    }

private:
    void worker(std::size_t seen)
    {
        std::unique_lock lock(mutex_);
        for (;;) {
            ready_.wait(lock, [&] { return stopping_ || generation_ != seen; });
            if (stopping_) return;
            seen = generation_;
            lock.unlock();
            (*consume_)();
            lock.lock();
            if (--pending_ == 0) done_.notify_one();
        }
    }

    std::mutex mutex_;
    std::condition_variable ready_, done_;
    std::size_t generation_ = 0, pending_ = 0;
    const std::function<void()>* consume_ = nullptr;
    bool stopping_ = false;
    std::vector<std::jthread> workers_; // Joined before the shared state is destroyed.
};

template<class Input, std::size_t Extent, class Oracle>
[[nodiscard]] auto evaluate_batch(std::span<const Input, Extent> inputs, Oracle&& oracle,
                                  OracleBatchOptions options, OracleWorkers* workers = nullptr)
{
    using Result = std::remove_cvref_t<std::invoke_result_t<Oracle&, const Input&>>;
    if (options.threads == 0) throw std::invalid_argument("oracle batch needs at least one thread");
    if (inputs.size() > options.max_inputs) throw std::length_error("oracle batch input limit exceeded");

    const auto thread_count = std::min(inputs.size(), options.threads);
    std::vector<Result> result;
    result.reserve(inputs.size());
    if (thread_count <= 1) {
        for (const auto& input : inputs) result.emplace_back(std::invoke(oracle, input));
        return result;
    }

    struct Slot {
        std::optional<Result> value;
        std::exception_ptr error;
    };
    std::vector<Slot> slots(inputs.size());
    std::atomic_size_t next{0};
    auto consume = [&] {
        for (;;) {
            const auto index = next.fetch_add(1, std::memory_order_relaxed);
            if (index >= inputs.size()) return;
            auto& slot = slots[index];
            try {
                slot.value.emplace(std::invoke(oracle, inputs[index]));
            } catch (...) {
                slot.error = std::current_exception();
            }
        }
    };
    if (workers) {
        workers->run(thread_count, consume);
    } else {
        std::vector<std::jthread> one_shot;
        one_shot.reserve(thread_count - 1);
        for (std::size_t i = 1; i < thread_count; ++i) one_shot.emplace_back(consume);
        consume();
    }
    for (auto& slot : slots) {
        if (slot.error) std::rethrow_exception(slot.error);
        result.emplace_back(std::move(*slot.value));
    }
    return result;
}

} // namespace detail

// With multiple threads, users must supply an oracle safe for concurrent calls.
// Values (and the selected exception, if any) follow the original input order.
template<class Input, std::size_t Extent, class Oracle>
[[nodiscard]] auto evaluate_oracle_batch(std::span<const Input, Extent> inputs, Oracle&& oracle,
                                         OracleBatchOptions options = {})
{
    return detail::evaluate_batch(inputs, std::forward<Oracle>(oracle), options);
}

} // namespace sirkit::synthesis

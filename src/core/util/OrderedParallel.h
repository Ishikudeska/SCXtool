#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>
#include <vector>

namespace core {

// Runs work(i) for each i below count on several threads, at most a few dozen ahead, and calls
// visit(i, result) for each on the calling thread, in order. A visit that returns false stops it.
// Results must be default-constructible; each is destroyed once visited.
template <class Work, class Visit> void forEachInOrder(std::size_t count, Work &&work, Visit &&visit)
{
    using Result = std::invoke_result_t<Work &, std::size_t>;
    const auto call = [&visit](std::size_t i, Result &result) {
        if constexpr (std::is_same_v<std::invoke_result_t<Visit &, std::size_t, Result &>, bool>) {
            return visit(i, result);
        } else {
            visit(i, result);
            return true;
        }
    };

    const unsigned threads = std::max(1u, std::min(std::thread::hardware_concurrency(), 16u));
    if (count < 2 * std::size_t(threads)) {
        for (std::size_t i = 0; i < count; ++i) {
            Result result = work(i);
            if (!call(i, result))
                return;
        }
        return;
    }

    const std::size_t window = std::size_t(threads) * 16;
    std::vector<Result> results(count);
    std::unique_ptr<std::atomic<bool>[]> ready(new std::atomic<bool>[count]);
    for (std::size_t i = 0; i < count; ++i)
        ready[i].store(false, std::memory_order_relaxed);
    std::atomic<std::size_t> next{0};
    bool stop = false;
    std::size_t visited = 0;
    std::mutex mutex;
    std::condition_variable done, consumed;

    std::vector<std::thread> workers;
    workers.reserve(threads);
    for (unsigned t = 0; t < threads; ++t) {
        workers.emplace_back([&] {
            for (;;) {
                const std::size_t i = next.fetch_add(1);
                if (i >= count)
                    return;
                {
                    std::unique_lock lock(mutex);
                    consumed.wait(lock, [&] { return stop || i < visited + window; });
                    if (stop)
                        return;
                }
                results[i] = work(i);
                {
                    std::lock_guard lock(mutex);
                    ready[i].store(true);
                }
                done.notify_all();
            }
        });
    }

    struct Join
    {
        std::function<void()> fn;
        ~Join() { fn(); }
    } join{[&] {
        {
            std::lock_guard lock(mutex);
            stop = true;
        }
        consumed.notify_all();
        for (std::thread &worker : workers)
            worker.join();
    }};

    for (std::size_t i = 0; i < count; ++i) {
        {
            std::unique_lock lock(mutex);
            done.wait(lock, [&] { return ready[i].load(); });
        }
        const bool more = call(i, results[i]);
        results[i] = Result();
        if (!more)
            return;
        {
            std::lock_guard lock(mutex);
            visited = i + 1;
        }
        consumed.notify_all();
    }
}

}

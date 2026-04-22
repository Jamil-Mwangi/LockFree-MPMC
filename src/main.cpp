#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <queue>
#include <mutex>
#include <atomic>
#include "mpmc/LockFreeQueue.hpp"

namespace {

constexpr int NUM_THREADS = 4;
constexpr int OPS_PER_THREAD = 1000000;
constexpr int TOTAL_OPS = NUM_THREADS * OPS_PER_THREAD;

template <typename T>
class MutexQueue {
public:
    void enqueue(T value) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(std::move(value));
    }

    bool dequeue(T& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            return false;
        }
        value = std::move(queue_.front());
        queue_.pop();
        return true;
    }

private:
    std::queue<T> queue_;
    std::mutex mutex_;
};

void run_lock_free_benchmark() {
    mpmc::LockFreeQueue<int> q(1024 * 64);
    std::atomic<long long> total_processed{0};
    
    auto start = std::chrono::high_resolution_clock::now();

    std::vector<std::thread> producers;
    for (int i = 0; i < NUM_THREADS; ++i) {
        producers.emplace_back([&q]() {
            for (int j = 0; j < OPS_PER_THREAD; ++j) {
                while (!q.enqueue(j)) {
                    std::this_thread::yield();
                }
            }
        });
    }

    std::vector<std::thread> consumers;
    for (int i = 0; i < NUM_THREADS; ++i) {
        consumers.emplace_back([&q, &total_processed]() {
            int val;
            for (int j = 0; j < OPS_PER_THREAD; ++j) {
                while (!q.dequeue(val)) {
                    std::this_thread::yield();
                }
                total_processed.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }

    for (auto& t : producers) t.join();
    for (auto& t : consumers) t.join();

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> diff = end - start;
    
    std::cout << "Lock-Free MPMC Queue:\n";
    std::cout << "  Time:       " << diff.count() << "s\n";
    std::cout << "  Throughput: " << (TOTAL_OPS / diff.count()) / 1e6 << " Mops/s\n\n";
}

void run_mutex_benchmark() {
    MutexQueue<int> q;
    std::atomic<long long> total_processed{0};

    auto start = std::chrono::high_resolution_clock::now();

    std::vector<std::thread> producers;
    for (int i = 0; i < NUM_THREADS; ++i) {
        producers.emplace_back([&q]() {
            for (int j = 0; j < OPS_PER_THREAD; ++j) {
                q.enqueue(j);
            }
        });
    }

    std::vector<std::thread> consumers;
    for (int i = 0; i < NUM_THREADS; ++i) {
        consumers.emplace_back([&q, &total_processed]() {
            int val;
            for (int j = 0; j < OPS_PER_THREAD; ++j) {
                while (!q.dequeue(val)) {
                    std::this_thread::yield();
                }
                total_processed.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }

    for (auto& t : producers) t.join();
    for (auto& t : consumers) t.join();

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> diff = end - start;

    std::cout << "Mutex-based Queue:\n";
    std::cout << "  Time:       " << diff.count() << "s\n";
    std::cout << "  Throughput: " << (TOTAL_OPS / diff.count()) / 1e6 << " Mops/s\n\n";
}

} // namespace

int main() {
    std::cout << "Starting High-Contention Benchmark (" << NUM_THREADS << "P/" << NUM_THREADS << "C)...\n";
    std::cout << "Total Operations: " << TOTAL_OPS << "\n\n";

    run_lock_free_benchmark();
    run_mutex_benchmark();

    return 0;
}


#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <string>

int main() {
    std::atomic<int> counter{0};         // shared numeric state (atomic)
    std::mutex print_mtx;                // protect console output (I/O is not atomic)
    std::mutex cv_mtx;                   // protect the 'ready' predicate for the condition variable
    std::condition_variable cv;
    bool ready = false;                  // guarded by cv_mtx

    // Thread 1: count up 0..20
    auto up_counter = [&]() {
        for (int i = 0; i <= 20; ++i) {
            counter.store(i, std::memory_order_relaxed);
            {
                std::lock_guard<std::mutex> lock(print_mtx);
                std::cout << "[UP]   count = " << i << '\n';
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        // notify thread 2 that counting-up is complete
        {
            std::lock_guard<std::mutex> lock(cv_mtx);
            ready = true;
        }
        cv.notify_one();
    };

    // Thread 2: wait until notified, then count down from the value thread1 reached
    auto down_counter = [&]() {
        {
            std::unique_lock<std::mutex> lk(cv_mtx);
            cv.wait(lk, [&]{ return ready; });
        }

        int start = counter.load(std::memory_order_relaxed); // should read 20
        for (int i = start; i >= 0; --i) {
            {
                std::lock_guard<std::mutex> lock(print_mtx);
                std::cout << "[DOWN] count = " << i << '\n';
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(80)); 
        }
    };

    // Create both threads (down_counter blocks until notified)
    std::thread t1(up_counter);
    std::thread t2(down_counter);

    // clean up
    t1.join();
    t2.join();

    return 0;
}

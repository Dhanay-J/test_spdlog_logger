#pragma once

#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <cstddef>

class LogQueue
{
public:
    explicit LogQueue(std::size_t max_size = 10000);

    void push(std::string message);

    std::vector<std::string> pop_many(
        std::size_t max_items = 200);

    void clear();

    std::size_t size() const;
    std::size_t dropped_count() const;

private:
    mutable std::mutex mutex_;
    std::deque<std::string> messages_;

    const std::size_t max_size_;
    std::size_t dropped_count_ = 0;
};

// Initialize the shared logging system.
void initialize_logging();

// Retrieve queued log messages.
std::vector<std::string> get_logs(
    std::size_t max_items = 200);

// Clear pending messages.
void clear_logs();

// Number of messages discarded because the queue was full.
std::size_t get_dropped_count();

// Example application function.
void log_hello(int num);
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/base_sink.h>

#include <algorithm>
#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace py = pybind11;

// Thread-safe queue shared between the spdlog sink and Python.
class LogQueue
{
public:
    explicit LogQueue(std::size_t max_size = 10000)
        : max_size_(max_size)
    {
    }

    void push(std::string message)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        // Discard the oldest message when the queue is full.
        if (messages_.size() >= max_size_)
        {
            messages_.pop_front();
            ++dropped_count_;
        }

        messages_.push_back(std::move(message));
    }

    std::vector<std::string> pop_many(std::size_t max_items = 200)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        const std::size_t count =
            std::min(max_items, messages_.size());

        std::vector<std::string> result;
        result.reserve(count);

        for (std::size_t i = 0; i < count; ++i)
        {
            result.push_back(std::move(messages_.front()));
            messages_.pop_front();
        }

        return result;
    }

    void clear()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        messages_.clear();
    }

    std::size_t dropped_count() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return dropped_count_;
    }

private:
    mutable std::mutex mutex_;
    std::deque<std::string> messages_;

    const std::size_t max_size_;
    std::size_t dropped_count_ = 0;
};

// spdlog sink: formats messages and pushes them into LogQueue.
class QueueLogSink : public spdlog::sinks::base_sink<std::mutex>
{
public:
    explicit QueueLogSink(std::shared_ptr<LogQueue> queue)
        : queue_(std::move(queue))
    {
    }

protected:
    void sink_it_(const spdlog::details::log_msg &msg) override
    {
        spdlog::memory_buf_t formatted;
        formatter_->format(msg, formatted);

        queue_->push(
            std::string(formatted.data(), formatted.size()));
    }

    void flush_() override
    {
        // Nothing to flush: messages are already in memory.
    }

private:
    std::shared_ptr<LogQueue> queue_;
};

// Module-level logger state.
// It contains no Python objects or callbacks.
namespace
{
    std::shared_ptr<LogQueue> log_queue;
    std::mutex initialization_mutex;
}

void initialize_logging()
{
    std::lock_guard<std::mutex> lock(initialization_mutex);

    if (log_queue)
        return;

    log_queue = std::make_shared<LogQueue>(10000);

    auto sink = std::make_shared<QueueLogSink>(log_queue);

    auto logger = std::make_shared<spdlog::logger>(
        "gui_logger", sink);

    logger->set_pattern(
        "[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");

    logger->set_level(spdlog::level::trace);

    spdlog::set_default_logger(std::move(logger));
}

// Retrieve and remove up to max_items messages.
std::vector<std::string> get_logs(std::size_t max_items)
{
    if (!log_queue)
        return {};

    return log_queue->pop_many(max_items);
}

void clear_logs()
{
    if (log_queue)
        log_queue->clear();
}

std::size_t get_dropped_count()
{
    if (!log_queue)
        return 0;

    return log_queue->dropped_count();
}

// Example function. Replace this with your actual C++ operations.
void log_hello(int num)
{
    spdlog::info("Hello world {}", num);
    spdlog::warn("This is a warning");
    spdlog::error("Example error message");
}

PYBIND11_MODULE(logger_module, m)
{
    m.doc() = "Thread-safe spdlog queue for Python GUI applications";

    m.def("initialize_logging", &initialize_logging);

    m.def(
        "get_logs",
        &get_logs,
        py::arg("max_items") = 200,
        "Retrieve and remove queued log messages");

    m.def("clear_logs", &clear_logs);
    m.def("get_dropped_count", &get_dropped_count);

    m.def(
        "log_hello",
        &log_hello,
        py::arg("num") = 0);
}
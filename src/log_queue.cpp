#include "app/log_queue.hpp"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/base_sink.h>

#include <algorithm>
#include <memory>
#include <mutex>
#include <utility>

// --------------------------------------------------
// LogQueue implementation
// --------------------------------------------------

LogQueue::LogQueue(std::size_t max_size)
    : max_size_(max_size)
{
}

void LogQueue::push(std::string message)
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (max_size_ == 0)
    {
        ++dropped_count_;
        return;
    }

    if (messages_.size() >= max_size_)
    {
        messages_.pop_front();
        ++dropped_count_;
    }

    messages_.push_back(std::move(message));
}

std::vector<std::string> LogQueue::pop_many(
    std::size_t max_items)
{
    std::lock_guard<std::mutex> lock(mutex_);

    const auto count = std::min(
        max_items,
        messages_.size());

    std::vector<std::string> result;
    result.reserve(count);

    for (std::size_t i = 0; i < count; ++i)
    {
        result.push_back(std::move(messages_.front()));
        messages_.pop_front();
    }

    return result;
}

void LogQueue::clear()
{
    std::lock_guard<std::mutex> lock(mutex_);
    messages_.clear();
}

std::size_t LogQueue::size() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return messages_.size();
}

std::size_t LogQueue::dropped_count() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return dropped_count_;
}

// --------------------------------------------------
// spdlog sink
// --------------------------------------------------

namespace
{

    class QueueLogSink
        : public spdlog::sinks::base_sink<std::mutex>
    {
    public:
        explicit QueueLogSink(
            std::shared_ptr<LogQueue> queue)
            : queue_(std::move(queue))
        {
        }

    protected:
        void sink_it_(
            const spdlog::details::log_msg &msg) override
        {
            spdlog::memory_buf_t formatted;
            formatter_->format(msg, formatted);

            queue_->push(
                std::string(
                    formatted.data(),
                    formatted.size()));
        }

        void flush_() override
        {
            // Messages are already stored in memory.
        }

    private:
        std::shared_ptr<LogQueue> queue_;
    };

    // --------------------------------------------------
    // Shared logging state
    // --------------------------------------------------

    struct LoggingState
    {
        std::shared_ptr<LogQueue> queue;
        std::shared_ptr<spdlog::logger> logger;

        LoggingState()
        {
            queue = std::make_shared<LogQueue>(10000);

            auto sink = std::make_shared<QueueLogSink>(queue);

            logger = std::make_shared<spdlog::logger>(
                "application",
                sink);

            logger->set_pattern(
                "[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");

            logger->set_level(spdlog::level::trace);

            spdlog::set_default_logger(logger);
        }
    };

    LoggingState &logging_state()
    {
        // Constructed once and retained for the process lifetime.
        static LoggingState state;
        return state;
    }

} // namespace

// --------------------------------------------------
// Public logging API
// --------------------------------------------------

void initialize_logging()
{
    (void)logging_state();
}

std::vector<std::string> get_logs(
    std::size_t max_items)
{
    return logging_state().queue->pop_many(max_items);
}

void clear_logs()
{
    logging_state().queue->clear();
}

std::size_t get_dropped_count()
{
    return logging_state().queue->dropped_count();
}

void log_hello(int num)
{
    initialize_logging();

    spdlog::info("Hello world {}", num);
    spdlog::warn("This is a warning");
    spdlog::error("This is an example error");
}
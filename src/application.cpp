#include "app/application.hpp"
#include "app/log_queue.hpp"
#include <spdlog/spdlog.h>

Application::Application() = default;

void Application::start()
{
    running_ = true;
    spdlog::info("Application started");
}

void Application::stop()
{
    running_ = false;
    spdlog::info("Application stopped");
}

void Application::process(int value)
{
    spdlog::info("Processing value: {}", value);
}

bool Application::is_running() const
{
    return running_;
}

std::vector<std::string> Application::get_logs()
{
    // Return messages from your thread-safe log queue.
    return ::get_logs();
}
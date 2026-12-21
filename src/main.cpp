#include "app/log_queue.hpp"

#include <iostream>
#include <thread>
#include <vector>

int main()
{
    initialize_logging();

    // Simulate logging from multiple C++ threads.
    std::vector<std::thread> workers;

    for (int i = 0; i < 4; ++i)
    {
        workers.emplace_back([i]()
                             {
            for (int j = 0; j < 5; ++j)
            {
                log_hello(i * 100 + j);
            } });
    }

    for (auto &worker : workers)
    {
        worker.join();
    }

    // Retrieve queued messages.
    auto messages = get_logs(1000);

    for (const auto &message : messages)
    {
        std::cout << message << '\n';
    }

    std::cout
        << "\nDropped messages: "
        << get_dropped_count()
        << '\n';

    return 0;
}
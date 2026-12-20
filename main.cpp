#include "spdlog/spdlog.h"
#include "spdlog/sinks/stdout_color_sinks.h"

int main(int argc, char* argv[]) {
    // Create a colored console logger and register it as the default logger
    auto console = spdlog::stdout_color_mt("console");
    spdlog::set_default_logger(console);

    const char* arg1 = (argc > 1) ? argv[1] : "world";
    int num = std::atoi(arg1);

    spdlog::info("hello world {}", num);

    // Optional: flush to ensure output is visible before exit
    spdlog::default_logger()->flush();

    return 0;
}
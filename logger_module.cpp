#include <pybind11/pybind11.h>
#include "spdlog/spdlog.h"
#include "spdlog/sinks/stdout_color_sinks.h"

void log_hello(int num)
{
    // Initialize the logger only once (if it doesn't exist yet)
    auto console = spdlog::get("console");
    if (!console)
    {
        console = spdlog::stdout_color_mt("console");
        spdlog::set_default_logger(console);
    }

    spdlog::info("hello world {}", num);
    spdlog::default_logger()->flush();
}

PYBIND11_MODULE(logger_module, m)
{
    m.def("log_hello", &log_hello, "Log hello world with a number",
          pybind11::arg("num") = 0);
}
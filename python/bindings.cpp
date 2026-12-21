#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include "app/log_queue.hpp"
#include "app/application.hpp"

namespace py = pybind11;

PYBIND11_MODULE(logger_module, m)
{
    m.doc() = "Thread-safe spdlog queue + Application bindings";

    // ---- Logging API (used by main.py) ----
    m.def("initialize_logging", &initialize_logging,
          "Initialize the shared logging system.\n:return: None");

    m.def("get_logs", &get_logs,
          py::arg("max_items") = 200,
          "Retrieve and remove queued log messages.\n:param max_items: Maximum number of logs to retrieve.\n:type max_items: int\n:return: A list of log strings.\n:rtype: list[str]");

    m.def("clear_logs", &clear_logs,
          "Clear all pending messages.\n:return: None");

    m.def("get_dropped_count", &get_dropped_count,
          "Get the number of messages discarded because the queue was full.\n:return: The count of dropped messages.\n:rtype: int");

    m.def("log_hello", &log_hello,
          py::arg("num") = 0,
          "Log a hello message with a number.\n:param num: The number to include in the log.\n:type num: int\n:return: None");

    // ---- Optional: Application class ----
    py::class_<Application>(m, "Application", "The main application class.")
        .def(py::init<>(), "Initialize the application.")
        .def("start", &Application::start,
             py::call_guard<py::gil_scoped_release>(),
             "Start the application loop.\n:return: None")
        .def("stop", &Application::stop,
             py::call_guard<py::gil_scoped_release>(),
             "Stop the application loop.\n:return: None")
        .def("process", &Application::process,
             py::arg("value"),
             py::call_guard<py::gil_scoped_release>(),
             "Process a specific value.\n:param value: The integer value to process.\n:type value: int\n:return: None")
        .def("is_running", &Application::is_running,
             "Check if the application is currently running.\n:return: True if running, False otherwise.\n:rtype: bool")
        .def("get_logs", &Application::get_logs,
             "Retrieve logs from the application instance.\n:return: A list of log strings.\n:rtype: list[str]");
}
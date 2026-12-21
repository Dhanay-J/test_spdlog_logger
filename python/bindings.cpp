#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "app/log_queue.hpp"
#include "app/application.hpp"

namespace py = pybind11;

PYBIND11_MODULE(logger_module, m)
{
    m.doc() = "Thread-safe spdlog queue + Application bindings";

    // ---- Logging API (used by main.py) ----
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

    // ---- Optional: Application class ----
    py::class_<Application>(m, "Application")
        .def(py::init<>())
        .def("start", &Application::start,
             py::call_guard<py::gil_scoped_release>())
        .def("stop", &Application::stop,
             py::call_guard<py::gil_scoped_release>())
        .def("process", &Application::process, py::arg("value"),
             py::call_guard<py::gil_scoped_release>())
        .def("is_running", &Application::is_running)
        .def("get_logs", &Application::get_logs);
}
#pragma once

#include <string>
#include <vector>
#include <memory>

class Application
{
public:
    Application();

    void start();
    void stop();

    void process(int value);

    bool is_running() const;

    std::vector<std::string> get_logs();

private:
    bool running_ = false;
};
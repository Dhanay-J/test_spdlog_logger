#include <wx/wx.h>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/base_sink.h>
#include <mutex>

// Custom sink: forwards spdlog logs to wxTextCtrl
class WxLogSink : public spdlog::sinks::base_sink<std::mutex>
{
public:
    explicit WxLogSink(wxTextCtrl *target) : textCtrl_(target) {}

protected:
    void sink_it_(const spdlog::details::log_msg &msg) override
    {
        spdlog::memory_buf_t formatted;
        formatter_->format(msg, formatted);
        wxString text = wxString::FromUTF8(formatted.data(), formatted.size());

        // Cross-thread safety: wxWidgets UI updates must occur on main thread
        wxTheApp->CallAfter([this, text]()
                            { textCtrl_->AppendText(text + "\n"); });
    }

    void flush_() override {}

private:
    wxTextCtrl *textCtrl_;
};

class MyApp : public wxApp
{
public:
    bool OnInit() override
    {
        auto *frame = new wxFrame(nullptr, wxID_ANY, "spdlog GUI Demo",
                                  wxDefaultPosition, wxSize(600, 400));
        auto *textCtrl = new wxTextCtrl(frame, wxID_ANY, "",
                                        wxDefaultPosition, wxDefaultSize,
                                        wxTE_MULTILINE | wxTE_READONLY);

        // Create custom sink and set as default logger
        auto sink = std::make_shared<WxLogSink>(textCtrl);
        auto logger = std::make_shared<spdlog::logger>("gui_logger", sink);
        spdlog::set_default_logger(logger);

        // Log output will now appear in the GUI
        spdlog::info("hello world {}", 42);
        spdlog::warn("This is a warning");
        spdlog::error("Something went wrong");

        frame->Show();
        return true;
    }
};

wxIMPLEMENT_APP(MyApp);
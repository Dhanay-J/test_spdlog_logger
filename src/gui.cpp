#include "app/log_queue.hpp"
#include <spdlog/spdlog.h>
#include <wx/wx.h>
#include <string>
#include <vector>
#include <algorithm>

// ---------------------------------------------------------------------------
// Custom Log Text Control
// ---------------------------------------------------------------------------
class LogTextCtrl : public wxTextCtrl
{
public:
    LogTextCtrl(wxWindow *parent, wxWindowID id, const wxString &value = wxEmptyString,
                const wxPoint &pos = wxDefaultPosition, const wxSize &size = wxDefaultSize,
                long style = wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL)
        : wxTextCtrl(parent, id, value, pos, size, style)
    {
    }

    void AppendLogs(const std::vector<std::string> &messages)
    {
        if (messages.empty())
            return;

        // Freeze to prevent flickering during bulk updates
        Freeze();

        for (const auto &msg : messages)
        {
            // Convert std::string to wxString (UTF-8 safe)
            AppendText(wxString::FromUTF8(msg.c_str()));
        }

        // Scroll to bottom
        ShowPosition(GetLastPosition());

        Thaw();
    }
};

// ---------------------------------------------------------------------------
// Main Frame
// ---------------------------------------------------------------------------
class LoggerFrame : public wxFrame
{
public:
    LoggerFrame()
        : wxFrame(nullptr, wxID_ANY, "spdlog wxWidgets Demo", wxDefaultPosition, wxSize(900, 600))
    {
        // Ensure shared logging state exists
        initialize_logging();

        // Create a panel to hold controls
        wxPanel *panel = new wxPanel(this);
        wxBoxSizer *mainSizer = new wxBoxSizer(wxVERTICAL);

        // --- Log Display Area ---
        m_logCtrl = new LogTextCtrl(panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
        mainSizer->Add(m_logCtrl, 1, wxEXPAND | wxALL, 5);

        // --- Controls Area ---
        wxBoxSizer *controlSizer = new wxBoxSizer(wxHORIZONTAL);

        controlSizer->Add(new wxStaticText(panel, wxID_ANY, "Number:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);

        m_numEntry = new wxTextCtrl(panel, wxID_ANY, "42", wxDefaultPosition, wxSize(100, -1));
        controlSizer->Add(m_numEntry, 0, wxRIGHT, 5);

        wxButton *logBtn = new wxButton(panel, wxID_ANY, "Log");
        controlSizer->Add(logBtn, 0, wxRIGHT, 5);
        logBtn->Bind(wxEVT_BUTTON, &LoggerFrame::OnLog, this);

        wxButton *clearBtn = new wxButton(panel, wxID_ANY, "Clear");
        controlSizer->Add(clearBtn, 0, wxRIGHT, 5);
        clearBtn->Bind(wxEVT_BUTTON, &LoggerFrame::OnClear, this);

        m_droppedLabel = new wxStaticText(panel, wxID_ANY, "Dropped: 0");
        controlSizer->Add(m_droppedLabel, 0, wxALIGN_CENTER_VERTICAL);

        mainSizer->Add(controlSizer, 0, wxEXPAND | wxALL, 5);

        panel->SetSizer(mainSizer);

        // Start a timer to poll logs from C++ queue
        m_timer = new wxTimer(this);
        Bind(wxEVT_TIMER, &LoggerFrame::OnTimer, this);
        m_timer->Start(50); // Poll every 50ms
    }

private:
    void OnTimer(wxTimerEvent &event)
    {
        // Drain up to 200 messages per tick
        auto messages = get_logs(200);
        if (!messages.empty())
        {
            m_logCtrl->AppendLogs(messages);
        }

        // Update dropped count
        size_t dropped = get_dropped_count();
        m_droppedLabel->SetLabel(wxString::Format("Dropped: %zu", dropped));
    }

    void OnLog(wxCommandEvent &event)
    {
        wxString text = m_numEntry->GetValue();
        int num = 0;
        try
        {
            num = std::stoi(text.ToStdString());
        }
        catch (...)
        {
            num = 0;
        }
        log_hello(num);
    }

    void OnClear(wxCommandEvent &event)
    {
        clear_logs();
        m_logCtrl->Clear();
        m_droppedLabel->SetLabel("Dropped: 0");
    }

    LogTextCtrl *m_logCtrl;
    wxTextCtrl *m_numEntry;
    wxStaticText *m_droppedLabel;
    wxTimer *m_timer;
};

// ---------------------------------------------------------------------------
// Application Class
// ---------------------------------------------------------------------------
class LoggerApp : public wxApp
{
public:
    bool OnInit() override
    {
        LoggerFrame *frame = new LoggerFrame();
        frame->Show(true);
        return true;
    }
};

// ---------------------------------------------------------------------------
// Main Entry Point
// ---------------------------------------------------------------------------
wxIMPLEMENT_APP(LoggerApp);
#include "app/log_queue.hpp"
#include <spdlog/spdlog.h>
#include "raylib.h"
#include <string>
#include <vector>
#include <sstream>
#include <cmath> // Add this for fmod()

// ---------------------------------------------------------------------------
// Raylib GUI Logger
// ---------------------------------------------------------------------------

int main()
{
    // Ensure shared logging state exists
    initialize_logging();

    // Window dimensions
    const int screenWidth = 900;
    const int screenHeight = 600;

    InitWindow(screenWidth, screenHeight, "spdlog Raylib Demo");
    SetTargetFPS(60);

    // UI State
    char numBuffer[256] = "42";
    std::vector<std::string> logMessages;
    size_t droppedCount = 0;

    // Scroll offset for log display
    float scrollOffset = 0.0f;
    const int logAreaY = 50;
    const int logAreaHeight = screenHeight - 150;
    const int lineHeight = 20;

    while (!WindowShouldClose())
    {
        // Drain logs from C++ queue
        auto newMessages = get_logs(200);
        if (!newMessages.empty())
        {
            for (const auto &msg : newMessages)
            {
                logMessages.push_back(msg);
            }
            // Auto-scroll to bottom when new messages arrive
            scrollOffset = static_cast<float>(std::max(0, static_cast<int>(logMessages.size()) * lineHeight - logAreaHeight));
        }

        // Update dropped count
        droppedCount = get_dropped_count();

        BeginDrawing();
        ClearBackground(RAYWHITE);

        // Title
        DrawText("spdlog Raylib Demo", 10, 10, 20, DARKGRAY);

        // Log Display Area
        DrawRectangle(10, logAreaY, screenWidth - 20, logAreaHeight, LIGHTGRAY);

        // Calculate visible range based on scroll
        int startLine = static_cast<int>(scrollOffset / lineHeight);
        int endLine = std::min(static_cast<int>(logMessages.size()), startLine + (logAreaHeight / lineHeight) + 1);

        for (int i = startLine; i < endLine && i < static_cast<int>(logMessages.size()); ++i)
        {
            // Fix: Use fmod() for floating-point modulo
            int yPos = logAreaY + 5 + (i - startLine) * lineHeight - static_cast<int>(fmod(scrollOffset, lineHeight));
            DrawText(logMessages[i].c_str(), 15, yPos, 16, BLACK);
        }

        // Scrollbar
        if (static_cast<int>(logMessages.size()) * lineHeight > logAreaHeight)
        {
            float scrollbarHeight = static_cast<float>(logAreaHeight) * logAreaHeight /
                                    (static_cast<float>(logMessages.size()) * lineHeight);
            float scrollbarY = logAreaY + (scrollOffset / (static_cast<float>(logMessages.size()) * lineHeight)) * logAreaHeight;
            DrawRectangle(screenWidth - 20, scrollbarY, 10, scrollbarHeight, GRAY);
        }

        // Controls Area
        DrawRectangle(10, screenHeight - 90, screenWidth - 20, 80, LIGHTGRAY);

        // Label
        DrawText("Number:", 20, screenHeight - 75, 16, BLACK);

        // Text input box
        DrawRectangle(100, screenHeight - 80, 100, 25, WHITE);
        DrawRectangleLines(100, screenHeight - 80, 100, 25, BLACK);
        DrawText(numBuffer, 105, screenHeight - 77, 16, BLACK);

        // Log button
        Rectangle logBtn = {220, screenHeight - 80, 80, 25};
        DrawRectangleRec(logBtn, GREEN);
        DrawText("Log", 235, screenHeight - 75, 16, WHITE);

        // Clear button
        Rectangle clearBtn = {320, screenHeight - 80, 80, 25};
        DrawRectangleRec(clearBtn, RED);
        DrawText("Clear", 330, screenHeight - 75, 16, WHITE);

        // Dropped count
        std::string droppedText = "Dropped: " + std::to_string(droppedCount);
        DrawText(droppedText.c_str(), 420, screenHeight - 75, 16, BLACK);

        EndDrawing();

        // Handle mouse clicks
        Vector2 mousePoint = GetMousePosition();

        // Log button click
        if (CheckCollisionPointRec(mousePoint, logBtn) && IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
        {
            int num = 0;
            try
            {
                num = std::stoi(numBuffer);
            }
            catch (...)
            {
                num = 0;
            }
            log_hello(num);
        }

        // Clear button click
        if (CheckCollisionPointRec(mousePoint, clearBtn) && IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
        {
            clear_logs();
            logMessages.clear();
            scrollOffset = 0.0f;
        }

        // Text input handling (simple character input)
        int key = GetCharPressed();
        while (key > 0)
        {
            if ((key >= 32) && (key <= 125) && (strlen(numBuffer) < 255))
            {
                strcat(numBuffer, TextFormat("%c", key));
            }
            key = GetCharPressed();
        }

        // Backspace
        if (IsKeyPressed(KEY_BACKSPACE) && strlen(numBuffer) > 0)
        {
            numBuffer[strlen(numBuffer) - 1] = '\0';
        }

        // Mouse wheel scrolling
        float wheel = GetMouseWheelMove();
        if (wheel != 0)
        {
            scrollOffset -= wheel * lineHeight * 3;
            scrollOffset = std::max(0.0f, scrollOffset);
            float maxScroll = std::max(0.0f, static_cast<float>(logMessages.size()) * lineHeight - logAreaHeight);
            scrollOffset = std::min(scrollOffset, maxScroll);
        }
    }

    CloseWindow();
    return 0;
}
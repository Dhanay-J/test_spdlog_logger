#include "app/log_queue.hpp"
#include "assets/font.hpp" // Ensure this header exists with Roboto_font[] and Roboto_font_len
#include <spdlog/spdlog.h>
#include "raylib.h"
#include <string>
#include <vector>
#include <cmath>

// Helper to load font from memory with better filtering
Font LoadCrispFont(const unsigned char *data, int dataSize, int fontSize)
{
    // 1. Load the font from memory
    Font font = LoadFontFromMemory(".ttf", data, dataSize, fontSize, NULL, 0);

    // 2. CRITICAL FIX: Set the texture filter to Bilinear for smooth scaling
    // This prevents the "blocky" or "blurry" look when drawing text.
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);

    return font;
}

int main()
{
    initialize_logging();

    const int screenWidth = 900;
    const int screenHeight = 600;

    InitWindow(screenWidth, screenHeight, "spdlog Raylib Demo");
    SetTargetFPS(60);

    // Load font at a higher resolution (64) for crisp rendering
    // Even if we draw it smaller, it will remain sharp.
    Font font = LoadCrispFont(Roboto_font, Roboto_font_len, 32);

    // UI State
    char numBuffer[256] = "42";
    std::vector<std::string> logMessages;
    size_t droppedCount = 0;

    float scrollOffset = 0.0f;
    const int logAreaY = 50;
    const int logAreaHeight = screenHeight - 150;

    // Display sizes
    const int titleSize = 24;
    const int textSize = 16;
    const int lineHeight = 20;

    while (!WindowShouldClose())
    {
        auto newMessages = get_logs(200);
        if (!newMessages.empty())
        {
            for (const auto &msg : newMessages)
            {
                logMessages.push_back(msg);
            }
            scrollOffset = static_cast<float>(std::max(0, static_cast<int>(logMessages.size()) * lineHeight - logAreaHeight));
        }

        droppedCount = get_dropped_count();

        BeginDrawing();
        ClearBackground(RAYWHITE);

        // Title: Drawn at 24px, but font was loaded at 64px -> Crisp!
        DrawTextEx(font, "spdlog Raylib Demo", (Vector2){10, 10}, titleSize, 2, DARKGRAY);

        DrawRectangle(10, logAreaY, screenWidth - 20, logAreaHeight, LIGHTGRAY);

        int startLine = static_cast<int>(scrollOffset / lineHeight);
        int endLine = std::min(static_cast<int>(logMessages.size()), startLine + (logAreaHeight / lineHeight) + 1);

        for (int i = startLine; i < endLine && i < static_cast<int>(logMessages.size()); ++i)
        {
            int yPos = logAreaY + 5 + (i - startLine) * lineHeight - static_cast<int>(fmod(scrollOffset, lineHeight));
            // Log text: Drawn at 16px, but font was loaded at 64px -> Crisp!
            DrawTextEx(font, logMessages[i].c_str(), (Vector2){15, static_cast<float>(yPos)}, textSize, 1, BLACK);
        }

        // Scrollbar logic
        if (static_cast<int>(logMessages.size()) * lineHeight > logAreaHeight)
        {
            float scrollbarHeight = static_cast<float>(logAreaHeight) * logAreaHeight /
                                    (static_cast<float>(logMessages.size()) * lineHeight);
            float scrollbarY = logAreaY + (scrollOffset / (static_cast<float>(logMessages.size()) * lineHeight)) * logAreaHeight;
            DrawRectangle(screenWidth - 20, scrollbarY, 10, scrollbarHeight, GRAY);
        }

        DrawRectangle(10, screenHeight - 90, screenWidth - 20, 80, LIGHTGRAY);

        DrawTextEx(font, "Number:", (Vector2){20, screenHeight - 75}, textSize, 1, BLACK);

        DrawRectangle(100, screenHeight - 80, 100, 25, WHITE);
        DrawRectangleLines(100, screenHeight - 80, 100, 25, BLACK);
        DrawTextEx(font, numBuffer, (Vector2){105, screenHeight - 77}, textSize, 1, BLACK);

        Rectangle logBtn = {220, screenHeight - 80, 80, 25};
        DrawRectangleRec(logBtn, GREEN);
        DrawTextEx(font, "Log", (Vector2){235, screenHeight - 75}, textSize, 1, WHITE);

        Rectangle clearBtn = {320, screenHeight - 80, 80, 25};
        DrawRectangleRec(clearBtn, RED);
        DrawTextEx(font, "Clear", (Vector2){330, screenHeight - 75}, textSize, 1, WHITE);

        std::string droppedText = "Dropped: " + std::to_string(droppedCount);
        DrawTextEx(font, droppedText.c_str(), (Vector2){420, screenHeight - 75}, textSize, 1, BLACK);

        EndDrawing();

        Vector2 mousePoint = GetMousePosition();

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

        if (CheckCollisionPointRec(mousePoint, clearBtn) && IsMouseButtonReleased(MOUSE_LEFT_BUTTON))
        {
            clear_logs();
            logMessages.clear();
            scrollOffset = 0.0f;
        }

        int key = GetCharPressed();
        while (key > 0)
        {
            if ((key >= 32) && (key <= 125) && (strlen(numBuffer) < 255))
            {
                strcat(numBuffer, TextFormat("%c", key));
            }
            key = GetCharPressed();
        }

        if (IsKeyPressed(KEY_BACKSPACE) && strlen(numBuffer) > 0)
        {
            numBuffer[strlen(numBuffer) - 1] = '\0';
        }

        float wheel = GetMouseWheelMove();
        if (wheel != 0)
        {
            scrollOffset -= wheel * lineHeight * 3;
            scrollOffset = std::max(0.0f, scrollOffset);
            float maxScroll = std::max(0.0f, static_cast<float>(logMessages.size()) * lineHeight - logAreaHeight);
            scrollOffset = std::min(scrollOffset, maxScroll);
        }
    }

    UnloadFont(font);
    CloseWindow();
    return 0;
}
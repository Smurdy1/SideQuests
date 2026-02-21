#include <C:\Users\blais\vcpkg\installed\x64-windows\include\raylib.h>
#define WIN32_LEAN_AND_MEAN
#define CloseWindow Raylib_CloseWindow
#define ShowCursor Raylib_ShowCursor
#define Rectangle Raylib_Rectangle

#include <windows.h>
#undef CloseWindow
#undef ShowCursor
#undef Rectangle
#undef DrawTextEx

#include <fstream>
#include <string>
#include <vector>
#include <ctime>
#include <sstream>
#include <shellapi.h>

const char* POS_FILE = "widget_position.txt";
const char* QUEST_FILE = "list.txt";
const char* CURRENT_QUEST_FILE = "current_quest.txt";

constexpr int fontSize = 25;
constexpr int padding = 10;
constexpr int lineSpacing = -3;

// === Utility ===

std::vector<std::string> WrapTextLines(const std::string& input, int maxWidth, int fontSize, Font font) {
    std::istringstream words(input);
    std::string word, line;
    std::vector<std::string> result;
    int spaceWidth = MeasureTextEx(font, " ", fontSize, 1).x;

    while (words >> word) {
        std::string testLine = line.empty() ? word : line + " " + word;
        int lineWidth = MeasureTextEx(font, testLine.c_str(), fontSize, 1).x;

        if (lineWidth > maxWidth) {
            result.push_back(line);
            line = word;
        } else {
            line = testLine;
        }
    }

    if (!line.empty()) result.push_back(line);
    return result;
}

Vector2 LoadWindowPosition() {
    std::ifstream in(POS_FILE);
    Vector2 pos = { 100, 100 };
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("x=", 0) == 0) pos.x = std::stof(line.substr(2));
        if (line.rfind("y=", 0) == 0) pos.y = std::stof(line.substr(2));
    }
    return pos;
}

void SaveWindowPosition(HWND hwnd) {
    RECT rect;
    GetWindowRect(hwnd, &rect);
    std::ofstream out(POS_FILE);
    out << "x=" << rect.left << "\n";
    out << "y=" << rect.top << "\n";
}

std::string GetCurrentDateString() {
    time_t now = time(NULL);
    tm localTime;
    localtime_s(&localTime, &now);
    char buf[11];
    strftime(buf, sizeof(buf), "%Y-%m-%d", &localTime);
    return std::string(buf);
}

std::vector<std::string> LoadQuestList(const std::string& filename) {
    std::vector<std::string> quests;
    std::ifstream file(filename);
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty()) quests.push_back(line);
    }
    
    return quests;
}

bool LoadCurrentQuest(std::string& outDate, int& outIndex, std::string& outText) {
    std::ifstream in(CURRENT_QUEST_FILE);
    if (!in.is_open()) return false;

    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("date=", 0) == 0) outDate = line.substr(5);
        else if (line.rfind("index=", 0) == 0) outIndex = std::stoi(line.substr(6));
        else if (line.rfind("text=", 0) == 0) outText = line.substr(5);
    }
    return true;
}

void SaveCurrentQuest(const std::string& date, int index, const std::string& text) {
    std::ofstream out(CURRENT_QUEST_FILE);
    out << "date=" << date << "\n";
    out << "index=" << index << "\n";
    out << "text=" << text << "\n";
}

bool ShowContextMenu(HWND hwnd) {
    POINT pt;
    GetCursorPos(&pt);
    HMENU menu = CreatePopupMenu();
    AppendMenuA(menu, MF_STRING, 2, "Add Quest");
    AppendMenuA(menu, MF_STRING, 1, "Quit Widget");

    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(menu);

    if (cmd == 1) return true;  // Quit

    if (cmd == 2) {
        // Launch "add.exe" in the same directory
        char exePath[MAX_PATH];
        GetModuleFileNameA(NULL, exePath, MAX_PATH);

        std::string exeDir = std::string(exePath);
        size_t lastSlash = exeDir.find_last_of("\\/");
        if (lastSlash != std::string::npos)
            exeDir = exeDir.substr(0, lastSlash + 1);

        std::string addPath = exeDir + "add.exe";

        ShellExecuteA(NULL, "open", addPath.c_str(), NULL, NULL, SW_SHOWNORMAL);
    }

    return false;  // Don’t quit
}

// === Main ===

int main() {
    constexpr int screenWidth = 600;
    constexpr int screenHeight = 150;

    SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT);
    InitWindow(screenWidth, screenHeight, "Daily Side Quest");
    SetTargetFPS(60);

    HWND hwnd = (HWND)GetWindowHandle();

    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    exStyle &= ~WS_EX_APPWINDOW;
    exStyle |= WS_EX_TOOLWINDOW;
    SetWindowLong(hwnd, GWL_EXSTYLE, exStyle);

    // Position window
    Vector2 savedPos = LoadWindowPosition();
    SetWindowPos(hwnd, HWND_NOTOPMOST, (int)savedPos.x, (int)savedPos.y, screenWidth, screenHeight, SWP_SHOWWINDOW);

    // Load quests
    std::vector<std::string> quests = LoadQuestList(QUEST_FILE);
    std::string today = GetCurrentDateString();
    std::string savedDate, questText;
    int questIndex = -1;

    if (!LoadCurrentQuest(savedDate, questIndex, questText) || savedDate != today) {
        if (!quests.empty()) {
            questIndex = GetRandomValue(0, quests.size() - 1);
            questText = quests[questIndex];
            SaveCurrentQuest(today, questIndex, questText);
        } else {
            questText = "No quests available.";
        }
    }

    std::string lastCheckedDate = today;

    // Dragging
    bool dragging = false;
    Vector2 dragOffset = { 0, 0 };

    Font font = GetFontDefault();
    if (FileExists("Roboto-SemiBold.ttf")) {
        font = LoadFont("Roboto-SemiBold.ttf");
    } else {
        questText = "ERROR: arial.ttf not found.";
    }

    while (!WindowShouldClose()) {
        // Right click menu
        if (IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) {
            if (ShowContextMenu(hwnd)) break;
        }

        // Midnight check
        std::string currentDate = GetCurrentDateString();
        if (currentDate != lastCheckedDate) {
            lastCheckedDate = currentDate;
            if (!quests.empty()) {
                questIndex = GetRandomValue(0, quests.size() - 1);
                questText = quests[questIndex];
                SaveCurrentQuest(currentDate, questIndex, questText);
            } else {
                questText = "No quests available.";
            }
        }

        // Dragging
        POINT cursor;
        GetCursorPos(&cursor);

        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            dragging = true;
            RECT rect;
            GetWindowRect(hwnd, &rect);
            dragOffset = { (float)(cursor.x - rect.left), (float)(cursor.y - rect.top) };
        }

        if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
            dragging = false;
        }

        if (dragging) {
            SetWindowPos(hwnd, NULL,
                (int)(cursor.x - dragOffset.x),
                (int)(cursor.y - dragOffset.y),
                0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }

        // Render
        BeginDrawing();
        ClearBackground(BLANK);
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(DARKBLUE, 0.6f));

        std::string fullText = "Today's Quest: " + questText;
        int wrapWidth = screenWidth - 2 * padding;
        std::vector<std::string> lines = WrapTextLines(fullText, wrapWidth, fontSize, font);

        float y = 20;
        for (const std::string& line : lines) {
            DrawTextEx(font, line.c_str(), { (float)padding, y }, fontSize, 1, RAYWHITE);
            y += fontSize + lineSpacing;
        }

        EndDrawing();
    }

    SaveWindowPosition(hwnd);
    UnloadFont(font);
    CloseWindow();
    return 0;
}
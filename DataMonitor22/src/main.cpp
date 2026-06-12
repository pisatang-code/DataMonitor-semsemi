#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <conio.h>
#include <thread>
#include <atomic>
#include <chrono>
#include <iostream>
#include "DataStore.h"
#include "ConsoleUI.h"

// 방향키 확장 코드 (0x00 또는 0xE0 접두사 뒤 두 번째 바이트)
static const int XKEY_UP    = 72;
static const int XKEY_DOWN  = 80;
static const int XKEY_LEFT  = 75;
static const int XKEY_RIGHT = 77;
static const int KEY_ESC    = 27;

// 가로 스크롤 설정
static const int H_SCROLL_STEP = 10;
static const int H_SCROLL_MAX  = ConsoleUI::LOGICAL_WIDTH;

int main() {
    DataStore store;
    ConsoleUI ui;

    std::atomic<bool> running      { true  };
    std::atomic<bool> frozen       { false };
    std::atomic<int>  scrollOffset { 0     };
    std::atomic<int>  hScrollOffset{ 0     };
    std::atomic<int>  sortMode     { static_cast<int>(SortMode::BY_CATEGORY) };

    // 데이터 업데이트 스레드 (500ms 간격)
    std::thread updateThread([&]() {
        while (running) {
            if (!frozen) store.update();
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    });

    auto lastRender = std::chrono::steady_clock::now();

    while (running) {
        // 논블로킹 입력 처리
        while (_kbhit()) {
            int ch = _getch();

            if (ch == 0 || ch == 0xE0) {
                int ch2 = _getch();

                if (ch2 == XKEY_UP) {
                    int v = scrollOffset.load();
                    if (v > 0) scrollOffset.store(v - 1);
                }
                else if (ch2 == XKEY_DOWN) {
                    int maxV = std::max(0, (int)store.snapshot().size() - (ui.consoleHeight() - 9));
                    int v = scrollOffset.load();
                    if (v < maxV) scrollOffset.store(v + 1);
                }
                else if (ch2 == XKEY_LEFT) {
                    int v = hScrollOffset.load();
                    hScrollOffset.store(std::max(0, v - H_SCROLL_STEP));
                }
                else if (ch2 == XKEY_RIGHT) {
                    int v = hScrollOffset.load();
                    hScrollOffset.store(std::min(H_SCROLL_MAX, v + H_SCROLL_STEP));
                }
            }
            else {
                int lower = ch | 0x20;
                if (lower == 'q' || ch == KEY_ESC) {
                    running = false;
                }
                else if (lower == 'r') {
                    store.reset();
                }
                else if (lower == 'f') {
                    frozen = !frozen;
                }
                else if (lower == 's') {
                    sortMode.store((sortMode.load() + 1) % 4);
                }
                else if (lower == 'c') {
                    sortMode.store(static_cast<int>(SortMode::BY_CATEGORY));
                }
                else if (lower == 'h' || ch == 36) {  // H 또는 Home: 맨 왼쪽
                    hScrollOffset.store(0);
                }
                else if (lower == 'e' || ch == 35) {  // E 또는 End: 맨 오른쪽
                    hScrollOffset.store(H_SCROLL_MAX);
                }
            }
        }

        // 렌더링 (~5fps, 200ms 쓰로틀)
        auto now = std::chrono::steady_clock::now();
        long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastRender).count();
        if (ms >= 200) {
            ui.render(store,
                frozen.load(),
                scrollOffset.load(),
                static_cast<SortMode>(sortMode.load()),
                hScrollOffset.load());
            lastRender = now;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    updateThread.join();

    ui.clearScreen();
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    const wchar_t* msg = L"\nDataMonitor22 종료됨.\n";
    DWORD written = 0;
    WriteConsoleW(hOut, msg, (DWORD)wcslen(msg), &written, nullptr);
    return 0;
}

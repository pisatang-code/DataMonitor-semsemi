#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <vector>
#include "DataStore.h"

enum class SortMode { BY_NAME, BY_VALUE, BY_STATUS, BY_CATEGORY };

class ConsoleUI {
public:
    ConsoleUI();
    ~ConsoleUI();

    void render(const DataStore& store, bool frozen,
                int vScrollOffset, SortMode sort, int hScrollOffset);
    void clearScreen();

    int consoleWidth()  const;
    int consoleHeight() const;

    // 데이터 영역의 논리 너비 (가로 스크롤 상한 계산용)
    static const int LOGICAL_WIDTH = 155;

private:
    HANDLE hOut_;
    int    width_  = 120;
    int    height_ = 30;

    // 일반 출력 (물리 좌표)
    void setCursor(int x, int y);
    void setColor(WORD attr);
    void resetColor();
    void printAt(int x, int y, const std::string& utf8, WORD color);

    // 가로 스크롤 적용 출력 (논리 좌표 → 물리 좌표 클리핑)
    void printScrolled(int logX, int y, const std::string& utf8,
                       WORD color, int hOff);

    void drawFixedHeader(const DataStore& store, bool frozen);
    void drawColHeaders(int hOff);
    void drawTable(const std::vector<DataChannel>& channels,
                   int vOff, int hOff);
    void drawRow(int physRow, const DataChannel& ch, int hOff);
    void drawFixedFooter(const std::vector<DataChannel>& channels,
                         int vOff, SortMode sort, int hOff);

    std::string statusLabel(ChannelStatus s) const;
    WORD        statusColor(ChannelStatus s) const;
    std::string sparkline(const std::deque<double>& history,
                          double minV, double maxV, int nChars) const;
    std::string formatValue(double v, const std::string& unit) const;
    std::string formatTime(std::chrono::system_clock::time_point tp) const;
    std::string sortLabel(SortMode sort) const;

    // 헤더 / 푸터 고정 배경색 상수
    static const WORD CLR_HEADER = FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    static const WORD CLR_BORDER = FOREGROUND_RED  | FOREGROUND_GREEN | FOREGROUND_BLUE;
    static const WORD CLR_OK     = FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    static const WORD CLR_WARN   = FOREGROUND_RED  | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    static const WORD CLR_CRIT   = FOREGROUND_RED  | FOREGROUND_INTENSITY;
    static const WORD CLR_LABEL  = FOREGROUND_RED  | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
    static const WORD CLR_DIM    = FOREGROUND_RED  | FOREGROUND_GREEN | FOREGROUND_BLUE;
    static const WORD CLR_FROZEN = FOREGROUND_RED  | FOREGROUND_BLUE  | FOREGROUND_INTENSITY;
    static const WORD CLR_CAT    = FOREGROUND_BLUE | FOREGROUND_INTENSITY;

    int tableStartRow_ = 6;
};

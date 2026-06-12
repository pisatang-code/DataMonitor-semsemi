#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "ConsoleUI.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <vector>

// ── UTF-8 표시 너비 유틸 ──────────────────────────────────────
static int charBytes(unsigned char c) {
    if (c < 0x80) return 1;
    if (c < 0xE0) return 2;
    if (c < 0xF0) return 3;
    return 4;
}
static int charWidth(unsigned char c) {
    // 3·4바이트 UTF-8 = 한글·CJK·블록문자 → 2칸, 나머지 → 1칸
    if (c < 0x80) return 1;
    if (c < 0xE0) return 1;
    return 2;
}
static int displayWidth(const std::string& s) {
    int w = 0;
    for (size_t i = 0; i < s.size(); ) {
        unsigned char c = (unsigned char)s[i];
        w += charWidth(c);
        i += charBytes(c);
    }
    return w;
}

// targetW 표시칸에 맞도록 오른쪽 공백 패딩 (초과 시 잘라냄)
static std::string padW(const std::string& s, int targetW) {
    int w = 0;
    size_t i = 0;
    std::string r;
    while (i < s.size() && w < targetW) {
        unsigned char c = (unsigned char)s[i];
        int cw = charWidth(c), cb = charBytes(c);
        if (w + cw > targetW) break;   // 다음 문자가 경계를 넘음
        r += s.substr(i, cb);
        w += cw; i += cb;
    }
    while (w < targetW) { r += ' '; ++w; }
    return r;
}

// skipCols 표시칸 건너뛴 뒤 maxCols 표시칸만 추출
// (멀티바이트 경계에서는 공백으로 대체)
static std::string clipText(const std::string& s, int skipCols, int maxCols) {
    if (maxCols <= 0) return "";
    size_t i = 0;
    int skipped = 0;
    std::string r;

    // 1. skipCols 만큼 건너뜀
    while (i < s.size() && skipped < skipCols) {
        unsigned char c = (unsigned char)s[i];
        int cw = charWidth(c), cb = charBytes(c);
        if (skipped + cw > skipCols) {
            // 이 문자가 경계에 걸침 → 초과 부분을 공백으로
            int over = (skipped + cw) - skipCols;
            i += cb;
            for (int k = 0; k < over && (int)r.size() < maxCols; ++k) r += ' ';
            skipped = skipCols;
            break;
        }
        skipped += cw; i += cb;
    }

    // 2. maxCols 만큼 추출
    int taken = (int)r.size();   // 위에서 채운 공백 포함
    while (i < s.size() && taken < maxCols) {
        unsigned char c = (unsigned char)s[i];
        int cw = charWidth(c), cb = charBytes(c);
        if (taken + cw > maxCols) {
            // 경계 초과 → 남은 칸을 공백으로
            while (taken < maxCols) { r += ' '; ++taken; }
            break;
        }
        r += s.substr(i, cb);
        taken += cw; i += cb;
    }
    while (taken < maxCols) { r += ' '; ++taken; }
    return r;
}

// ── ConsoleUI ────────────────────────────────────────────────
ConsoleUI::ConsoleUI() {
    hOut_ = GetStdHandle(STD_OUTPUT_HANDLE);

    CONSOLE_CURSOR_INFO cci{ 1, FALSE };
    SetConsoleCursorInfo(hOut_, &cci);

    // 현재 창 크기 읽기
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (GetConsoleScreenBufferInfo(hOut_, &csbi)) {
        width_  = csbi.srWindow.Right  - csbi.srWindow.Left + 1;
        height_ = csbi.srWindow.Bottom - csbi.srWindow.Top  + 1;
    }
    width_  = std::max(width_,  60);
    height_ = std::max(height_, 20);

    // 버퍼 높이만 늘림 (너비는 창 크기 유지 — 뷰포트 이동 안 함)
    COORD bufSize{ static_cast<SHORT>(width_), 3000 };
    SetConsoleScreenBufferSize(hOut_, bufSize);

    SetConsoleTitleW(L"DataMonitor22  |  실시간 데이터 모니터");
    clearScreen();
}

ConsoleUI::~ConsoleUI() {
    CONSOLE_CURSOR_INFO cci{ 10, TRUE };
    SetConsoleCursorInfo(hOut_, &cci);
    resetColor();
}

void ConsoleUI::setCursor(int x, int y) {
    COORD c{ static_cast<SHORT>(x), static_cast<SHORT>(y) };
    SetConsoleCursorPosition(hOut_, c);
}

void ConsoleUI::setColor(WORD attr) { SetConsoleTextAttribute(hOut_, attr); }
void ConsoleUI::resetColor()        { SetConsoleTextAttribute(hOut_, CLR_BORDER); }

void ConsoleUI::clearScreen() {
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    GetConsoleScreenBufferInfo(hOut_, &csbi);
    DWORD cells = csbi.dwSize.X * csbi.dwSize.Y, written = 0;
    COORD origin{ 0, 0 };
    FillConsoleOutputCharacterA(hOut_, ' ', cells, origin, &written);
    FillConsoleOutputAttribute (hOut_, CLR_BORDER, cells, origin, &written);
    setCursor(0, 0);
}

// UTF-8 → WriteConsoleW (물리 좌표 기준)
void ConsoleUI::printAt(int x, int y, const std::string& utf8, WORD color) {
    if (utf8.empty() || x >= width_) return;
    setCursor(x, y);
    setColor(color);
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0);
    if (wlen <= 0) return;
    std::vector<wchar_t> wb(wlen);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), wb.data(), wlen);
    DWORD written = 0;
    WriteConsoleW(hOut_, wb.data(), (DWORD)wlen, &written, nullptr);
}

// 논리 좌표 → 가로 스크롤 클리핑 → 물리 좌표로 출력
// hOff: 현재 가로 스크롤 오프셋 (논리 표시칸 단위)
void ConsoleUI::printScrolled(int logX, int y, const std::string& utf8,
                               WORD color, int hOff) {
    int textDW = displayWidth(utf8);
    int logEnd = logX + textDW;
    int winEnd = hOff + width_;

    if (logEnd <= hOff || logX >= winEnd) return;   // 화면 밖

    int physX    = std::max(0, logX - hOff);
    int skipCols = std::max(0, hOff - logX);
    int maxCols  = width_ - physX;
    if (maxCols <= 0) return;

    std::string clipped = clipText(utf8, skipCols, maxCols);
    printAt(physX, y, clipped, color);
}

int ConsoleUI::consoleWidth()  const { return width_; }
int ConsoleUI::consoleHeight() const { return height_; }

// ── 포맷 헬퍼 ────────────────────────────────────────────────
std::string ConsoleUI::formatValue(double v, const std::string& unit) const {
    std::ostringstream oss;
    if      (v >= 10000.0) oss << std::fixed << std::setprecision(0) << v;
    else if (v >= 1000.0)  oss << std::fixed << std::setprecision(1) << v;
    else if (v >= 100.0)   oss << std::fixed << std::setprecision(1) << v;
    else if (v >= 10.0)    oss << std::fixed << std::setprecision(2) << v;
    else                   oss << std::fixed << std::setprecision(3) << v;
    oss << ' ' << unit;
    return oss.str();
}

std::string ConsoleUI::formatTime(std::chrono::system_clock::time_point tp) const {
    std::time_t t = std::chrono::system_clock::to_time_t(tp);
    std::tm tm_s{};
    localtime_s(&tm_s, &t);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_s);
    return buf;
}

// 상태 레이블: 표시 7칸
// 공백(1) + 한글2자(4) + 나머지(2) = 7
std::string ConsoleUI::statusLabel(ChannelStatus s) const {
    switch (s) {
    case ChannelStatus::OK:       return " 정상  ";
    case ChannelStatus::WARNING:  return " 경고! ";
    case ChannelStatus::CRITICAL: return " 위험!!";
    default:                      return " 오류  ";
    }
}
WORD ConsoleUI::statusColor(ChannelStatus s) const {
    switch (s) {
    case ChannelStatus::OK:       return CLR_OK;
    case ChannelStatus::WARNING:  return CLR_WARN;
    case ChannelStatus::CRITICAL: return CLR_CRIT;
    default:                      return CLR_DIM;
    }
}

// 블록 막대 스파크라인 (▁▂▃▄▅▆▇█)
// nChars 개의 블록 문자를 반환 (각 표시 2칸)
std::string ConsoleUI::sparkline(const std::deque<double>& history,
                                  double minV, double maxV, int nChars) const {
    static const char* blk[] = {
        "\xE2\x96\x81", "\xE2\x96\x82", "\xE2\x96\x83", "\xE2\x96\x84",
        "\xE2\x96\x85", "\xE2\x96\x86", "\xE2\x96\x87", "\xE2\x96\x88",
    };
    if (history.empty() || minV >= maxV)
        return std::string(nChars * 2, ' ');   // 공백으로 동일한 표시 너비 확보
    std::string r;
    r.reserve(nChars * 3);
    size_t start = history.size() > (size_t)nChars ? history.size() - nChars : 0;
    int pad = nChars - (int)(history.size() - start);
    // 아직 데이터가 없는 왼쪽은 공백(2칸씩)으로
    for (int k = 0; k < pad; ++k) r += "  ";
    for (size_t j = start; j < history.size(); ++j) {
        double ratio = (history[j] - minV) / (maxV - minV);
        if (ratio < 0) ratio = 0; if (ratio > 1) ratio = 1;
        r += blk[(int)(ratio * 7.999)];
    }
    return r;
}

std::string ConsoleUI::sortLabel(SortMode sort) const {
    switch (sort) {
    case SortMode::BY_NAME:     return "이름순    ";
    case SortMode::BY_VALUE:    return "값 내림순 ";
    case SortMode::BY_STATUS:   return "상태순    ";
    case SortMode::BY_CATEGORY: return "카테고리순";
    default:                    return "          ";
    }
}

// ── 논리 컬럼 레이아웃 (표시 너비, 0-indexed) ────────────────
//  x=  0 : " " + padW(이름,18) + "|"        →  20칸
//  x= 20 : " " + padW(현재값,14)             →  15칸
//  x= 35 : "|"
//  x= 36 : " " + padW(최솟값,13) + "|"      →  15칸
//  x= 51 : " " + padW(최댓값,13) + "|"      →  15칸
//  x= 66 : " " + padW(평균,13) + "|"        →  15칸
//  x= 81 : " " + spark(15개=30칸) + " |"    →  33칸  (x=81~113)
//  x=114 : statusLabel (7칸)
//  x=121 : "|"
//  x=122 : " " + category
//  총 논리 너비 ≈ 122 + 카테고리(~12) = ~134칸

// ── 고정 상단 (스크롤 없음, 창 너비 기준) ───────────────────
void ConsoleUI::drawFixedHeader(const DataStore& store, bool frozen) {
    // Row 0: 구분선
    printAt(0, 0, std::string(width_, '='), CLR_BORDER);

    // Row 1: 타이틀 (창 너비 기준 중앙 정렬)
    std::string title = " DataMonitor22 v1.0  |  실시간 데이터 모니터 ";
    if (frozen) title += " [[ 정지됨 ]] ";
    int titleX = std::max(0, (width_ - displayWidth(title)) / 2);
    // 전체 행 지우고 타이틀 출력
    printAt(0, 1, std::string(width_, ' '), CLR_BORDER);
    printAt(titleX, 1, title, frozen ? CLR_FROZEN : CLR_HEADER);

    // Row 2: 업데이트 정보
    printAt(0, 2, std::string(width_, ' '), CLR_BORDER);
    std::string timeStr  = "  업데이트: " + formatTime(store.lastUpdateTime());
    std::string countStr = "  횟수: " + std::to_string(store.totalUpdates()) + "  ";
    printAt(0, 2, timeStr, CLR_DIM);
    int cx = width_ - displayWidth(countStr);
    if (cx > displayWidth(timeStr)) printAt(cx, 2, countStr, CLR_DIM);

    // Row 3: 구분선
    printAt(0, 3, std::string(width_, '-'), CLR_BORDER);
}

// ── 컬럼 헤더 (데이터와 함께 가로 스크롤) ───────────────────
void ConsoleUI::drawColHeaders(int hOff) {
    printAt(0, 4, std::string(width_, ' '), CLR_BORDER);   // 행 지우기

    printScrolled(  0, 4, " " + padW("채널 이름",   18) + "|", CLR_LABEL, hOff);
    printScrolled( 20, 4, " " + padW("현재값",      14),        CLR_LABEL, hOff);
    printScrolled( 35, 4, "|",                                  CLR_BORDER, hOff);
    printScrolled( 36, 4, " " + padW("최솟값",      13) + "|",  CLR_LABEL, hOff);
    printScrolled( 51, 4, " " + padW("최댓값",      13) + "|",  CLR_LABEL, hOff);
    printScrolled( 66, 4, " " + padW("평균",        13) + "|",  CLR_LABEL, hOff);
    printScrolled( 81, 4, " " + padW("추이(블록막대)", 31) + " |", CLR_LABEL, hOff);
    printScrolled(114, 4, padW(" 상태", 7),                     CLR_LABEL, hOff);
    printScrolled(121, 4, "|",                                  CLR_BORDER, hOff);
    printScrolled(122, 4, " 카테고리",                          CLR_LABEL, hOff);

    printAt(0, 5, std::string(width_, '-'), CLR_BORDER);   // 구분선 (고정)
    tableStartRow_ = 6;
}

// ── 데이터 행 (가로 스크롤 적용) ────────────────────────────
void ConsoleUI::drawRow(int physRow, const DataChannel& ch, int hOff) {
    int y = tableStartRow_ + physRow;

    // 행 전체 지우기 (잔상 방지)
    printAt(0, y, std::string(width_, ' '), CLR_BORDER);

    std::string val = formatValue(ch.value,  ch.unit);
    std::string mn  = formatValue(ch.minVal, ch.unit);
    std::string mx  = formatValue(ch.maxVal, ch.unit);
    std::string avg = formatValue(ch.avg(),  ch.unit);

    double hMin = ch.minVal, hMax = ch.maxVal;
    if (hMin >= hMax) hMax = hMin + 1.0;
    // 블록 15개 → 30 표시칸
    std::string spark = sparkline(ch.history, hMin, hMax, 15);

    WORD vc = statusColor(ch.status);

    printScrolled(  0, y, " " + padW(ch.name, 18) + "|", CLR_BORDER, hOff);
    printScrolled( 20, y, " " + padW(val, 14),            vc,         hOff);
    printScrolled( 35, y, "|",                             CLR_BORDER, hOff);
    printScrolled( 36, y, " " + padW(mn,  13) + "|",      CLR_DIM,    hOff);
    printScrolled( 51, y, " " + padW(mx,  13) + "|",      CLR_DIM,    hOff);
    printScrolled( 66, y, " " + padW(avg, 13) + "|",      CLR_DIM,    hOff);
    printScrolled( 81, y, " " + spark + " |",              vc,         hOff);
    printScrolled(114, y, statusLabel(ch.status),           vc,         hOff);
    printScrolled(121, y, "|",                             CLR_BORDER, hOff);
    printScrolled(122, y, " " + ch.category,              CLR_CAT,    hOff);
}

void ConsoleUI::drawTable(const std::vector<DataChannel>& channels,
                           int vOff, int hOff) {
    int maxRows = height_ - tableStartRow_ - 3;
    int drawn   = 0;
    for (int i = 0; i < maxRows && (i + vOff) < (int)channels.size(); ++i, ++drawn)
        drawRow(i, channels[i + vOff], hOff);
    // 남은 행 지우기
    for (int i = drawn; i < maxRows; ++i)
        printAt(0, tableStartRow_ + i, std::string(width_, ' '), CLR_BORDER);
}

// ── 고정 하단 (스크롤 없음, 창 너비 기준) ───────────────────
void ConsoleUI::drawFixedFooter(const std::vector<DataChannel>& channels,
                                 int vOff, SortMode sort, int hOff) {
    int footerY = height_ - 2;
    printAt(0, footerY - 1, std::string(width_, '='), CLR_BORDER);
    printAt(0, footerY,     std::string(width_, ' '), CLR_BORDER);

    // 왼쪽: 키 안내
    std::string keys = " [Q]종료 [R]초기화 [F]정지 [S]정렬 [C]카테고리 [위/아래]세로 [좌/우]가로스크롤";
    printAt(0, footerY, padW(keys, width_), CLR_DIM);

    // 오른쪽: 정렬 + 스크롤 위치
    int visRows = std::min(height_ - tableStartRow_ - 3,
                           (int)channels.size() - vOff);
    std::string info = " 정렬:" + sortLabel(sort)
        + "  " + std::to_string(vOff + 1)
        + "-" + std::to_string(vOff + std::max(0, visRows))
        + "/" + std::to_string((int)channels.size())
        + "  →" + std::to_string(hOff) + " ";
    int infoX = width_ - displayWidth(info);
    if (infoX > displayWidth(keys)) printAt(infoX, footerY, info, CLR_WARN);
}

// ── render ───────────────────────────────────────────────────
void ConsoleUI::render(const DataStore& store, bool frozen,
                       int vScrollOffset, SortMode sort, int hScrollOffset) {
    // 창 크기 재측정
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (GetConsoleScreenBufferInfo(hOut_, &csbi)) {
        int newW = csbi.srWindow.Right  - csbi.srWindow.Left + 1;
        int newH = csbi.srWindow.Bottom - csbi.srWindow.Top  + 1;
        if (newW != width_ || newH != height_) {
            width_  = std::max(newW, 60);
            height_ = std::max(newH, 20);
            // 버퍼 너비도 맞춤
            COORD bs{ static_cast<SHORT>(width_), 3000 };
            SetConsoleScreenBufferSize(hOut_, bs);
        }
    }

    auto channels = store.snapshot();

    // 정렬
    switch (sort) {
    case SortMode::BY_NAME:
        std::sort(channels.begin(), channels.end(),
            [](const DataChannel& a, const DataChannel& b){ return a.name < b.name; });
        break;
    case SortMode::BY_VALUE:
        std::sort(channels.begin(), channels.end(),
            [](const DataChannel& a, const DataChannel& b){ return a.value > b.value; });
        break;
    case SortMode::BY_STATUS:
        std::sort(channels.begin(), channels.end(),
            [](const DataChannel& a, const DataChannel& b){
                return (int)a.status > (int)b.status; });
        break;
    case SortMode::BY_CATEGORY:
        std::sort(channels.begin(), channels.end(),
            [](const DataChannel& a, const DataChannel& b){
                return a.category != b.category
                    ? a.category < b.category : a.name < b.name; });
        break;
    }

    drawFixedHeader(store, frozen);
    drawColHeaders(hScrollOffset);
    drawTable(channels, vScrollOffset, hScrollOffset);
    drawFixedFooter(channels, vScrollOffset, sort, hScrollOffset);

    setCursor(0, height_ - 1);
}

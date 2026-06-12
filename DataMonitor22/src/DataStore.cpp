#include "DataStore.h"
#include <algorithm>
#include <cmath>

DataStore::DataStore()
    : rng_(std::random_device{}())
    , startTime_(std::chrono::steady_clock::now())
{
    initChannels();
}

void DataStore::initChannels() {
    auto add = [&](DataChannel ch) {
        ch.minVal     = ch.simBase;
        ch.maxVal     = ch.simBase;
        ch.value      = ch.simBase;
        ch.sumVal     = ch.simBase;
        ch.count      = 1;
        ch.lastUpdate = std::chrono::system_clock::now();
        ch.history.push_back(ch.simBase);
        channels_.push_back(std::move(ch));
    };

    // --- 시스템 ---
    {
        DataChannel c;
        c.name = "CPU 사용률";    c.unit = "%";    c.category = "시스템";
        c.simBase = 28.0; c.simAmpl = 18.0; c.simPeriod = 45.0; c.simPhase = 0.0;
        c.simNoise = 0.08; c.simClamp = 0.0; c.simClampH = 100.0;
        c.warnThresh = 70.0; c.critThresh = 90.0; c.highIsGood = false;
        add(c);
    }
    {
        DataChannel c;
        c.name = "메모리 사용률"; c.unit = "%";    c.category = "시스템";
        c.simBase = 55.0; c.simAmpl = 10.0; c.simPeriod = 120.0; c.simPhase = 1.2;
        c.simNoise = 0.03; c.simClamp = 0.0; c.simClampH = 100.0;
        c.warnThresh = 80.0; c.critThresh = 95.0; c.highIsGood = false;
        add(c);
    }
    {
        DataChannel c;
        c.name = "디스크 I/O";   c.unit = "MB/s"; c.category = "시스템";
        c.simBase = 40.0; c.simAmpl = 30.0; c.simPeriod = 30.0; c.simPhase = 2.1;
        c.simNoise = 0.15; c.simClamp = 0.0; c.simClampH = 500.0;
        c.warnThresh = 300.0; c.critThresh = 450.0; c.highIsGood = false;
        add(c);
    }

    // --- 네트워크 ---
    {
        DataChannel c;
        c.name = "네트워크 수신"; c.unit = "MB/s"; c.category = "네트워크";
        c.simBase = 80.0; c.simAmpl = 50.0; c.simPeriod = 20.0; c.simPhase = 0.5;
        c.simNoise = 0.12; c.simClamp = 0.0; c.simClampH = 1000.0;
        c.warnThresh = 700.0; c.critThresh = 900.0; c.highIsGood = false;
        add(c);
    }
    {
        DataChannel c;
        c.name = "네트워크 송신"; c.unit = "MB/s"; c.category = "네트워크";
        c.simBase = 60.0; c.simAmpl = 35.0; c.simPeriod = 25.0; c.simPhase = 1.8;
        c.simNoise = 0.12; c.simClamp = 0.0; c.simClampH = 1000.0;
        c.warnThresh = 700.0; c.critThresh = 900.0; c.highIsGood = false;
        add(c);
    }
    {
        DataChannel c;
        c.name = "활성 연결 수";  c.unit = "conn"; c.category = "네트워크";
        c.simBase = 320.0; c.simAmpl = 150.0; c.simPeriod = 60.0; c.simPhase = 0.3;
        c.simNoise = 0.06; c.simClamp = 0.0; c.simClampH = 1000.0;
        c.warnThresh = 700.0; c.critThresh = 900.0; c.highIsGood = false;
        add(c);
    }

    // --- 데이터베이스 ---
    {
        DataChannel c;
        c.name = "DB 쿼리 속도"; c.unit = "q/s";  c.category = "데이터베이스";
        c.simBase = 350.0; c.simAmpl = 200.0; c.simPeriod = 40.0; c.simPhase = 0.9;
        c.simNoise = 0.10; c.simClamp = 0.0; c.simClampH = 2000.0;
        c.warnThresh = 1200.0; c.critThresh = 1600.0; c.highIsGood = false;
        add(c);
    }
    {
        DataChannel c;
        c.name = "DB 연결 수";   c.unit = "conn"; c.category = "데이터베이스";
        c.simBase = 30.0; c.simAmpl = 20.0; c.simPeriod = 50.0; c.simPhase = 2.5;
        c.simNoise = 0.08; c.simClamp = 0.0; c.simClampH = 150.0;
        c.warnThresh = 80.0; c.critThresh = 120.0; c.highIsGood = false;
        add(c);
    }
    {
        DataChannel c;
        c.name = "캐시 히트율";  c.unit = "%";    c.category = "데이터베이스";
        c.simBase = 88.0; c.simAmpl = 8.0; c.simPeriod = 90.0; c.simPhase = 1.5;
        c.simNoise = 0.02; c.simClamp = 0.0; c.simClampH = 100.0;
        c.warnThresh = 75.0; c.critThresh = 60.0; c.highIsGood = true;
        add(c);
    }

    // --- 애플리케이션 ---
    {
        DataChannel c;
        c.name = "처리량";       c.unit = "req/s"; c.category = "앱";
        c.simBase = 1500.0; c.simAmpl = 600.0; c.simPeriod = 35.0; c.simPhase = 0.7;
        c.simNoise = 0.08; c.simClamp = 0.0; c.simClampH = 5000.0;
        c.warnThresh = 500.0; c.critThresh = 200.0; c.highIsGood = true;
        add(c);
    }
    {
        DataChannel c;
        c.name = "평균 지연시간"; c.unit = "ms";   c.category = "앱";
        c.simBase = 45.0; c.simAmpl = 30.0; c.simPeriod = 30.0; c.simPhase = 3.0;
        c.simNoise = 0.15; c.simClamp = 0.0; c.simClampH = 5000.0;
        c.warnThresh = 200.0; c.critThresh = 500.0; c.highIsGood = false;
        add(c);
    }
    {
        DataChannel c;
        c.name = "오류율";       c.unit = "%";    c.category = "앱";
        c.simBase = 0.3; c.simAmpl = 0.5; c.simPeriod = 70.0; c.simPhase = 1.1;
        c.simNoise = 0.20; c.simClamp = 0.0; c.simClampH = 100.0;
        c.warnThresh = 1.0; c.critThresh = 5.0; c.highIsGood = false;
        add(c);
    }
    {
        DataChannel c;
        c.name = "큐 깊이";      c.unit = "items"; c.category = "앱";
        c.simBase = 25.0; c.simAmpl = 40.0; c.simPeriod = 15.0; c.simPhase = 2.8;
        c.simNoise = 0.18; c.simClamp = 0.0; c.simClampH = 10000.0;
        c.warnThresh = 200.0; c.critThresh = 500.0; c.highIsGood = false;
        add(c);
    }
}

double DataStore::simulate(DataChannel& ch, double elapsedSec) {
    const double pi = 3.14159265358979;
    double base   = ch.simBase + ch.simAmpl * std::sin(2.0 * pi * elapsedSec / ch.simPeriod + ch.simPhase);
    double noiseV = ch.simNoise * ch.simBase * noise_(rng_);
    double val    = base + noiseV;

    // 간헐적 스파이크 (약 2% 확률)
    std::uniform_real_distribution<double> roll(0.0, 1.0);
    if (roll(rng_) < 0.02) {
        std::uniform_real_distribution<double> mag(1.5, 3.0);
        val *= mag(rng_);
    }

    if (val < ch.simClamp)  val = ch.simClamp;
    if (val > ch.simClampH) val = ch.simClampH;
    return val;
}

void DataStore::updateStatus(DataChannel& ch) {
    if (ch.highIsGood) {
        if      (ch.value >= ch.warnThresh) ch.status = ChannelStatus::OK;
        else if (ch.value >= ch.critThresh) ch.status = ChannelStatus::WARNING;
        else                                ch.status = ChannelStatus::CRITICAL;
    } else {
        if      (ch.value < ch.warnThresh)  ch.status = ChannelStatus::OK;
        else if (ch.value < ch.critThresh)  ch.status = ChannelStatus::WARNING;
        else                                ch.status = ChannelStatus::CRITICAL;
    }
}

void DataStore::update() {
    std::lock_guard<std::mutex> lock(mtx_);

    double elapsed = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - startTime_).count();

    auto now = std::chrono::system_clock::now();
    lastUpdateSys_ = now;
    ++totalUpdates_;

    for (auto& ch : channels_) {
        ch.value = simulate(ch, elapsed);
        ch.minVal = std::min(ch.minVal, ch.value);
        ch.maxVal = std::max(ch.maxVal, ch.value);
        ch.sumVal += ch.value;
        ++ch.count;
        ch.lastUpdate = now;

        ch.history.push_back(ch.value);
        if (ch.history.size() > DataChannel::HISTORY_SIZE)
            ch.history.pop_front();

        updateStatus(ch);
    }
}

void DataStore::reset() {
    std::lock_guard<std::mutex> lock(mtx_);
    startTime_    = std::chrono::steady_clock::now();
    totalUpdates_ = 0;
    for (auto& ch : channels_) {
        ch.minVal = ch.value;
        ch.maxVal = ch.value;
        ch.sumVal = ch.value;
        ch.count  = 1;
        ch.history.clear();
        ch.history.push_back(ch.value);
    }
}

std::vector<DataChannel> DataStore::snapshot() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return channels_;
}

int DataStore::totalUpdates() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return totalUpdates_;
}

std::chrono::system_clock::time_point DataStore::lastUpdateTime() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return lastUpdateSys_;
}

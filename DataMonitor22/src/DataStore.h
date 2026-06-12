#pragma once
#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <chrono>
#include <random>

enum class ChannelStatus { OK, WARNING, CRITICAL, CHAN_ERROR };

struct DataChannel {
    std::string name;
    std::string unit;
    std::string category;

    double value      = 0.0;
    double minVal     = 1e18;
    double maxVal     = -1e18;
    double sumVal     = 0.0;
    long long count   = 0;

    double warnThresh = 0.0;
    double critThresh = 0.0;
    bool   highIsGood = false;  // true = lower value triggers warning (e.g. cache hit rate)

    ChannelStatus status = ChannelStatus::OK;
    std::chrono::system_clock::time_point lastUpdate{};
    std::deque<double> history;

    static const size_t HISTORY_SIZE = 30;

    double avg() const { return count > 0 ? sumVal / count : 0.0; }

    // Simulation parameters
    double simBase   = 0.0;
    double simAmpl   = 0.0;
    double simPeriod = 60.0;
    double simPhase  = 0.0;
    double simNoise  = 0.05;
    double simClamp  = 0.0;
    double simClampH = 100.0;
};

class DataStore {
public:
    DataStore();

    void update();
    void reset();

    std::vector<DataChannel> snapshot() const;
    int  totalUpdates() const;
    std::chrono::system_clock::time_point lastUpdateTime() const;

private:
    mutable std::mutex                    mtx_;
    std::vector<DataChannel>             channels_;
    int                                  totalUpdates_  = 0;
    std::chrono::steady_clock::time_point startTime_;
    std::chrono::system_clock::time_point lastUpdateSys_;
    std::mt19937                         rng_;
    std::normal_distribution<double>     noise_{ 0.0, 1.0 };

    void   initChannels();
    double simulate(DataChannel& ch, double elapsedSec);
    void   updateStatus(DataChannel& ch);
};

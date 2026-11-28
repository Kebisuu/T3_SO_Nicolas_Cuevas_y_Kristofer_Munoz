#ifndef SIMULATOR_H
#define SIMULATOR_H

#include "disk.h"
#include "types.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <string>

struct SimulationStats {
    size_t files_created = 0;
    size_t files_deleted = 0;
    size_t logical_accesses = 0;
    size_t physical_accesses = 0;
    size_t failed_file_size_kb = 0;
    double elapsed_seconds = 0.0;
    std::string stop_reason;
};

class Simulator {
public:
    Simulator(Disk& disk, const SimulationConfig& config);

    void run();
    const SimulationStats& getStats() const;
    void printFinalReport() const;

private:
    void creatorLoop();
    void deleterLoop();
    void accessLoop();
    double elapsedSeconds() const;

    Disk& disk_;
    SimulationConfig config_;
    std::atomic<bool> running_;
    int next_file_id_;
    std::mutex mtx_;
    std::condition_variable cv_;
    SimulationStats stats_;
    std::chrono::steady_clock::time_point start_time_;
};

#endif // SIMULATOR_H

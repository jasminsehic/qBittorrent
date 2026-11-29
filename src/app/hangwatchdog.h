#pragma once

#include <atomic>
#include <cstdint>
#include <thread>

class HangWatchdog final
{
public:
    HangWatchdog() = default;
    ~HangWatchdog();

    void start();
    void heartbeat() noexcept;
    void stop() noexcept;

private:
    void run() noexcept;
    void writeDump() noexcept;

    std::atomic<std::uint64_t> m_lastHeartbeat {0};
    std::atomic<bool> m_stopping {false};
    std::thread m_thread;
};

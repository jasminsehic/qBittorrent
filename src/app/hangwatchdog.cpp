#include "hangwatchdog.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <dbghelp.h>

#include <QDateTime>
#include <QDir>
#include <QString>

using namespace std::chrono_literals;

namespace
{
    constexpr std::uint64_t HANG_TIMEOUT_MS = 30000;
}

HangWatchdog::~HangWatchdog()
{
    stop();
}

void HangWatchdog::start()
{
    m_stopping.store(false, std::memory_order_relaxed);
    heartbeat();
    m_thread = std::thread(&HangWatchdog::run, this);
}

void HangWatchdog::heartbeat() noexcept
{
    m_lastHeartbeat.store(GetTickCount64(), std::memory_order_relaxed);
}

void HangWatchdog::stop() noexcept
{
    m_stopping.store(true, std::memory_order_relaxed);
    if (m_thread.joinable())
        m_thread.join();
}

void HangWatchdog::run() noexcept
{
    while (!m_stopping.load(std::memory_order_relaxed))
    {
        Sleep(1000);
        if ((GetTickCount64() - m_lastHeartbeat.load(std::memory_order_relaxed)) >= HANG_TIMEOUT_MS)
        {
            writeDump();
            return;
        }
    }
}

void HangWatchdog::writeDump() noexcept
{
    const QString fileName = QStringLiteral("qBittorrent-hang-%1-%2.dmp")
        .arg(GetCurrentProcessId())
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    const QString dumpPath = QDir::temp().filePath(fileName);
    HANDLE dumpFile = CreateFileW(reinterpret_cast<LPCWSTR>(dumpPath.utf16())
        , GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (dumpFile == INVALID_HANDLE_VALUE)
    {
        OutputDebugStringW(L"qBittorrent hang watchdog: unable to create dump file\n");
        return;
    }

    const MINIDUMP_TYPE dumpType = static_cast<MINIDUMP_TYPE>(
        MiniDumpWithFullMemory | MiniDumpWithThreadInfo | MiniDumpWithHandleData | MiniDumpWithUnloadedModules);
    const BOOL success = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dumpFile
        , dumpType, nullptr, nullptr, nullptr);
    FlushFileBuffers(dumpFile);
    CloseHandle(dumpFile);

    OutputDebugStringW(success
        ? L"qBittorrent hang watchdog: full-memory dump written to the temporary directory\n"
        : L"qBittorrent hang watchdog: MiniDumpWriteDump failed\n");
}

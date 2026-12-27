#pragma once
// NereusSDR-original.

#include <QtGlobal>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

#include <atomic>

namespace NereusSDR::Test {

// Counts the memory faults raised in this process while it lives. Windows
// mostly swallows a fault raised while a thread ends, so a test that only
// joins the thread passes over it. Always 0 on other systems.
class ThreadEndFaults {
public:
#ifdef Q_OS_WIN
    ThreadEndFaults()
    {
        s_count = 0;
        m_handler = AddVectoredExceptionHandler(1, &ThreadEndFaults::onException);
    }
    ~ThreadEndFaults() { RemoveVectoredExceptionHandler(m_handler); }
#else
    ThreadEndFaults() { s_count = 0; }
#endif
    ThreadEndFaults(const ThreadEndFaults&) = delete;
    ThreadEndFaults& operator=(const ThreadEndFaults&) = delete;

    int count() const { return s_count.load(); }

private:
    static inline std::atomic<int> s_count{0};
#ifdef Q_OS_WIN
    static LONG WINAPI onException(EXCEPTION_POINTERS* info)
    {
        constexpr DWORD kHeapCorruption = 0xC0000374;
        const DWORD code = info->ExceptionRecord->ExceptionCode;
        if (code == EXCEPTION_ACCESS_VIOLATION || code == kHeapCorruption) {
            ++s_count;
        }
        return EXCEPTION_CONTINUE_SEARCH;
    }
    void* m_handler{nullptr};
#endif
};

} // namespace NereusSDR::Test

#include "log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace castopen {
namespace {
HANDLE g_file = INVALID_HANDLE_VALUE;
std::mutex g_mutex;

void WriteRaw(const char* text, int len) {
    OutputDebugStringA(text);
    if (g_file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(g_file, text, static_cast<DWORD>(len), &written, nullptr);
    }
}
}  // namespace

void LogInit(const std::wstring& path) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!path.empty() && g_file == INVALID_HANDLE_VALUE) {
        g_file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
                             nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }
}

void LogLine(const char* fmt, ...) {
    std::lock_guard<std::mutex> lock(g_mutex);

    SYSTEMTIME st;
    GetLocalTime(&st);
    char head[64];
    int hn = _snprintf_s(head, sizeof(head), _TRUNCATE,
                         "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute,
                         st.wSecond, st.wMilliseconds);
    WriteRaw(head, hn);

    char body[1024];
    va_list args;
    va_start(args, fmt);
    int bn = _vsnprintf_s(body, sizeof(body), _TRUNCATE, fmt, args);
    va_end(args);
    if (bn < 0) bn = static_cast<int>(sizeof(body)) - 1;
    WriteRaw(body, bn);
    WriteRaw("\r\n", 2);
}

void LogClose() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_file);
        g_file = INVALID_HANDLE_VALUE;
    }
}

}  // namespace castopen

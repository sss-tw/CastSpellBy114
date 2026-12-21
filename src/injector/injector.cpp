// injector.exe —— 把 CastSpellBy114.dll 注入运行中的 WowClassic.exe（游戏本体）。
//
// 方式：在目标进程里远程 LoadLibraryW(dll 路径)。不往游戏目录放任何文件。
//
// 用法：
//   injector.exe [dll] [pid]      一次性：注入一次就退出（不给 pid 则自动找游戏本体）
//   injector.exe --watch [dll]    守护模式：常驻后台，检测到游戏进程即自动注入，
//                                  游戏退出再启动会自动再注入；不重复注入同一进程
//   injector.exe --unload [dll]   从游戏进程卸载 DLL（停止抑制线程、恢复原保护）
//
// 本机有两个同名 WowClassic.exe（游戏本体 `_classic_era_\` 与启动器 relay `.capy\relay\`），
// 按可执行文件完整路径区分，只认本体。
#include <windows.h>
#include <tlhelp32.h>

#include <clocale>
#include <cstdio>
#include <string>

namespace {

std::wstring ToLower(std::wstring s) {
    for (auto& c : s) c = towlower(c);
    return s;
}

// 找游戏本体 WowClassic.exe 的 pid：可执行路径含 "_classic_era_" 且不含 "relay"。
DWORD FindGameProcess() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"WowClassic.exe") != 0) continue;
            HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
                                   pe.th32ProcessID);
            if (!h) continue;
            wchar_t path[MAX_PATH];
            DWORD sz = MAX_PATH;
            if (QueryFullProcessImageNameW(h, 0, path, &sz)) {
                const std::wstring low = ToLower(std::wstring(path, sz));
                if (low.find(L"_classic_era_") != std::wstring::npos &&
                    low.find(L"relay") == std::wstring::npos) {
                    pid = pe.th32ProcessID;
                }
            }
            CloseHandle(h);
            if (pid) break;
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

bool InjectLoadLibrary(DWORD pid, const std::wstring& dll_path) {
    HANDLE proc = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
            PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE, pid);
    if (!proc) {
        wprintf(L"OpenProcess 失败 err=%lu（可能需要管理员权限）\n", GetLastError());
        return false;
    }

    bool ok = false;
    const size_t bytes = (dll_path.size() + 1) * sizeof(wchar_t);
    LPVOID remote = VirtualAllocEx(proc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE,
                                   PAGE_READWRITE);
    if (remote &&
        WriteProcessMemory(proc, remote, dll_path.c_str(), bytes, nullptr)) {
        // LoadLibraryW 在 kernel32 中，地址在各进程一致。
        auto loadlib = reinterpret_cast<LPTHREAD_START_ROUTINE>(
            GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
        HANDLE th = CreateRemoteThread(proc, nullptr, 0, loadlib, remote, 0,
                                       nullptr);
        if (th) {
            WaitForSingleObject(th, 10000);
            DWORD exit_code = 0;
            GetExitCodeThread(th, &exit_code);
            // 32 位截断的模块句柄，非 0 即 LoadLibrary 成功。
            ok = exit_code != 0;
            CloseHandle(th);
            wprintf(ok ? L"注入成功\n" : L"远程 LoadLibrary 返回 0，注入失败\n");
        } else {
            wprintf(L"CreateRemoteThread 失败 err=%lu\n", GetLastError());
        }
    } else {
        wprintf(L"远程内存分配/写入失败 err=%lu\n", GetLastError());
    }

    if (remote) VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    CloseHandle(proc);
    return ok;
}

// 在目标进程里找已加载模块（按基名，如 "CastSpellBy114.dll"）的句柄。
HMODULE FindRemoteModule(DWORD pid, const wchar_t* mod_name) {
    HANDLE snap = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return nullptr;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    HMODULE h = nullptr;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, mod_name) == 0) {
                h = me.hModule;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return h;
}

// 从目标进程远程 FreeLibrary 卸载 DLL（循环到完全卸载，兼容多次注入的引用计数）。
// DLL 的 DLL_PROCESS_DETACH 会停掉抑制线程、恢复原 taint 保护。
bool UnloadFromProcess(DWORD pid, const std::wstring& mod_name) {
    if (!FindRemoteModule(pid, mod_name.c_str())) {
        wprintf(L"进程 pid=%lu 里未找到 %s（可能未注入）\n", pid, mod_name.c_str());
        return false;
    }
    HANDLE proc = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
            PROCESS_VM_READ | PROCESS_VM_WRITE,
        FALSE, pid);
    if (!proc) {
        wprintf(L"OpenProcess 失败 err=%lu\n", GetLastError());
        return false;
    }
    auto freelib = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "FreeLibrary"));
    bool gone = false;
    for (int i = 0; i < 8; ++i) {
        HMODULE hmod = FindRemoteModule(pid, mod_name.c_str());
        if (!hmod) { gone = true; break; }
        HANDLE th = CreateRemoteThread(proc, nullptr, 0, freelib, hmod, 0, nullptr);
        if (!th) {
            wprintf(L"CreateRemoteThread 失败 err=%lu\n", GetLastError());
            break;
        }
        WaitForSingleObject(th, 10000);
        CloseHandle(th);
    }
    CloseHandle(proc);
    wprintf(gone ? L"已从 pid=%lu 卸载 %s\n" : L"卸载未完成（%s 仍在）\n",
            pid, mod_name.c_str());
    return gone;
}

std::wstring BaseName(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    return pos == std::wstring::npos ? path : path.substr(pos + 1);
}

std::wstring AbsolutePath(const std::wstring& p) {
    wchar_t full[MAX_PATH];
    DWORD n = GetFullPathNameW(p.c_str(), MAX_PATH, full, nullptr);
    return n ? std::wstring(full, n) : p;
}

const wchar_t* NowStr() {
    static wchar_t buf[16];
    SYSTEMTIME t;
    GetLocalTime(&t);
    swprintf(buf, 16, L"%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);
    return buf;
}

// 守护模式：常驻扫描，发现游戏本体即注入，不重复注入同一进程。
int RunWatch(const std::wstring& dll) {
    wprintf(L"守护模式启动：每 2 秒扫描游戏本体，发现即注入。按 Ctrl+C 退出。\n");
    wprintf(L"DLL   %s\n\n", dll.c_str());
    DWORD injected = 0;  // 已注入的 pid；0 表示当前无已注入进程
    for (;;) {
        const DWORD pid = FindGameProcess();
        if (pid == 0) {
            if (injected) {
                wprintf(L"[%s] 游戏进程已退出，等待下次启动…\n", NowStr());
                injected = 0;
            }
        } else if (pid != injected) {
            wprintf(L"[%s] 发现游戏本体 pid=%lu，等待其加载后注入…\n", NowStr(), pid);
            Sleep(3000);  // 让壳/模块初始化稳定
            if (FindGameProcess() == pid) {  // 确认还在
                if (InjectLoadLibrary(pid, dll)) {
                    injected = pid;
                    wprintf(L"[%s] → 已注入 pid=%lu（该进程存活期间不再重复）\n\n",
                            NowStr(), pid);
                } else {
                    wprintf(L"[%s] → 注入失败，下轮重试\n\n", NowStr());
                }
            }
        }
        Sleep(2000);
    }
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    setlocale(LC_ALL, ".UTF-8");          // 让 wprintf 的中文按 UTF-8 输出
    setvbuf(stdout, nullptr, _IONBF, 0);  // 守护模式实时输出，不被缓冲吞掉

    std::wstring dll = L"CastSpellBy114.dll";
    bool watch = false;
    bool unload = false;
    DWORD pid = 0;

    // 解析参数：--watch/-w、--unload/-u 任意位置；其余按位置 [dll] [pid]。
    int positional = 0;
    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a == L"--watch" || a == L"-w") {
            watch = true;
            continue;
        }
        if (a == L"--unload" || a == L"-u") {
            unload = true;
            continue;
        }
        ++positional;
        if (positional == 1) {
            dll = a;
        } else if (positional == 2) {
            wchar_t* end = nullptr;
            unsigned long v = wcstoul(a.c_str(), &end, 10);
            if (end && *end == 0 && v != 0) pid = v;
        }
    }

    if (unload) {
        // 卸载只需模块基名（DLL 在内存里，磁盘文件可不存在）。
        const std::wstring mod_name = BaseName(dll);
        if (!pid) pid = FindGameProcess();
        if (!pid) {
            wprintf(L"未找到游戏本体 WowClassic.exe\n");
            return 3;
        }
        return UnloadFromProcess(pid, mod_name) ? 0 : 1;
    }

    dll = AbsolutePath(dll);
    if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wprintf(L"找不到 DLL：%s\n", dll.c_str());
        return 2;
    }

    if (watch) return RunWatch(dll);

    if (!pid) pid = FindGameProcess();
    if (!pid) {
        wprintf(L"未找到游戏本体 WowClassic.exe，请先启动客户端\n");
        return 3;
    }
    wprintf(L"目标 pid=%lu\nDLL   %s\n", pid, dll.c_str());

    return InjectLoadLibrary(pid, dll) ? 0 : 1;
}

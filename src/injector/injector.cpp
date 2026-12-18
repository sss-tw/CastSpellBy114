// injector.exe —— 把 castopen.dll 注入运行中的 WowClassic.exe。
//
// 方式：在目标进程里远程 LoadLibraryW(dll 路径)。不往游戏目录放任何文件。
// 注意（见 docs 方案第 6.2 章）：要在客户端进入登录/角色界面、
// 壳已解密且 FrameScript 就绪之后再注入。
#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <string>

namespace {

DWORD FindProcess(const wchar_t* exe_name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exe_name) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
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

std::wstring AbsolutePath(const std::wstring& p) {
    wchar_t full[MAX_PATH];
    DWORD n = GetFullPathNameW(p.c_str(), MAX_PATH, full, nullptr);
    return n ? std::wstring(full, n) : p;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    // 用法：injector.exe [dll] [WowClassic.exe | <pid>]
    // 第 2 参数为纯数字时当作 pid（本机有游戏进程 + 启动器 relay 两个同名进程，
    // 必须用 pid 精确指定游戏那个）。
    const wchar_t* target = L"WowClassic.exe";
    std::wstring dll = L"castopen.dll";
    DWORD pid = 0;
    if (argc >= 2) dll = argv[1];
    if (argc >= 3) {
        wchar_t* end = nullptr;
        unsigned long v = wcstoul(argv[2], &end, 10);
        if (end && *end == 0 && v != 0)
            pid = v;
        else
            target = argv[2];
    }

    dll = AbsolutePath(dll);
    if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wprintf(L"找不到 DLL：%s\n", dll.c_str());
        return 2;
    }

    if (!pid) pid = FindProcess(target);
    if (!pid) {
        wprintf(L"未找到进程 %s，请先启动并进到登录/角色界面\n", target);
        return 3;
    }
    wprintf(L"目标 pid=%lu\nDLL   %s\n", pid, dll.c_str());

    return InjectLoadLibrary(pid, dll) ? 0 : 1;
}

// dumper.exe —— 外部读取目标进程解密后的 .text，写盘供离线定稿特征码。
//
// 不注入 DLL，仅 OpenProcess + ReadProcessMemory，反作弊暴露更小。
// 用法：dumper.exe [WowClassic.exe] [out.bin]
#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace {

// 目标样本的 .text 段（RVA + 大小），见 offsets.h / docs 方案第 2 章。
constexpr uint32_t kTextRva = 0x00001000;
constexpr uint32_t kTextSize = 0x025CE960;
// 施法表项 CastSpellByName（RVA），用于自检样本匹配。
constexpr uint32_t kEntryCastSpellByNameRva = 0x02BB6290;

DWORD FindPid(const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exe) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

uintptr_t ModuleBase(DWORD pid, const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    uintptr_t base = 0;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, exe) == 0) {
                base = reinterpret_cast<uintptr_t>(me.modBaseAddr);
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return base;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    // 第 1 个参数若为纯数字则当作 pid（多开/有 relay 副本时精确指定）。
    const wchar_t* exe = L"WowClassic.exe";
    DWORD pid = 0;
    const wchar_t* out = L"text_decrypted.bin";
    if (argc >= 2) {
        wchar_t* end = nullptr;
        unsigned long v = wcstoul(argv[1], &end, 10);
        if (end && *end == 0 && v != 0) {
            pid = v;
        } else {
            exe = argv[1];
        }
    }
    if (argc >= 3) out = argv[2];

    if (!pid) pid = FindPid(exe);
    if (!pid) {
        wprintf(L"NOT_FOUND 未找到进程 %s\n", exe);
        return 3;
    }
    HANDLE proc = OpenProcess(
        PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!proc) {
        wprintf(L"OPEN_FAIL OpenProcess err=%lu（可能需要管理员）\n", GetLastError());
        return 4;
    }
    uintptr_t base = ModuleBase(pid, exe);
    if (!base) {
        wprintf(L"BASE_FAIL 取模块基址失败\n");
        CloseHandle(proc);
        return 5;
    }
    wprintf(L"pid=%lu base=%#llx\n", pid, static_cast<unsigned long long>(base));

    // 自检：读表项 name 指针指向的字符串，应为 "CastSpellByName"。
    uintptr_t name_ptr = 0;
    SIZE_T got = 0;
    ReadProcessMemory(proc, reinterpret_cast<LPCVOID>(base + kEntryCastSpellByNameRva),
                      &name_ptr, sizeof(name_ptr), &got);
    char name[32] = {};
    if (name_ptr) {
        ReadProcessMemory(proc, reinterpret_cast<LPCVOID>(name_ptr), name,
                          sizeof(name) - 1, &got);
    }
    wprintf(L"self-check entry name=\"%hs\"\n", name);
    if (strcmp(name, "CastSpellByName") != 0) {
        wprintf(L"CHECK_FAIL 施法表自检不符，样本/版本可能不匹配，仍继续 dump\n");
    }

    HANDLE f = CreateFileW(out, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        wprintf(L"FILE_FAIL 创建输出文件失败 err=%lu\n", GetLastError());
        CloseHandle(proc);
        return 6;
    }

    // 以文件内偏移 = RVA 写出（前 kTextRva 字节留空，便于直接按 RVA 定位）。
    SetFilePointer(f, kTextRva, nullptr, FILE_BEGIN);
    SetEndOfFile(f);
    SetFilePointer(f, kTextRva, nullptr, FILE_BEGIN);

    const uintptr_t begin = base + kTextRva;
    const size_t chunk = 1 << 20;
    static uint8_t buf[1 << 20];
    size_t total = 0, holes = 0;
    for (size_t off = 0; off < kTextSize; off += chunk) {
        SIZE_T want = min(chunk, static_cast<size_t>(kTextSize - off));
        SIZE_T rd = 0;
        if (ReadProcessMemory(proc, reinterpret_cast<LPCVOID>(begin + off), buf,
                              want, &rd) && rd) {
            DWORD wrote = 0;
            WriteFile(f, buf, static_cast<DWORD>(rd), &wrote, nullptr);
            total += wrote;
        } else {
            ++holes;
            SetFilePointer(f, static_cast<LONG>(want), nullptr, FILE_CURRENT);
        }
    }
    CloseHandle(f);
    CloseHandle(proc);
    wprintf(L"DONE 写出 %zu 字节（文件按 RVA 对齐），不可读块=%zu\n", total, holes);
    return 0;
}

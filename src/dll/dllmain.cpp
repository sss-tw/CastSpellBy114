// CastSpellBy114.dll —— 注入后在内存里把施法函数开放给游戏内 Lua。
//
// 流程（见 docs 方案第 6、7 章）：
//   DllMain(ATTACH) 只起工作线程，真正的解析/注册放线程里，
//   等壳解密完成、FrameScript 的 lua_State 就绪后再执行。
#include <windows.h>

#include <string>

#include "../common/log.h"
#include "cast_open.h"
#include "resolve.h"

namespace {

castopen::Resolved g_res;
HMODULE g_self = nullptr;

// 日志与 dump 输出到 DLL 同目录。
std::wstring SelfDir() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_self, path, MAX_PATH);
    std::wstring s(path, n);
    size_t pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : s.substr(0, pos);
}

// 日志文件名随 DLL 自身文件名，避免多个版本的 DLL 争用同一个日志文件。
std::wstring SelfLogPath() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_self, path, MAX_PATH);
    return std::wstring(path, n) + L".log";
}

// 若设置了环境变量 CASTOPEN_DUMP=1，则进入 dump 模式：
// 只把解密后的 .text 写盘供离线定稿特征码，不做注册。
bool DumpModeRequested() {
    wchar_t buf[8] = {};
    DWORD n = GetEnvironmentVariableW(L"CASTOPEN_DUMP", buf, 8);
    return n == 1 && buf[0] == L'1';
}

DWORD WINAPI Worker(LPVOID) {
    const std::wstring dir = SelfDir();
    castopen::LogInit(SelfLogPath());
    castopen::LogLine("=== castopen 工作线程启动 ===");

    g_res.module_base = castopen::GetMainModuleBase();
    castopen::LogLine("module_base=%#llx",
                      static_cast<unsigned long long>(g_res.module_base));

    // 校验门：样本不匹配立即停手，绝不盲改内存。
    if (!castopen::VerifySpellTable(g_res)) {
        castopen::LogLine("自检失败，终止（样本/版本不匹配）");
        castopen::LogClose();
        return 1;
    }

    if (DumpModeRequested()) {
        const std::wstring out = dir + L"\\text_decrypted.bin";
        castopen::DumpTextForSignatures(g_res.module_base, out.c_str());
        castopen::LogLine("dump 模式完成，未执行注册");
        castopen::LogClose();
        return 0;
    }

    castopen::ResolveRuntimeSymbols(g_res);

    if (castopen::InstallCastOpen(g_res)) {
        castopen::LogLine("就绪：游戏内 /run 或插件调 CastSpellByName 即可施法");
    } else {
        castopen::LogLine("安装失败");
    }

    castopen::LogLine("=== 初始化流程结束 ===");
    return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        DisableThreadLibraryCalls(module);
        HANDLE t = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    } else if (reason == DLL_PROCESS_DETACH) {
        castopen::ShutdownCastOpen();
        castopen::LogClose();
    }
    return TRUE;
}

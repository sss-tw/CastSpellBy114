#include "resolve.h"

#include <windows.h>

#include <cstring>

#include "../common/log.h"
#include "../common/pattern.h"
#include "offsets.h"

namespace castopen {

uintptr_t GetMainModuleBase() {
    return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
}

bool VerifySpellTable(Resolved& r) {
    const uintptr_t base = r.module_base;
    if (!base) return false;

    // 读表项里的 name 指针，应指向 "CastSpellByName"。
    const char* name = *reinterpret_cast<const char**>(
        base + offs::kEntryCastSpellByNameRva);
    if (IsBadReadPtr(name, 16) ||
        std::strcmp(name, offs::kCastSpellByNameStr) != 0) {
        LogLine("VerifySpellTable: 表项 name 校验失败，表结构可能已变（样本不匹配）");
        return false;
    }

    // 取 fn 指针，应落在 .text 段范围内。
    auto fn = *reinterpret_cast<lua_CFunction*>(
        base + offs::kEntryCastSpellByNameRva + 8);
    const uintptr_t fn_rva = reinterpret_cast<uintptr_t>(fn) - base;
    if (fn_rva < offs::kTextRva ||
        fn_rva >= offs::kTextRva + offs::kTextSize) {
        LogLine("VerifySpellTable: fn 指针 rva=%#llx 不在 .text 范围内",
                static_cast<unsigned long long>(fn_rva));
        return false;
    }

    r.cast_by_name = fn;
    r.cast_by_id = *reinterpret_cast<lua_CFunction*>(
        base + offs::kEntryCastSpellByIdRva + 8);
    LogLine("VerifySpellTable: OK  CastSpellByName handler rva=%#llx",
            static_cast<unsigned long long>(fn_rva));
    return true;
}

void ResolveRuntimeSymbols(Resolved& r) {
    const uintptr_t base = r.module_base;

    // 注册函数：固定 RVA，运行时已解密。
    r.fs_register = reinterpret_cast<FrameScript_Register_t>(
        base + offs::kFrameScriptRegisterRva);
    LogLine("resolve: fs_register=%#llx (rva %#x)",
            static_cast<unsigned long long>(base + offs::kFrameScriptRegisterRva),
            offs::kFrameScriptRegisterRva);

    // lua_State* 全局（仅日志/自检用）。校验指针可读。
    auto holder = reinterpret_cast<lua_State**>(base + offs::kLuaStateHolderRva);
    if (!IsBadReadPtr(holder, sizeof(void*))) {
        r.lua_state = *holder;
    }
    if (r.lua_state && !IsBadReadPtr(r.lua_state, 16)) {
        LogLine("resolve: lua_state=%p (holder rva %#x) 可读", r.lua_state,
                offs::kLuaStateHolderRva);
    } else {
        LogLine("resolve: 警告 lua_state 为空/不可读（L 尚未就绪？）lua_state=%p",
                r.lua_state);
    }

    // 方案 B：污染来源全局（0x2cbcf40）。施法 secure 门读它判“脏/干净”。
    r.taint_state = base + offs::kTaintSourceRva;
    LogLine("resolve: taint_state=%p (rva %#x)",
            reinterpret_cast<void*>(r.taint_state), offs::kTaintSourceRva);
}

size_t DumpTextForSignatures(uintptr_t module_base, const wchar_t* out_path) {
    const uintptr_t begin = module_base + offs::kTextRva;
    const size_t size = offs::kTextSize;

    HANDLE f = CreateFileW(out_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        LogLine("DumpText: 创建文件失败 err=%lu", GetLastError());
        return 0;
    }

    size_t total = 0;
    const auto* p = reinterpret_cast<const uint8_t*>(begin);
    const size_t chunk = 1 << 20;
    for (size_t off = 0; off < size; off += chunk) {
        DWORD want = static_cast<DWORD>(min(chunk, size - off));
        // 逐块跳过不可读页，避免整段失败。
        if (IsBadReadPtr(p + off, want)) continue;
        DWORD wrote = 0;
        if (WriteFile(f, p + off, want, &wrote, nullptr)) total += wrote;
    }
    CloseHandle(f);
    LogLine("DumpText: 写出 %zu 字节到磁盘（供离线定稿特征码）", total);
    return total;
}

}  // namespace castopen

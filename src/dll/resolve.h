#pragma once
#include <cstdint>

#include "wow_lua.h"

namespace castopen {

// 运行时解析出来的所有地址集中放这里。未解析到的为 0 / nullptr。
struct Resolved {
    uintptr_t module_base = 0;

    // 静态已知（经表或直接 RVA）。
    lua_CFunction cast_by_name = nullptr;
    lua_CFunction cast_by_id = nullptr;

    // 运行时解析（特征码扫描或客户端团队提供）。
    lua_State* lua_state = nullptr;
    FrameScript_Register_t fs_register = nullptr;
    lua_pushcclosure_t lua_pushcclosure = nullptr;
    lua_setglobal_t lua_setglobal = nullptr;

    // 方案 B：taint/secure 状态变量（置 secure 用）。
    uintptr_t taint_state = 0;
};

// 取当前进程主模块基址（GetModuleHandleW(NULL)）。
uintptr_t GetMainModuleBase();

// 校验施法函数表结构未变（表项 name 指针应指向 "CastSpellByName"，fn 落在 .text）。
// 成功返回 true 并填入 cast_by_name/cast_by_id。
bool VerifySpellTable(Resolved& r);

// 用 offsets.h 里的特征码在解密后的 .text 扫描运行时符号。
// 未定稿特征码的项会跳过并保持为 0/nullptr。
void ResolveRuntimeSymbols(Resolved& r);

// bring-up 辅助：把解密后的 .text（或指定范围）dump 到文件，供离线定稿特征码。
// 返回写出的字节数。
size_t DumpTextForSignatures(uintptr_t module_base, const wchar_t* out_path);

}  // namespace castopen

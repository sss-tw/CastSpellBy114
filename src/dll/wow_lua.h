// 目标客户端的 Lua C 接口类型声明（Lua 5.1 风格 ABI，x64 MS 调用约定）。
// 仅声明本方案用到的函数指针类型；具体地址由 resolve 阶段填入。
#pragma once
#include <cstdint>

namespace castopen {

// FrameScript 里 Lua 状态对象，内部结构不透明。
using lua_State = void;

// Lua C 函数签名：int fn(lua_State* L)，返回压回的结果个数。
using lua_CFunction = int(__fastcall*)(lua_State* L);

// 下列为 Lua C API 的函数指针类型（按 Lua 5.1 原型）。
// upvalues 版压入 C 闭包。
using lua_pushcclosure_t = void(__fastcall*)(lua_State* L, lua_CFunction fn, int n);
using lua_setglobal_t = void(__fastcall*)(lua_State* L, const char* name);
using lua_pushstring_t = void(__fastcall*)(lua_State* L, const char* s);
using lua_tolstring_t = const char*(__fastcall*)(lua_State* L, int idx, size_t* len);
using lua_gettop_t = int(__fastcall*)(lua_State* L);

// FrameScript 注册接口的两种常见原型之一（按名注册单个函数）。
// 真原型待 bring-up 确认，这里给一个占位签名，resolve 时据实修正。
using FrameScript_Register_t = void(__fastcall*)(const char* name, lua_CFunction fn);

}  // namespace castopen

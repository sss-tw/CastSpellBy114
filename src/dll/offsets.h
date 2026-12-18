// 目标样本的地址常量。换客户端版本必须全部重新核对。
//
// 样本：WowClassic.exe  1.14.2.42597  wow_classic_era  x86-64
// SHA256 608161AE6A6379795578A5323989A7BF3EEF5944DED899578879438A2A9A0170
// 文件 ImageBase = 0x140000000；开启 ASLR，运行时须用 运行时基址 + RVA。
#pragma once
#include <cstdint>

namespace castopen {
namespace offs {

// ---- 段范围（RVA）----
// .text：加壳/加密，运行时按页惰性解密。
constexpr uint32_t kTextRva = 0x00001000;
constexpr uint32_t kTextSize = 0x025CE960;

// ---- 施法函数表（.data 明文，{ const char* name; lua_CFunction fn } 每项 16 字节）----
constexpr uint32_t kSpellFuncTableRva = 0x02BB5FD0;        // 表起始（DoesSpellExist）
constexpr uint32_t kEntryCastSpellByNameRva = 0x02BB6290;  // CastSpellByName 表项：+0 name，+8 fn
constexpr uint32_t kEntryCastSpellByIdRva = 0x02BB62A0;    // CastSpellByID 表项
constexpr const char* kCastSpellByNameStr = "CastSpellByName";  // 表项名校验锚

// CastSpellByName / CastSpellByID 原生 handler（lua_CFunction）RVA（仅文档；运行时经表取 fn）。
constexpr uint32_t kCastSpellByNameRva = 0x0163C880;
constexpr uint32_t kCastSpellByIdRva = 0x016407B0;

// ---- 运行时符号（.text 加壳，静态不可反汇编；运行时已解密，用 基址+RVA 直接取）----
// FrameScript 注册接口；本方案仅日志记录，不调用（init 后调用必崩）。
constexpr uint32_t kFrameScriptRegisterRva = 0x0095ECC0;
// 全局 lua_State* 持有者（.data）；仅日志/自检。
constexpr uint32_t kLuaStateHolderRva = 0x02D20B20;

// ---- 施法 secure 门（反汇编定位，仅文档）----
// 0x168D600:  cmp qword [0x2CBCF40], 0 ; je ALLOW ; 否则按动作类型多数拒绝、弹 forbidden。
// 即：门只看 0x2CBCF40，为 0 就放行。
constexpr uint32_t kSecureGateRva = 0x00168D600;

// ---- 污染全局（.data 明文）----
// 本方案核心：把 kTaintSource 持续按在 0，使被污染执行也能过施法门。
constexpr uint32_t kTaintSourceRva = 0x02CBCF40;   // 当前执行污染来源（门读它）
constexpr uint32_t kTaintDepthRva  = 0x02CBCF48;   // 脚本执行深度计数（仅日志）
constexpr uint32_t kTaintFlag4cRva = 0x02CBCF4C;   // 污染传播抑制标志（兼压为 1）

}  // namespace offs
}  // namespace castopen

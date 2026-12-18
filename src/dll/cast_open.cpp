#include "cast_open.h"

#include <windows.h>

#include "../common/log.h"
#include "offsets.h"

// 最终方案（纯内存、不改磁盘、不 hook、不进 Lua 调用链）：
//
// 1.14.2 客户端用“污染/taint”限制：被污染的执行（/run、插件代码）调用受保护的施法函数
//    CastSpellByName 时，会被施法热路径里的 secure 门拦下并弹 ADDON_ACTION_FORBIDDEN
//    （“只对暴雪UI开放”）。
//
// 逆向定位到那道门在 RVA 0x168D600：
//      cmp qword [0x2CBCF40], 0      ; 当前执行是否被污染
//      je  ALLOW                     ; 等于 0（干净）直接放行
//      ... 否则按动作类型多数拒绝、弹 forbidden
//    即：门只看一个 .data 全局 0x2CBCF40（“当前污染来源”）；它为 0 就放行。
//
// 为什么不能把自有代码塞进调用链同步处理：
//    - .text 是 MAPPED RX 节，写不进（代码补丁 detour 不可行）。
//    - 进程开启严格 CFG + XFG：任何指向本模块外（DLL / 自分配内存）的间接调用目标都被
//      guard 拦崩；SetProcessValidCallTargets 在本进程对映像页和自分配页均返回 err 87，
//      无法新增合法调用目标。故“改闭包 f 指向本 DLL 的 thunk”“注册新 Lua C 函数”都不可行。
//    - fs_register(0x95ECC0) 在初始化后调用必崩。
//
// 因此逻辑只能全部放在 Lua 之外：一个常驻线程把 0x2CBCF40 紧循环按在 0。
//    污染只在“被污染执行读到脏值”那一刻被置上、随后保持到门读取；紧循环清 0 命中
//    “置脏 → 门读”之间的窗口，且清了就一直是 0 到门读取。0 本就是“干净/secure”态、是
//    合法值，不会崩。兼压污染传播抑制标志 0x2CBCF4C=1，进一步阻止污染被重新置上。
//
// 结果：不动任何闭包，游戏原装 CastSpellByName 直接过门。对所有插件透明——插件里原样
//    CastSpellByName("...") 即可施法。代价：抑制线程紧循环占一个 CPU 核。

namespace castopen {
namespace {

uintptr_t g_taint_base = 0;              // 主模块运行时基址
volatile bool g_suppress_run = false;    // 抑制线程运行标志

// 读一组污染相关全局，仅用于安装时打一条基线日志（便于核对样本/版本）。
void LogTaintBaseline(uintptr_t base) {
    auto rd = [base](uint32_t rva) {
        return *reinterpret_cast<volatile uintptr_t*>(base + rva);
    };
    LogLine("Taint[idle] source=%p depth=%p flag4c=%p",
            reinterpret_cast<void*>(rd(offs::kTaintSourceRva)),
            reinterpret_cast<void*>(rd(offs::kTaintDepthRva)),
            reinterpret_cast<void*>(rd(offs::kTaintFlag4cRva)));
}

// 抑制线程：把施法 secure 门读的 0x2CBCF40 持续按在 0（兼压 0x2CBCF4C=1）。
DWORD WINAPI SuppressThread(LPVOID) {
    auto* src  = reinterpret_cast<volatile uintptr_t*>(g_taint_base + offs::kTaintSourceRva);
    auto* flag = reinterpret_cast<volatile uint32_t*>(g_taint_base + offs::kTaintFlag4cRva);
    LogLine("SuppressThread: 启动，持续按住 0x2CBCF40=0 / 0x2CBCF4C=1");
    while (g_suppress_run) {
        *src = 0;
        *flag = 1;
        YieldProcessor();
    }
    return 0;
}

}  // namespace

bool InstallCastOpen(const Resolved& r) {
    const uintptr_t base = r.module_base;
    if (!base) {
        LogLine("安装: module_base 无效，放弃");
        return false;
    }
    if (!r.cast_by_name) {
        LogLine("安装: CastSpellByName handler 未解析，放弃");
        return false;
    }

    g_taint_base = base;
    LogTaintBaseline(base);

    g_suppress_run = true;
    HANDLE th = CreateThread(nullptr, 0, SuppressThread, nullptr, 0, nullptr);
    if (!th) {
        LogLine("安装: 抑制线程创建失败 err=%lu", GetLastError());
        g_suppress_run = false;
        return false;
    }
    CloseHandle(th);

    LogLine("安装: 完成。addon/\\run 调 CastSpellByName 即可施法（门 0x168D600 放行）");
    return true;
}

void ShutdownCastOpen() {
    g_suppress_run = false;
}

}  // namespace castopen

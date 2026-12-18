#pragma once
#include "resolve.h"

namespace castopen {

// 启动抑制线程，把施法 secure 门读的全局 0x2CBCF40 持续按在 0，
// 使被污染执行（/run、插件）调用原装 CastSpellByName 也能过门施法。
// 成功返回 true。
bool InstallCastOpen(const Resolved& r);

// 停止抑制线程（DLL 卸载时调用）。
void ShutdownCastOpen();

}  // namespace castopen

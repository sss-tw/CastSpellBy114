// IDA 风格特征码扫描。用于在运行时（壳解密后）定位静态拿不到的符号。
#pragma once
#include <cstdint>
#include <cstddef>

namespace castopen {

// 在 [begin, begin+size) 内查找签名。
// 签名形如 "48 8B 05 ?? ?? ?? ?? 48 89"，?? 为通配字节。
// 返回命中地址，未命中返回 0。
uintptr_t FindPattern(uintptr_t begin, size_t size, const char* signature);

// 解析一条 `lea/mov reg, [rip+disp32]` 之类 RIP 相对指令，返回其引用的绝对地址。
// insn_addr 指向指令首字节，disp_offset 为 disp32 在指令内的字节偏移，
// insn_len 为整条指令长度。
uintptr_t ResolveRipRelative(uintptr_t insn_addr, int disp_offset, int insn_len);

}  // namespace castopen

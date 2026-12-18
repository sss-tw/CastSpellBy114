#include "pattern.h"

#include <vector>

namespace castopen {
namespace {

// 把 "48 8B ?? C0" 解析成字节 + 掩码。掩码为 false 表示该位通配。
bool ParseSignature(const char* sig, std::vector<uint8_t>& bytes,
                    std::vector<bool>& mask) {
    for (const char* p = sig; *p;) {
        if (*p == ' ') {
            ++p;
            continue;
        }
        if (p[0] == '?') {
            bytes.push_back(0);
            mask.push_back(false);
            p += (p[1] == '?') ? 2 : 1;
            continue;
        }
        auto hex = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        int hi = hex(p[0]);
        int lo = hex(p[1]);
        if (hi < 0 || lo < 0) return false;
        bytes.push_back(static_cast<uint8_t>((hi << 4) | lo));
        mask.push_back(true);
        p += 2;
    }
    return !bytes.empty();
}

}  // namespace

uintptr_t FindPattern(uintptr_t begin, size_t size, const char* signature) {
    std::vector<uint8_t> bytes;
    std::vector<bool> mask;
    if (!ParseSignature(signature, bytes, mask)) return 0;

    const auto* data = reinterpret_cast<const uint8_t*>(begin);
    const size_t n = bytes.size();
    if (size < n) return 0;

    for (size_t i = 0; i + n <= size; ++i) {
        bool hit = true;
        for (size_t j = 0; j < n; ++j) {
            if (mask[j] && data[i + j] != bytes[j]) {
                hit = false;
                break;
            }
        }
        if (hit) return begin + i;
    }
    return 0;
}

uintptr_t ResolveRipRelative(uintptr_t insn_addr, int disp_offset, int insn_len) {
    int32_t disp = *reinterpret_cast<const int32_t*>(insn_addr + disp_offset);
    return insn_addr + insn_len + disp;
}

}  // namespace castopen

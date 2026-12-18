// 简单的文件 + OutputDebugString 日志，供注入器与 DLL 共用。
#pragma once
#include <string>

namespace castopen {

// path 为空时只写 OutputDebugString。重复调用会追加。
void LogInit(const std::wstring& path);
void LogLine(const char* fmt, ...);
void LogClose();

}  // namespace castopen

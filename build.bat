@echo off
rem 用 MSVC x64 构建 CastSpellBy114.dll、injector.exe、dumper.exe。
rem 需要已安装 Visual Studio 的 C++ 工具链（本机为 VS18 Enterprise）。
setlocal

set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (
  echo 找不到 vcvars64.bat，请按本机实际 VS 路径修改 build.bat
  exit /b 1
)
call "%VCVARS%" >nul

set "ROOT=%~dp0"
set "OUT=%ROOT%build"
if not exist "%OUT%" mkdir "%OUT%"

rem /MT：静态链接 CRT，产物自包含，分发到无 VC 运行库的机器也能跑。
set "CLFLAGS=/nologo /utf-8 /std:c++17 /EHsc /O2 /W4 /MT /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE"

echo [1/3] 构建 CastSpellBy114.dll
cl %CLFLAGS% /LD ^
  "%ROOT%src\dll\dllmain.cpp" ^
  "%ROOT%src\dll\resolve.cpp" ^
  "%ROOT%src\dll\cast_open.cpp" ^
  "%ROOT%src\common\log.cpp" ^
  "%ROOT%src\common\pattern.cpp" ^
  /Fe:"%OUT%\CastSpellBy114.dll" /Fo:"%OUT%\\" ^
  /link /OUT:"%OUT%\CastSpellBy114.dll"
if errorlevel 1 exit /b 1

echo [2/3] 构建 injector.exe
cl %CLFLAGS% ^
  "%ROOT%src\injector\injector.cpp" ^
  /Fe:"%OUT%\injector.exe" /Fo:"%OUT%\\"
if errorlevel 1 exit /b 1

echo [3/3] 构建 dumper.exe
cl %CLFLAGS% ^
  "%ROOT%src\injector\dumper.cpp" ^
  /Fe:"%OUT%\dumper.exe" /Fo:"%OUT%\\"
if errorlevel 1 exit /b 1

echo.
echo 构建完成，输出在 %OUT%
endlocal

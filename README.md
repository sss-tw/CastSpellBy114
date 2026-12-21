# CastSpellBy114

> 在 1.14.2 乌龟服客户端上，用注入式 DLL 在**内存中**解除"只允许暴雪 UI 施法"的污染（taint）限制，
> 让插件 / 宏能通过游戏**原装**的 `CastSpellByName` 真实施法。
> 不修改客户端任何磁盘文件、不 hook、不改调用链——只持续按住一个 `.data` 全局值。

## 演示

https://github.com/user-attachments/assets/b0f2a55c-1666-4c73-b73d-05bb27a0ccc4

## 原理（一句话）

1.14.2 客户端用污染机制拦截插件施法：被污染的执行（`/run`、插件代码）调用受保护的
`CastSpellByName` 时，施法热路径里的 secure 门会拦下并弹 `ADDON_ACTION_FORBIDDEN`
（"只对暴雪 UI 开放"）。

逆向定位到那道门在 **RVA `0x168D600`**：

```asm
cmp qword [0x2CBCF40], 0   ; 当前执行是否被污染
je  ALLOW                  ; 等于 0（干净）直接放行
...                        ; 否则按动作类型多数拒绝、弹 forbidden
```

**门只看一个 `.data` 全局 `0x2CBCF40`（当前污染来源），为 0 就放行。**
本 DLL 注入后起一个常驻线程，把 `0x2CBCF40` 持续按在 0（兼压污染传播抑制标志
`0x2CBCF4C=1`）。于是被污染执行也能过门，游戏**原装**的 `CastSpellByName`
一路跑完（法术解析、发包、冷却、动画全是客户端自己的代码）。

### 为什么只能这么做

- `.text` 是 MAPPED RX 节，`VirtualProtect`/`WriteProcessMemory` 都写不进 → 代码补丁型 detour 不可行。
- 进程开启**严格 CFG + XFG**：任何指向模块外（DLL / 自分配内存）的间接调用目标都被 guard 拦崩；
  `SetProcessValidCallTargets` 对映像页和自分配页均返回 `err 87`，无法新增合法调用目标。
  → "把闭包 `f` 指向本 DLL 的 thunk"、"注册新的 Lua C 函数"都不可行。
- `fs_register`（`0x95ECC0`）在初始化之后调用必崩。

因此任何自有逻辑都只能放在 **Lua 之外**（DLL 线程），本方案即是最小形态：只写一个 `.data` 值。

> 完整逆向与实现方案（secure 门 `0x168D600` 与 taint 全局、CFG/XFG 失败路径、已否定的早期方案、反作弊专章、部署工具）见 **[docs/1.14.2-DLL施法实现方案.md](docs/1.14.2-DLL施法实现方案.md)**。

## 用法

需要两个产物（在 `build/`）：`CastSpellBy114.dll` 和 `injector.exe`。两种用法二选一：

### 方式一：守护模式（推荐，省心）

**双击 `watch.bat`**（或右键 `watch.ps1` → 用 PowerShell 运行），挂着那个窗口即可。它常驻后台，
每 2 秒扫描一次，**检测到游戏本体进程就自动注入**；游戏退出再启动会**自动再注入**，不用每次手动跑。
关掉窗口即停止守护。

### 方式二：一次性注入

1. 先进游戏（进到世界里）。
2. **双击 `inject.bat`**（或右键 `inject.ps1`）。脚本找到游戏本体进程并注入一次。
3. 每次重启游戏都要再跑一次。

注入后游戏里测：
```
/run CastSpellByName("霜甲术")
```
手输 `/run` 会弹"自定义脚本"确认框，点**是**；**插件里直接调不弹框**。

### 停止

**双击 `stop.bat`**（或 `stop.ps1`）：先结束守护进程，再从游戏进程卸载 DLL——抑制线程停掉、
客户端恢复原 taint 保护。也可以直接关掉 `watch.bat` 窗口停守护，但那不会卸载已注入的 DLL
（效果保留到游戏关闭）。

手动命令等价于：

```
build\injector.exe --watch  build\CastSpellBy114.dll       # 守护模式
build\injector.exe          build\CastSpellBy114.dll [pid] # 一次性（不给 pid 则自动找本体）
build\injector.exe --unload CastSpellBy114.dll             # 从游戏进程卸载 DLL
```

### 必须知道的点

- 守护模式下 DLL 仍不持久（只在游戏进程内存里）；但守护进程会在每次游戏启动时自动补注入，所以感知不到。
- **对插件透明**：无需改任何插件，插件里原样 `CastSpellByName("...")` 即可施法。
- **会占一个 CPU 核**：抑制线程紧循环按住 `0x2CBCF40`，这是当前方案的代价。
- 脚本只认游戏本体 `_classic_era_\WowClassic.exe`，自动排除启动器 relay 同名进程。
- 产物已**静态链接 CRT**（`/MT`），只依赖 `KERNEL32.dll`，分发到无 VC 运行库的机器也能跑。

## 编译

**环境要求**：Windows x64 + Visual Studio 2022 及以上的 C++ 工具链（MSVC x64）。
`build.bat` 顶部按本机 VS18 Enterprise 的 `vcvars64.bat` 路径写死，换机只需改这一行为你本机的
`...\VC\Auxiliary\Build\vcvars64.bat`。

**一键编译**（推荐）：

```
build.bat
```

它依次编出三个产物到 `build/`：

| 产物 | 源文件 | 作用 |
|---|---|---|
| `CastSpellBy114.dll` | `src/dll/*.cpp` + `src/common/*.cpp` | 注入用的主模块（抑制线程） |
| `injector.exe` | `src/injector/injector.cpp` | 远程 LoadLibrary 注入器 |
| `dumper.exe` | `src/injector/dumper.cpp` | 换版本时外部 dump `.text` |

全部用 `/MT` 静态链接 CRT，`/O2 /std:c++17 /W4`，产物自包含。

**手动编译 DLL**（不想用 `build.bat` 时，先在 “x64 Native Tools Command Prompt” 里）：

```
cl /nologo /utf-8 /std:c++17 /EHsc /O2 /W4 /MT /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /LD ^
   src\dll\dllmain.cpp src\dll\resolve.cpp src\dll\cast_open.cpp ^
   src\common\log.cpp src\common\pattern.cpp ^
   /Fe:build\CastSpellBy114.dll /link /OUT:build\CastSpellBy114.dll
```

> 注意：若游戏进程里已注入过同名 DLL，链接会因文件被占用而失败（LNK1104）。先关掉游戏或换输出名再编。

## 目标样本（换版本必须全部重新核对地址）

- `C:\Games\Capybara Paradise Classic\_classic_era_\WowClassic.exe`
- 版本 `1.14.2.42597`（`wow_classic_era`），x86-64
- SHA256 `608161AE6A6379795578A5323989A7BF3EEF5944DED899578879438A2A9A0170`

所有地址常量集中在 `src/dll/offsets.h`，换客户端版本需用 `dumper.exe` 重新 dump `.text`
并离线核对（`0x168D600` 门、`0x2CBCF40`/`0x2CBCF4C` 污染全局、施法表项等）。

## 工程结构

```
src/
  common/   log（日志）、pattern（特征码扫描，保留）
  dll/      offsets.h（地址常量）、resolve（运行时解析 + .text dump）、
            cast_open（抑制线程）、dllmain（注入入口）
  injector/ injector（注入，支持 --watch 守护 / --unload 卸载）、dumper（外部读 .text）
build.bat   MSVC x64 构建（静态链接），产物在 build/
watch.ps1 / watch.bat     守护模式：常驻，检测到游戏进程自动注入（推荐）
inject.ps1 / inject.bat   一次性：自动找进程并注入一次
stop.ps1  / stop.bat      停止守护进程并从游戏卸载 DLL
docs/       逆向与实现方案详述（含反作弊章节）
```

## 约束

- **只改内存，不改磁盘文件。** exe 带 Authenticode 签名、代码段加壳，改文件会破坏签名且无意义。
- **反作弊**：相关事项见 `docs/` 第 9 章，按约定由客户端团队处理放行；本 DLL 不碰反作弊模块。

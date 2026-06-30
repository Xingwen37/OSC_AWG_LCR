# 编译与烧录指南

本文档记录在 VS Code + STM32CubeCLT 工具链下,如何编译、加载、烧录、调试本工程。
基于 ATK-CNN647B 开发板(STM32N647)。

## 目录

- [前置准备](#前置准备)
- [BOOT 模式说明](#boot-模式说明)
- [日常开发流程](#日常开发流程)
- [VS Code Tasks 速查](#vs-code-tasks-速查)
- [命令行流程(不用 VS Code)](#命令行流程不用-vs-code)
- [已知陷阱](#已知陷阱)
- [troubleshooting](#troubleshooting)

---

## 前置准备

### 一次性配置

1. **安装 STM32CubeCLT 1.21.0**(默认路径 `D:\ST\STM32CubeCLT_1.21.0`)
2. **加入用户 PATH**(已配置,新机器需重做):
   - `D:\ST\STM32CubeCLT_1.21.0\GNU-tools-for-STM32\bin`
   - `D:\ST\STM32CubeCLT_1.21.0\Ninja\bin`
   - `D:\ST\STM32CubeCLT_1.21.0\CMake\bin`
   - `D:\ST\STM32CubeCLT_1.21.0\STM32CubeProgrammer\bin`
3. **烧录 FSBL 固件**(由开发板厂家提供,只需做一次)
4. **External Loader 文件就位**:`MX25UM25645G_ATK-CNN647B_ExtMemLoader.stldr` 应该在仓库根目录

### 验证工具链

```powershell
arm-none-eabi-gcc --version
ninja --version
cmake --version
STM32_Programmer_CLI --version
STM32_SigningTool_CLI --version
```

---

## BOOT 模式说明

板上有 BOOT 跳线,**两种模式不能同时**:

| BOOT 模式 | 跳线 | 用途 |
|----------|------|------|
| **Development boot** | BOOT1 = 3.3V | 调试、加载 RAM、烧录 Flash |
| **Flash boot** | BOOT0 = BOOT1 = GND | 正式运行(从 Flash 启动 FSBL → Appli) |

**经验法则**:
- 任何"通过 SWD 操作 MCU"的动作(烧录、加载到 RAM、attach 调试器)→ Development boot
- "上电就跑你的 Appli" → Flash boot

切换 BOOT 模式的标准动作:**断电 → 改跳线 → 重新上电**。

---

## 日常开发流程

根据你想做的事,流程不同。

### 流程 A:快速迭代(推荐用于开发期)

**适用场景**:改完代码立刻想看效果,不在乎掉电后丢失。

1. 板子切到 **Development boot**
2. VS Code 里 `Ctrl+Shift+P` → `Tasks: Run Task` → **Run from RAM (Debug)**
3. 这个 task 会自动:
   - 编译 Debug 版本(代码在内部 RAM)
   - 加载 ELF 到 `0x34000000`
   - 让 CPU 从 vector table `0x34000400` 启动
4. 板子立刻开始运行新代码,**复位/掉电后丢失**

### 流程 B:固化到 Flash(用于持久化运行 / 演示 / 部署)

**适用场景**:想让代码烧到外部 Flash,掉电不丢失,Flash boot 上电自动运行。

1. 板子切到 **Development boot**(SWD 才能烧录)
2. VS Code 里 `Tasks: Run Task` → **Flash Release (signed)**
3. 这个 task 会自动:
   - 编译 Release 版本(代码 XIP 自外部 Flash)
   - `arm-none-eabi-objcopy` 把 ELF 转成 BIN
   - `STM32_SigningTool_CLI` 加 STM32N6 v2.3 header(SSBL 类型,无密钥,对齐 0x400)
   - `STM32_Programmer_CLI` 通过 External Loader 烧到 `0x70100000`
4. 烧完 → **断电 → 切到 Flash boot → 重新上电**
5. FSBL 自动启动 Appli

### 流程 C:GDB 调试(单步/断点)

按 **F5**(配置见 `.vscode/launch.json`,选 **Debug (OpenOCD)**)。前提:
Development boot,Debug 配置已编译过,`tools/xpack-openocd-0.12.0-7/` 已就位。

完整指南见 **[DEBUG.md](DEBUG.md)** —— 一次性环境搭建、launch 序列详解、
N6 软件断点泄漏陷阱、排错步骤。

> ⚠️ ST-LINK GDB Server(`STM32CubeCLT 1.21.0` 自带的 7.13.0)在 N6 上**不可用**,
> 我们走的是 OpenOCD 路线。详见 DEBUG.md 末尾"为什么不用 ST-LINK GDB Server"。

---

## VS Code Tasks 速查

| Task | 做什么 | 依赖 |
|------|--------|------|
| **Build Debug** | 编译 Debug(`Ctrl+Shift+B` 默认) | — |
| **Build Release** | 编译 Release | — |
| **Configure Debug** | 重跑 cmake configure | — |
| **Clean** | 清理 Debug 构建产物 | — |
| **Run from RAM (Debug)** | 编译 Debug + 加载到 RAM 启动 | Build Debug |
| **Sign Release** | 编译 Release + objcopy + 加 header | Build Release |
| **Flash Release (signed)** | 上一步 + 烧录到 Flash | Sign Release |

`dependsOn` 链让上层 task 自动跑前置步骤。

---

## 命令行流程(不用 VS Code)

### 编译

```powershell
# Debug
cmake --preset Debug
cmake --build --preset Debug

# Release
cmake --preset Release
cmake --build --preset Release
```

产物:
- Debug: `Appli/build/Debug/AWG_OSC_Appli.elf`(代码在内部 RAM,LRUN 链接脚本)
- Release: `Appli/build/Release/AWG_OSC_Appli.elf`(代码 XIP 自外部 Flash)

> 路径里的 `Debug`/`Release` 子目录由根 `CMakeLists.txt` 的 patch 机制注入(读
> `mx-generated.cmake` → string-replace BINARY_DIR → 写到 build 目录 → include 修补后的副本)。
> 这样 Debug/Release 配置永远独立,切换 build type 不会被旧 cache 污染。CubeMX 重新生成
> `mx-generated.cmake` 不会破坏这个机制(我们读源文件、不改它)。

### 加载到 RAM 运行(Debug)

**默认使用 OpenOCD + GDB 下载并启动。** 不再优先使用
`STM32_Programmer_CLI -w Appli/build/Debug/AWG_OSC_Appli.elf -g 0x34000400`。
在 STM32N6 上,Programmer 有时能 halt 住核心,但读写 `0x34000400` 内部 SRAM 会 0% 失败
(`failed to download Sector[0]` / `failed to read the requested memory content`)。
OpenOCD 的 `stm32n6x.cfg` 会正确处理 N6 的 AP/TrustZone 调试链路,实测能稳定把 ELF
按 section 写入 RAM,再从 vector table 取 SP/PC 启动。

```powershell
$openocd = Start-Process `
  -FilePath "tools/xpack-openocd-0.12.0-7/bin/openocd.exe" `
  -ArgumentList '-f interface/stlink.cfg -f target/stm32n6x.cfg -c "gdb_port 3333" -c "telnet_port disabled" -c "tcl_port disabled" -l openocd-run-from-ram.log' `
  -PassThru -WindowStyle Hidden

Start-Sleep -Seconds 3
try {
  arm-none-eabi-gdb Appli/build/Debug/AWG_OSC_Appli.elf --batch `
    -ex "target extended-remote localhost:3333" `
    -ex "monitor reset halt" `
    -ex "monitor gdb_breakpoint_override hard" `
    -ex "load" `
    -ex 'set $sp = *((unsigned long*)0x34000400)' `
    -ex 'set $pc = *((unsigned long*)0x34000404)' `
    -ex "continue&" `
    -ex "detach" `
    -ex "quit"
  $code = $LASTEXITCODE
} finally {
  if ($openocd -and -not $openocd.HasExited) {
    Stop-Process -Id $openocd.Id -Force
  }
}
exit $code
```

- `load`:GDB 按 ELF section 地址写入内部 RAM,不会被 ELF program header 的
  `0x34000000` 对齐段误导。
- `set $sp = *((unsigned long*)0x34000400)`:从 RAM vector table 取初始栈指针。
- `set $pc = *((unsigned long*)0x34000404)`:从 RAM vector table 取 Reset_Handler。
- `.vscode/tasks.json` 的 **Run from RAM (Debug)** 已经使用这条 OpenOCD+GDB 路线。

### Release 完整烧录流程

```powershell
# 1. 编译
cmake --build --preset Release

# 2. ELF -> BIN
arm-none-eabi-objcopy -O binary `
  Appli/build/Release/AWG_OSC_Appli.elf `
  Appli/build/Release/AWG_OSC_Appli.bin

# 3. 加签名头(关键!)
STM32_SigningTool_CLI `
  -bin Appli/build/Release/AWG_OSC_Appli.bin `
  -nk -t ssbl -hv 2.3 -align `
  -o Appli/build/Release/AWG_OSC_Appli-trusted.bin

# 4. 烧录到外部 Flash
STM32_Programmer_CLI -c port=SWD mode=UR `
  -el MX25UM25645G_ATK-CNN647B_ExtMemLoader.stldr `
  -w Appli/build/Release/AWG_OSC_Appli-trusted.bin 0x70100000 `
  -v
```

### 烧录参数详解

| 参数 | 含义 |
|------|------|
| `-c port=SWD mode=UR` | SWD 接口,Under Reset 模式连接(在复位脉冲期间接管 SWD,最可靠) |
| `-c port=SWD mode=HOTPLUG` | 不复位连接,适合调试已运行的固件 |
| `-el <file.stldr>` | External Loader,告诉 Programmer 怎么操作外部 Flash |
| `-w <file> [addr]` | 写入文件;ELF 自动从段地址写,BIN 需要显式地址 |
| `-v` | 烧后校验 |
| `-rst` | 完成后硬件复位 |
| `-g <addr>` | 在指定地址启动(用于 LRUN 从 RAM 跑) |
| `-halt` | 复位并暂停 CPU(诊断用) |
| `-e [start end]` | 擦除指定扇区 |

---

## 已知陷阱

### 陷阱 1:`MX_XSPI1_Init()` 必须在 Appli 中跳过

**症状**:Flash boot 模式下程序卡死,但 RAM 加载模式工作正常。

**原因**:FSBL 已经初始化 XSPI1 用来访问 HyperRAM。Appli 重新 init 会破坏接口状态,
HAL_XSPI 内部某个 polling 循环会死等永远不来的状态位,卡死整个系统(还会锁住 SWD)。

**修复**:`Appli/Core/Src/main.c` 的 `USER CODE BEGIN PD` 块里:

```c
#define MX_XSPI1_Init() ((void)0)
```

这行**不能删**。CubeMX 重新生成代码不会覆盖它(在 USER CODE 块内)。

**Caveat**:RAM 加载模式没经过 FSBL,XSPI1 处于复位状态,这个 `#define` 会让 HyperRAM
也无法用。如果代码需要访问 `0x90000000` 的 HyperRAM,在 RAM 加载模式下需要先手动 init
XSPI1(可以在 `USER CODE BEGIN 1` 块里做)。

### 陷阱 2:Release 烧录必须签名

**症状**:`STM32_Programmer_CLI -w` 直接烧 ELF,烧录显示成功,但 Flash boot 上电不运行。

**原因**:链接脚本 `ROM ORIGIN = 0x70100400`,前 0x400 字节留给签名头。直接烧 ELF 会让
这 1KB 是空的(0xFF),FSBL 找不到合法 header 拒绝引导。

**修复**:走完整签名流程(见 [Release 完整烧录流程](#release-完整烧录流程))。`Flash Release (signed)` task 已经处理。

### 陷阱 3:Flash boot 卡死后 SWD 失联

**症状**:烧了坏的 Appli,Flash boot 上电后 MCU 跑进异常,SWD 连不上,无法烧新固件。

**修复**:断电 → 切回 Development boot → 上电。SWD 立刻恢复。这就是为什么所有烧录
都先要求切到 Development boot —— 不只是"最佳实践",是"翻车了能救回来"。

### 陷阱 4:VS Code 自带 cmake 路径污染

**症状**:VS Code CMake Tools 用 PATH 里第一个找到的 cmake,可能不是 CubeCLT 的版本,
导致 Generator 不一致或库不兼容。

**修复**:`.vscode/settings.json` 已经显式 pin:

```json
"cmake.cmakePath": "D:/ST/STM32CubeCLT_1.21.0/CMake/bin/cmake.exe",
"cmake.generator": "Ninja",
"cmake.configureSettings": { "CMAKE_MAKE_PROGRAM": "D:/ST/STM32CubeCLT_1.21.0/Ninja/bin/ninja.exe" },
"cmake.environment": { "PATH": "D:/ST/STM32CubeCLT_1.21.0/...;${env:PATH}" }
```

不要替换成 STM32Cube IDE 扩展(`stm32cube-ide-build-cmake`)的 `cube-cmake.exe` —— 它是 wrapper,会引入额外不可控行为。

### 陷阱 5:`Address: 0x8000000` 启动地址不对

**症状**:`STM32_Programmer_CLI -w elf --start` 加载到 RAM 后,日志显示 `RUNNING Program ... Address: 0x8000000`,程序不跑。

**原因**:`--start` 默认让 MCU 硬件复位,从默认 boot 地址(`0x08000000` boot ROM)启动,而不是从 ELF entry point 启动。

**修复**:用 `-g <RAM_VECTOR_TABLE_ADDR>` 替代 `--start`。本工程 LRUN 模式用 `-g 0x34000400`。

### 陷阱 6:Debug/Release Appli build 目录不分离(已修复,但要知道为什么)

**症状**:跑 "Build Release" 后烧录,Flash boot 模式行为像 Debug 版本(LED 不闪 / 卡死)。
读 ELF 发现 `Entry point address` 是 `0x34xxxxxx`(RAM 地址),不是 Release 应有的 `0x70xxxxxx`。
甚至 `cmake --build --preset Release` 报 `ninja: error: unknown target 'install'`。

**原因**:CubeMX 生成的 `mx-generated.cmake` 写死了
`ExternalProject_Add(... BINARY_DIR ${CMAKE_SOURCE_DIR}/Appli/build ...)`,**没带 build type
后缀**。后果:
- 顶层 `build/Debug` 和 `build/Release` 各自独立 ✓
- 但 Appli 子项目永远共用同一个 `Appli/build` ✗
- 谁先 configure 谁锁定 build type,后续切 preset 不会触发 Appli reconfigure
  (CMake 不认为 CMAKE_BUILD_TYPE 改变是 reconfigure 触发条件)

**修复**(根 `CMakeLists.txt` 已实施):读 `mx-generated.cmake` → 字符串替换 BINARY_DIR
→ 写到 build 目录 → include 修补后副本。完整代码见 [前置准备](#前置准备) 上方的"工程
布局"段或直接看 `CMakeLists.txt`。

**为什么不直接改 `mx-generated.cmake`**:CubeMX 重新生成会覆盖。文件 patch 方案只读源
文件,patch 写入 build 目录,所以 CubeMX regenerate 之后下次 configure 自动重新 patch,
**零维护成本**。

**为什么不用 `function(ExternalProject_Add)` wrapper**:CMake 的 `set(args ${ARGN})` 会
**默默丢失空字符串元素**,而 `mx-generated.cmake` 的 `INSTALL_COMMAND ""` 用空字符串禁用
install 步骤。空串被丢失后,ExternalProject 会跑默认的 `ninja install`,但 Appli 没有
install target,build 失败。这是 CMake list 类型的固有限制,wrapper 思路走不通。

### 陷阱 7:HyperRAM region 必须保持 Non-Cacheable(EXTRAM cache 是死路)

**症状**:把 `BSP/SYS/sys.c::sys_mpu_config()` 里 0x90000000 起 32 MiB region 改成 Normal
Write-Back Cacheable + RW-Allocate 后,UI 启动看似正常,**第一次进入 `lv_timer_handler()`
时 BusFault**。CFSR=0x8200 (PRECISERR + BFARVALID),BFAR=0x1C(NULL+offset 一类的小地址)。

**原因**:STM32N6 的 XSPI memory-mapped HyperRAM region 不能正确处理 M55 D-cache eviction
时可能产生的某些总线事务(推测是 partial cache-line write burst,HyperBus 协议要求固定边界
的整线 transaction,sub-line write 触发总线响应失败)。

**修复**:保持 `INNER_OUTER(MPU_NOT_CACHEABLE)`(默认)。如果想加速 LVGL 堆访问,**只能从
LVGL 端做**:partial buffer 改放内部 RAM(已实施)、把热数据 alloc 进内部 RAM 池。

**注意**:这个陷阱已在 `BSP/SYS/sys.c` 注释里记录。任何人想让 EXTRAM 走 cache 之前,先看
那段注释 + `docs/superpowers/specs/2026-05-31-startup-time-optimization-design.md` 的
"第 5 项 — FAILED" 段。两个地方都明确写了"不可行 + 现象 + 根因"。

---

## Troubleshooting

### `STM32_Programmer_CLI`: "Unable to get core ID"

→ MCU 处于异常/锁死状态。切到 Development boot 再上电。如果还不行,试 `mode=HOTPLUG`。

### `STM32_Programmer_CLI`: "failed to erase memory"

→ External Loader 没工作。检查:
1. 板子是不是 Development boot 模式
2. `-el` 路径对不对(loader 文件应在仓库根)
3. 是不是 FSBL 还没烧过(没有 FSBL,XSPI2 Flash 的时钟和管脚未初始化,Loader 操作不了)

### ST-LINK GDB Server 启动失败:"Failed to halt target"

→ STM32N6 在某些状态下 reset+halt 失败。变通方法:

1. 先用 STM32_Programmer 把 CPU halt 住(用 shared 模式):
   ```powershell
   STM32_Programmer_CLI -c port=SWD mode=UR shared=enable -halt
   ```
2. 然后启动 GDB Server 用 attach 模式:
   ```powershell
   ST-LINK_gdbserver.exe -p 61234 -l 1 -d -z 61235 -s `
     -cp D:\ST\STM32CubeCLT_1.21.0\STM32CubeProgrammer\bin -t -g
   ```
   关键参数:`-t`(shared)、`-g`(attach,不主动 reset)。

### LED 完全不动 / 程序行为异常

二分诊断套路(已经救过一次命):

1. **怀疑硬件路径**:在 `USER CODE BEGIN 1`(`HAL_Init` 之前)用纯寄存器闪 LED,完全不依赖 HAL/SysTick。能闪 → 硬件 OK,问题在后面初始化代码。
2. **怀疑 init 卡死**:在 `USER CODE BEGIN 2`(所有 `MX_*_Init` 之后)再闪 LED。能闪 → init 都过了。看不到 → 卡在某个 init,用 `#define MX_XXX_Init() ((void)0)` 二分定位。
3. **注意 cache 影响时间**:`SCB_EnableICache/DCache` 启用后,从 Flash 取指快得多,纯 NOP 软延时变得很短。诊断 LED 在 cache 启用后要把延时增大 ~10x 才看得见。

### Run from RAM (Debug) 命令成功但 LED 不闪

**症状**:`STM32_Programmer_CLI -w … -g 0x34000400` 显示 `Start operation achieved successfully`,
但 LED 不动,程序明显没在跑。

**根本原因**:STM32N6 上 `STM32_Programmer_CLI` 的 `-g <addr>` 启动**对 CPU 状态高度敏感**。
单独的 `-w + -g` 命令链有时能工作、有时不能,触发条件包括:
- 之前 Flash boot 跑过坏 Appli 卡死过
- 多次 SWD 操作后 ST-LINK 内部状态不一致
- 上次 `-g` 之后 CPU 进了某种异常状态(WFI、HardFault、TrustZone 锁等)

**当前结论**:不要再把 `STM32_Programmer_CLI -w <Debug ELF> -g 0x34000400`
当作默认 RAM 下载方式。它即使能连上并 halt 住 N6,也可能在访问 `0x34000400`
内部 SRAM 时 0% 失败:

```powershell
Error: failed to download  Sector[0]
Error: failed to read the requested memory content
```

**默认修法**:使用上文"加载到 RAM 运行(Debug)"里的 OpenOCD + GDB 流程。GDB 的
`load` 按 ELF section 写入 RAM,然后显式设置:

```gdb
set $sp = *((unsigned long*)0x34000400)
set $pc = *((unsigned long*)0x34000404)
```

这等价于从 RAM vector table 启动,但比 Programmer 的 `-g 0x34000400` 更稳定。
`.vscode/tasks.json` 里的 **Run from RAM (Debug)** 也已经切到这条路线。

**如果 OpenOCD + GDB 仍然不能下载或启动**,按这个顺序排查:

1. **完整断电 + 上电循环**:拔 USB → 等几秒 → 重新上电(BOOT 仍在 Development boot)。
   清掉 SoC 内部所有残留状态。`-halt` 也救不了的状态,断电一定能清。
2. **改用 GDB 启动**(GDB 处理 SP/PC/VTOR 比 STM32_Programmer 的 `-g` 更稳),
   见上面 "ST-LINK GDB Server 启动失败" 的步骤。
3. **检查烧的是不是正确版本的 ELF**:`arm-none-eabi-readelf -h <elf> | grep "Entry point"`
   - Debug ELF entry 应在 `0x34xxxxxx`(内部 RAM)
   - Release ELF entry 应在 `0x70xxxxxx`(外部 Flash)
   如果 Debug ELF entry 在 Flash 区域,或 Release ELF entry 在 RAM 区域,
   说明 `mx-generated.cmake` 的 BINARY_DIR patch 没生效(参考根 `CMakeLists.txt`),
   或者 build type 切换没真正触发 reconfigure。

**诊断技巧**:在 `USER CODE BEGIN 1` 临时插一段纯寄存器闪 LED 代码(不依赖任何 HAL):
```c
RCC->AHB4ENR |= (1U << 4);
GPIOE->MODER &= ~(3U << 20); GPIOE->MODER |= (1U << 20);
for (int n = 0; n < 10; n++) {
    GPIOE->ODR ^= (1U << 10);
    for (volatile uint32_t d = 0; d < 800000; d++) { __NOP(); }
}
```
能看到 5 次闪 = 程序跑到 `main()`,问题在后面的 init/HAL 调用;完全不闪 = `Reset_Handler`/`SystemInit`
没跑起来或 `-g` 启动方式失败,继续上面的恢复步骤。

### Cmake 找不到 ninja:"CMAKE_MAKE_PROGRAM is not set"

→ CubeCLT 没在 PATH。在新终端验证:`ninja --version`。如果失败,把
`D:\ST\STM32CubeCLT_1.21.0\Ninja\bin` 加进用户 PATH,**关掉重开 VS Code/终端**(不是只重开终端)。

---

## 内存与启动地址参考

| 区域 | 地址 | 用途 |
|------|------|------|
| 内部 RAM | `0x34000000` ~ `0x34200000` (2MB) | LRUN 模式代码、所有运行时数据 |
| LRUN 入口(vector table) | `0x34000400` | Debug 模式 `-g` 启动地址 |
| 外部 Flash(XSPI2) | `0x70000000` 起 | NOR Flash MX25UM25645G,32MB |
| FSBL 镜像 | `0x70000000`(扇区 0) | 由开发板厂家烧录 |
| Appli 签名头 | `0x70100000` ~ `0x70100400` | STM32N6 v2.3 header,1KB |
| Appli 代码段 | `0x70100400` 起 | 链接脚本 `ROM ORIGIN` |
| 外部 HyperRAM(XSPI1) | `0x90000000` ~ `0x92000000` (32MB) | 由 FSBL 初始化,Appli 不要重复 init |

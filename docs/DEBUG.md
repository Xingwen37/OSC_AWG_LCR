# GDB 断点调试指南

VS Code / Cursor 里按 F5 打断点、单步、看寄存器/外设。**Debug 配置专用**(代码在内部 RAM,
LRUN 链接脚本)—— Release 配置是 Flash boot,FSBL 已经接管硬件,在那条路径上调试不实用。

整条链路:**Cortex-Debug 扩展 + xPack OpenOCD 0.12.0-7(注入 N6 target cfg) + arm-none-eabi-gdb**。

> 本文中的 OpenOCD 只服务于 F5 断点、单步和寄存器观察。固件烧录、RAM 启动及
> 硬件验证统一使用 STM32CubeProgrammer CLI；不要用 OpenOCD 替代 CubeProgrammer
> 执行 `Run from RAM`。

---

## 流程速查

1. **板子 BOOT1 = 3.3V**(Development boot,跟 `Run from RAM (Debug)` task 同款配置)
2. VS Code 左侧 Run and Debug 面板,下拉选 **Debug (OpenOCD)**
3. **F5**

期望流程:
- Build Debug(自动 preLaunchTask)
- OpenOCD 启动:`interface/stlink.cfg + target/stm32n6x.cfg` 连 ST-LINK,halt N6
- GDB 连 OpenOCD 的 3333/50000 端口
- `load` 把 Debug ELF 灌进内部 RAM
- 从 vector table 取 SP/PC 跳到 Reset_Handler
- HW 断点停在 `main()` 第一行

进入调试后:**F10** 单步跳过 / **F11** 单步进入 / **Shift+F11** 跳出 / **F5** 继续 /
**Shift+F5** 停止。代码行号左边点一下加断点(红点)。

---

## 一次性环境准备

仓库根有 `tools/xpack-openocd-0.12.0-7/`(已 `.gitignore`)。新克隆仓库或换机器,需要重新搭:

### 1. 下载 xPack OpenOCD

```powershell
$url = "https://github.com/xpack-dev-tools/openocd-xpack/releases/download/v0.12.0-7/xpack-openocd-0.12.0-7-win32-x64.zip"
$zip = "tools/xpack-openocd.zip"
New-Item -ItemType Directory -Force -Path tools | Out-Null
Invoke-WebRequest $url -OutFile $zip -UseBasicParsing
Expand-Archive $zip -DestinationPath tools/ -Force
Remove-Item $zip
```

xPack 0.12.0-7(2025-10 构建,实际是 0.12.0+dev-02228)有 Cortex-M55 / ARMv8-M 支持。
但**它的 `tcl/target/` 没有 `stm32n6x.cfg`** —— xPack 跟随 OpenOCD release 0.12.0 节奏,
N6 target 是后来才合入上游 master 的。

### 2. 注入 N6 target 配置(关键)

从上游 master 拉 `stm32n6x.cfg` 放进 xPack 的 scripts 目录,**用 UTF-8 无 BOM 编码**
(OpenOCD 的 Tcl 解析器吃不下 BOM):

```powershell
$cfg = Invoke-WebRequest "https://raw.githubusercontent.com/openocd-org/openocd/master/tcl/target/stm32n6x.cfg" -UseBasicParsing
[System.IO.File]::WriteAllText(
    "tools/xpack-openocd-0.12.0-7/openocd/scripts/target/stm32n6x.cfg",
    $cfg.Content,
    (New-Object System.Text.UTF8Encoding($false))
)
```

`stm32n6x.cfg` 是纯 Tcl,没有 OpenOCD C 代码依赖 —— 处理 N6 的 TrustZone 双 AP
(ap0 = mem_ap、ap1 = cortex_m)、安全/非安全态切换、debug-during-low-power、
关 watchdog-on-halt 这些。注入后 xPack 立刻能跑 N6。

### 3. 装 Cortex-Debug 扩展

```
ext install marus25.cortex-debug
```

或扩展面板搜 `cortex-debug`(发布者 marus25)。已经有就跳过。

### 4. 烟雾测试

板子接好,BOOT1 = 3.3V,断电重上电,然后:

```powershell
& "tools/xpack-openocd-0.12.0-7/bin/openocd.exe" `
  -f interface/stlink.cfg -f target/stm32n6x.cfg `
  -c "init; reset halt; sleep 500; exit"
```

期望看到:
```
Info : [stm32n6x.cpu] Cortex-M55 r1p1 processor detected
Info : [stm32n6x.cpu] target has 8 breakpoints, 8 watchpoints
stm32n6x.cpu in Secure state
[stm32n6x.cpu] halted due to debug-request
```

到这一步 OpenOCD 链路 OK,可以 F5 了。

---

## launch.json 配置详解

```json
{
  "name": "Debug (OpenOCD)",
  "type": "cortex-debug",
  "request": "launch",
  "servertype": "openocd",
  "serverpath": "${workspaceFolder}/tools/xpack-openocd-0.12.0-7/bin/openocd.exe",
  "configFiles": [
    "interface/stlink.cfg",
    "target/stm32n6x.cfg"
  ],
  ...
  "overrideLaunchCommands": [ ... ],
  ...
  "preLaunchTask": "Build Debug"
}
```

`servertype: openocd` + `configFiles` 让 Cortex-Debug 自己起 OpenOCD,把
`-f interface/stlink.cfg -f target/stm32n6x.cfg` 拼上去。GDB 端口
(默认 3333,Cortex-Debug 自己挑 50000+)由扩展自动协商,不用手填。

`preLaunchTask: "Build Debug"` 每次 F5 之前自动跑 cmake build,代码改了不用手动编译。

### overrideLaunchCommands —— 接管启动序列

Cortex-Debug 默认的启动序列(`monitor reset halt → load → monitor reset halt → tbreak main → continue`)
**最后一次 reset 会把 PC 拉回 boot ROM**,而 Debug 配置代码在 RAM、boot ROM 不知道
我们的代码在哪,启动就此停摆。

`overrideLaunchCommands` 替换整套序列:

```jsonc
[
  "monitor reset halt",                              // 1. 干净 halt
  "monitor gdb_breakpoint_override hard",            // 2. 强制硬件断点
  "monitor mww 0xE0002000 0x00000002",               // 3. 关 FPB(KEY=1, ENABLE=0)
  "monitor mww 0xE0002008 0",                        // 4. 清 8 个 FP_COMP
  "monitor mww 0xE000200c 0",
  "monitor mww 0xE0002010 0",
  "monitor mww 0xE0002014 0",
  "monitor mww 0xE0002018 0",
  "monitor mww 0xE000201c 0",
  "monitor mww 0xE0002020 0",
  "monitor mww 0xE0002024 0",
  "monitor mww 0xE0002000 0x00000003",               // 5. 重启 FPB(KEY=1, ENABLE=1)
  "load",                                            // 6. 灌 ELF 进 RAM
  "set $sp = *((unsigned long*)0x34000400)",         // 7. SP = vector_table[0]
  "set $pc = *((unsigned long*)0x34000404)",         // 8. PC = Reset_Handler
  "thbreak main",                                    // 9. 临时 HW 断点 @ main
  "continue"                                         // 10. 跑
]
```

**第 7、8 步是核心**:从 vector table(linker script 把它放在 0x34000400)取
初始 SP 和 Reset_Handler 入口。这里是交互式调试器内部的启动逻辑；
**Run from RAM (Debug)** task 则由 STM32CubeProgrammer CLI 完成下载和启动。

**第 2 步 + 第 9 步**:见下面 "硬件断点 vs 软件断点"。

---

## 硬件断点 vs 软件断点(必读)

OpenOCD 0.12 + STM32N6 上 **软件断点会泄漏**:

- gdb 设软件断点 → OpenOCD 把 RAM 该地址的指令改成 `0xBE00`(Thumb BKPT)
- 命中后 gdb 让 OpenOCD 把原指令写回
- **OpenOCD 这步在 N6 上不可靠** —— RAM 里的 BKPT 留下,gdb 自己以为擦了
- 接下来 continue/step 跑到那地址,芯片再次执行 BKPT,gdb 看见个"不认识的"
  trap,反复在同一 PC 停下,F10 也推不动

工艺修复:

- `monitor gdb_breakpoint_override hard` 把 gdb 所有断点(包括 UI 红点)强制走 FPB
- `thbreak main` 显式临时 HW 断点(替代 `tbreak`)
- 启动时清 FPB 防止上一会话的硬件断点残留

**代价**:Cortex-M55 只有 8 个 FP_COMP,即同时最多 8 个断点。日常够用,要打 9 个以上
gdb 会报 `Cannot insert breakpoint`。

**怎么知道有断点泄漏了**?症状:
- F5 continue 一次,立刻又停在同一 PC
- F10 / F11 不推进(CALL STACK 显示 running 不停 / 或瞬间 SIGTRAP 回原地)
- DEBUG CONSOLE 里 `info breakpoints` 看不到对应条目
- DEBUG CONSOLE 里 `monitor mdh <pc>` 显示 `0xbe00`(BKPT)而不是真指令

如果遇到了,确认现在 launch.json 用的是 `thbreak main` + `gdb_breakpoint_override hard`。
如果配置正确还出问题,在 DEBUG CONSOLE 手动写回原指令(从 ELF 里 readelf 找原指令值):
```
monitor mwh <地址> <原指令>
```

或最暴力:重启调试,新一次 `load` 会把 RAM 全覆盖一遍,BKPT 字节自然没了。

---

## 调试器面板用法

进调试态后,左边栏会出现:

| 面板 | 作用 |
|------|------|
| **VARIABLES** | 当前栈帧的局部 + 全局变量 |
| **WATCH** | 自定义表达式,例如 `*(uint32_t*)0x90000000`(直读 HyperRAM) |
| **CALL STACK** | 调用栈,点任一帧切到那里看变量 |
| **BREAKPOINTS** | 所有断点开关 |
| **CORTEX PERIPHERALS** | 外设寄存器树形浏览(SVD 驱动)—— GPIOG、TIM3、LTDC、XSPI1 全部按位段展开,光标停在某 bit 上显字段含义。**调外设 bring-up 必看** |
| **CORTEX REGISTERS** | R0-R15、xPSR、PSR、PRIMASK、CONTROL、MSP/PSP、MSP_LIM/PSP_LIM,以及 v8-M 特有的 *_S/*_NS 安全态分身 |
| **MEMORY**(命令面板:`Cortex-Debug: View Memory`)| 任意地址范围内存查看,可写 |

**DEBUG CONSOLE** 标签页(不是 TERMINAL):接受**裸 GDB 命令**,不要加 `-exec` 前缀。
常用:
- `info breakpoints` —— 看所有断点
- `info registers` / `i r` —— 看所有寄存器
- `i r pc msp xpsr` —— 看指定寄存器
- `x/4i $pc` —— 反汇编 PC 处 4 条指令(注意 gdb 会替换软件断点位置,真实字节用 `monitor mdh/mdw`)
- `monitor halt` / `monitor resume` —— 不经 gdb 直接控制 OpenOCD
- `monitor reset halt` —— 复位并 halt
- `print var` / `p var` —— 打印变量
- `set var x = 42` —— 改变量

---

## Troubleshooting

### F5 报 "Failed to launch" / OpenOCD 启动失败

**最常见原因**:芯片 SWD 卡死(N6 在某些 debug session 残留状态下连不上)。修法:

1. 拔 USB → 等 5 秒 → 重插(BOOT1 还在 3.3V 位置)
2. 关掉 IDE 里残留的 OpenOCD / arm-none-eabi-gdb 进程:
   ```powershell
   Get-Process openocd,arm-none-eabi-gdb,ST-LINK_gdbserver,stlinkserver -EA SilentlyContinue | Stop-Process -Force
   ```
3. 命令行手动跑一次 OpenOCD 看真实报错(同上"烟雾测试"那段)

### Cannot insert breakpoint(断点过多)

只有 8 个 FP_COMP 够用,但日常确实可能超。删几个不用的 UI 红点。
临时调试可以单独加大几个,关闭其余。

### CALL STACK 显示 "running" 不动

OpenOCD <-> gdb 通信卡了,芯片可能跑飞。先点工具栏 **Pause**(▮▮)看停在哪。
如果 PC 在合理位置(例如某个延时循环里) → 正常,芯片在跑你的代码。
如果 PC 跳到 0x18000000+(boot ROM)或 0x00000000 附近 → 多半 HardFault 了,
看 SCB->CFSR / SCB->HFSR / SCB->MMFAR / SCB->BFAR 定位。

### 调试器入口能进,但 SCB_EnableICache / SCB_EnableDCache 跑不过去

经典软件断点泄漏症。详见上面 "硬件断点 vs 软件断点"。

### F10 单步,源码定位变了但 PC 没动

跟上一条同源 —— 软件断点把指令改成 BKPT,gdb 步进时只更新源映射不挪 PC
(因为 BKPT 立即 trap 回来)。换 HW 断点。

### 想确认 OpenOCD 当前在做什么

看 TERMINAL 标签页的 **gdb-server** 子标签 —— OpenOCD 的实时日志在那。
"Cortex-Debug: gdb-server output" 是 Cortex-Debug 视角的简化版,出问题了
要看完整输出就看 TERMINAL → gdb-server。

---

## 为什么不用 ST-LINK GDB Server

`STM32CubeCLT 1.21.0` 自带的 `ST-LINK_gdbserver.exe` 7.13.0 在我们这套环境上
**halt N6 不可靠 + 共享/attach 模式 session 创建失败**:

- `gdbserver -k --halt`(under-reset connect):`Failed to halt target` 必现
  (Programmer_CLI 同硬件能成功 halt,gdbserver 自己的 halt 路径就是坏的)
- `gdbserver -t -g`(共享 + attach):靠 Programmer 预 halt 后 gdbserver 起得来,
  但 gdb 一连上立刻 `Session manager. Fail starting session.`,
  qSupported 响应里夹杂 garbled `timeout` 字符串

排查过的不工作组合:
- cppdbg `serverStarted: "Waiting for connection"`(老正则)→ 7.13.0 输出里没有
- cppdbg `serverStarted: "SWD Debug : Enabled"` + `-k`(under-reset)→ session 失败
- Cortex-Debug `servertype: stlink` + 各种 `serverArgs` → ready-detect 超时
- Cortex-Debug `servertype: external` + 手动 Programmer halt + gdbserver `-t -g` →
  session 创建 100% 失败

OpenOCD 一次到位 —— 直接走 ST-LINK USB 协议,不经过 ST-LINK Server 中间层,
也没有 ST 那个 session manager 的 bug。

---

## 见此为止

- `.vscode/launch.json` —— Debug (OpenOCD) 与 Attach (OpenOCD) 两份配置
- `.vscode/tasks.json` —— Build Debug 等(`preLaunchTask` 引用)
- `tools/xpack-openocd-0.12.0-7/` —— OpenOCD 二进制(`.gitignore`,需手动准备)
- `BUILD_AND_FLASH.md` —— build / flash 全流程(本文专攻 GDB 调试)

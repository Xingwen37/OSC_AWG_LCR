# User_UI

多功能仪器 GUI — 集成示波器（OSC）、任意波形发生器（AWG）、数字万用表（DWM）。

- 显示分辨率：800 × 480
- 语言：C99
- UI 框架：LVGL v9.0（SDL2 后端，PC 仿真）
- 架构：MVP + 数据层（data/）+ 内核调度层（core/）

---

## 架构概览

```
main.c
 └─ ui_kernel_init() / ui_kernel_tick()
     └─ 按链接段 ui_modules 遍历已注册模块
         ├─ init(screen)     ← view 创建 widget
         ├─ update()         ← model 写 data → view 读 snapshot 刷 UI
         └─ event_init()     ← presenter 绑定事件回调
```

### 数据流

```
[生产者 / 事件回调]
  └─ *_data_set_*(...)      ← UI_LOCK + write + version++ + UI_UNLOCK
        │  mirror → 过渡期写回（已全部移除）
        ▼
[osc_data / awg_data / dwm_data]   ← 线程安全快照层
        │
  *_data_snapshot(&s)       ← 消费者一次性拷贝（加锁）
        ▼
[view update]
  version 脏标志 → 跳过 / lv_label_set_* / lv_obj_invalidate
```

波形双缓冲（SPSC，lock-free read）：

```
生产者: osc_data_waveform_back_buffer(ch) → 写 → osc_data_waveform_commit(ch, len)
消费者: osc_data_waveform_acquire(ch, &ptr, &len) → 遍历（无锁）
```

---

## 目录结构

```
User_UI/
├── core/                        # 调度内核
│   ├── ui_kernel.c/h            #   模块表遍历 + 分频调度
│   └── ui_module.h              #   UI_MODULE_REGISTER 宏 + ui_module_t 描述符
│
├── data/                        # 线程安全数据层（不含 lvgl.h）
│   ├── ui_sync.h/c              #   UI_LOCK/UNLOCK 跨 OS 抽象（pthread / FreeRTOS）
│   ├── osc_data.h/c             #   OSC 状态快照 + 波形 SPSC 双缓冲
│   ├── awg_data.h/c             #   AWG 状态快照
│   └── dwm_data.h/c             #   DWM 状态快照
│
├── common/                      # 共享类型 / 工具（无业务状态）
│   ├── ui_conf.h                #   颜色常量、通道枚举、全局尺寸
│   ├── ui_osc_types.h/c         #   OSC 专用枚举、常量、META 表
│   ├── ui_awg_types.h/c         #   AWG 专用枚举、波形类型表
│   ├── ui_dwm_types.h/c         #   DWM 专用枚举、测量类型表
│   ├── ui_units.h/c             #   lv_label_set_val_auto（SI 自动量程）+ anim_drawer_y
│   └── ui_geometry.h/c          #   像素 ↔ 物理量换算（ui_geom_px_to_time/voltage/freq）
│
├── models/                      # 业务逻辑（读 data → 计算 → 写 data，不含 lvgl widget）
│   ├── model_osc_waveform_producer.c/h   # 波形数据生产（测试数据 → back-buffer + commit）
│   ├── model_osc_channel_bar.c/h         # OSC 通道条：测量值更新
│   ├── model_osc_toolbar_panel.c/h       # OSC 工具栏面板：选中页 / 可见状态
│   ├── model_osc_vertical_settings.c/h   # 垂直设置页状态
│   ├── model_osc_horizontal_settings.c/h # 水平设置页状态
│   ├── model_osc_trigger_settings.c/h    # 触发设置页状态
│   ├── model_osc_cursors_panel.c/h       # 光标面板：dX/dY/freq 计算
│   ├── model_awg_channel_bar.c/h         # AWG 通道条：参数更新
│   └── model_dwm_readout_bar.c/h         # DWM 读数条：测量值更新
│       model_module_switcher.c/h         # 模块切换（OSC/AWG/DWM）状态
│
├── views/                       # 纯 LVGL widget 创建与刷新（无业务逻辑）
│   │
│   ├── # ── OSC ──────────────────────────────────────────────────────
│   ├── view_osc_main_area.c/h           # OSC 主屏区域（grid + cursor sliders/lines + 波形画布）
│   ├── view_osc_toolbar_panel.c/h       # OSC 工具栏容器（含四个设置页）
│   ├── view_osc_toolbar_tabs.c/h        # OSC 工具栏 tab 按钮（Vertical/Horizontal/Trigger/Cursors）
│   ├── view_osc_vertical_settings.c/h   # 垂直设置页 widget
│   ├── view_osc_horizontal_settings.c/h # 水平设置页 widget
│   ├── view_osc_trigger_settings.c/h    # 触发设置页 widget
│   ├── view_osc_cursors_panel.c/h       # 光标值面板 widget
│   ├── view_osc_channel_bar.c/h         # OSC 通道条（测量值 label + CH 使能按钮）
│   ├── view_osc_meas_picker_modal.c/h   # OSC 测量项选择浮窗（drawer 动画）
│   │
│   ├── # ── AWG ──────────────────────────────────────────────────────
│   ├── view_awg_channel_bar.c/h         # AWG 通道条（频率/Vpp/Offset label）
│   ├── view_awg_wave_picker_modal.c/h   # AWG 波形类型选择浮窗
│   │
│   ├── # ── DWM ──────────────────────────────────────────────────────
│   ├── view_dwm_readout_bar.c/h         # DWM 读数条（测量值 label）
│   │
│   └── # ── 共用 ─────────────────────────────────────────────────────
│       view_module_switcher.c/h          # 左侧模块切换侧边栏
│
├── presenters/                  # 事件绑定 + 跨层协调（可读 widget，可写 data）
│   ├── presenter_osc_main_area.c/h           # 波形绘制回调 + cursor slider 几何换算
│   ├── presenter_osc_toolbar_panel.c/h       # 工具栏导航按钮事件
│   ├── presenter_osc_toolbar_tabs.c/h        # (合并在 presenter_osc_toolbar_panel 内)
│   ├── presenter_osc_cursors_panel.c/h       # cursor 轴切换按钮事件
│   ├── presenter_osc_vertical_settings.c/h   # 垂直设置事件（预留）
│   ├── presenter_osc_horizontal_settings.c/h # 水平设置事件（预留）
│   ├── presenter_osc_trigger_settings.c/h    # 触发设置事件（预留）
│   ├── presenter_osc_channel_bar.c/h         # CH 使能按钮 + 测量项浮窗触发
│   ├── presenter_osc_meas_picker_modal.c/h   # 测量项勾选事件
│   ├── presenter_awg_channel_bar.c/h         # AWG 通道条点击 → 浮窗动画
│   ├── presenter_awg_wave_picker_modal.c/h   # AWG 波形选择按钮事件
│   ├── presenter_dwm_readout_bar.c/h         # (DWM 无事件，预留)
│   └── presenter_module_switcher.c/h         # 模块切换按钮事件 → handle_module_change
│
└── assets/
    ├── fonts/
    │   └── font_montserrat_14.c
    └── images/
        ├── img_knob_bg.c
        └── img_knob_rot.c
```

---

## 模块注册方式

每个模块在 **view** 文件尾部用宏注册到链接段，无需手动维护调用列表：

```c
UI_MODULE_REGISTER(osc_channel_bar) = {
    .name             = "osc_channel_bar",
    .init             = osc_channel_bar_init_cb,   // dwm_data_init_once + model_init + view_init
    .update           = osc_channel_bar_update_cb, // model_update + view_update
    .event_init       = event_init_osc_channel_bar,
    .update_period_ms = 100,                        // 0 = 每帧，>0 = 分频
};
```

`ui_kernel_tick()` 按 `update_period_ms` 分频调度，避免高频全量刷新。

---

## 已实现功能

| 模块 | 功能 |
|------|------|
| OSC | 波形显示（双缓冲 + 30Hz 刷新）、grid、时间/电压刻度标注 |
| OSC | 双通道测量值底部条（Freq/Vmin/Vmax/Vavg/Vpp/Uptime 等 8 项） |
| OSC | 测量项选择浮窗（drawer 动画） |
| OSC | 双游标（X/Y 轴 slider）+ 物理量换算（ms/V/Hz） |
| OSC | 工具栏面板（Vertical / Horizontal / Trigger / Cursors 四页） |
| OSC | 工具栏 tab 导航 |
| AWG | 双通道参数底部条（Freq/Vpp/Offset） |
| AWG | 波形类型选择浮窗（Sine/Square/Triangle/Pulse/Noise） |
| DWM | 测量值读数条（自动 SI 量程） |
| 共用 | 左侧模块切换侧边栏（OSC / AWG / DWM） |

---

## 待实现

- OSC 垂直 / 水平 / 触发设置页内容（当前为空占位）
- AWG / DWM 主设置栏
- 真实 ADC 采集接入（当前波形为 PC 端测试数据）
- FreeRTOS 多线程验证（数据层接口已为 RTOS 设计）

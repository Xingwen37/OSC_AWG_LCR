# 整机系统框图

本文给出 OSC / AWG / LCR 整机工程总览框图。图中重点表达当前系统的软件、固件、FPGA、显示存储和模拟信号链关系；它不是寄存器级详图。

报告插图建议优先使用：

![OSC / AWG / LCR 整机系统框图](assets/system_block_diagram_report_clean.png)

- 矢量版：`docs/assets/system_block_diagram_report_clean.svg`
- 位图版：`docs/assets/system_block_diagram_report_clean.png`，3200 x 1800

```mermaid
flowchart LR
    subgraph user["用户 / 触摸 UI"]
        operator["用户操作"]
        touch["电容触摸屏"]
        lcd["RGB LCD 面板"]
    end

    subgraph storage_display["板载存储与显示"]
        hyperram["XSPI1 HyperRAM\n32 MB @ 0x90000000\nLTDC framebuffer / LVGL heap"]
        norflash["XSPI2 NOR Flash\n32 MB @ 0x70000000\nFSBL + signed Appli XIP"]
        ltdc_dma2d["LTDC + DMA2D\nRGB565 framebuffer blit"]
    end

    subgraph mcu["STM32N647 固件 / Appli"]
        boot["FSBL / Appli 启动\nDebug RAM run 或 Release Flash boot"]
        lvgl["LVGL v9.0\nTIM3 1 kHz tick"]
        userui["User_UI MVP\nmodels / views / presenters"]
        backend["ui_fpga_backend\nThreadX 后端线程"]
        axil_api["fpga_axil API\n32-bit AXI-Lite read/write"]
        gpdma["GPDMA1\nSPI2-5 TX/RX DMA\n.noncacheable buffers"]
        spi_hosts["SPI2 / SPI3 / SPI4 / SPI5\nMCU SPI masters\n当前 UI 默认主要走 SPI4"]
        ui_data["OSC / AWG / LCR 数据模型\n波形显示与测量结果"]
    end

    subgraph link["MCU 到 FPGA 通信"]
        spi_wires["SPI2-5 物理链路\nSCK / MOSI / MISO / CS"]
        protocol["MCU SPI AXI-Lite 协议\nACK / CRC / seq / 32-bit word"]
    end

    subgraph fpga["FPGA ac7100b_ad_da 子系统"]
        spi_bridge["SPI2-5 AXI-Lite bridge\n每路可访问同一 CSR 窗口"]
        smartconnect["AXI SmartConnect\n仲裁 / 串行化访问"]
        csr["CSR / register map\nbase 0x00200000\nID 0x41444441"]
        dac8562_ctrl["DAC8562 控制\nOUTA / OUTB / AGC 电压"]
        awg_core["AD9708 双路 AWG\nDDS / 波形 / 频率 / 相位"]
        adc_frontend_ctrl["AD9288 前端控制\nx1 / x10 量程与状态"]
        scope_core["Scope / Trigger / Capture\n预触发 / 深度 / readout"]
        iq_core["IQ / 幅相测量\nI/Q / Mag / Phase"]
        fft_core["FFT 1024 点\n功率谱 / peak bin"]
        adc_stats["ADC stats\nmin / max / clip / sum"]
    end

    subgraph analog["模拟前端 / 仪器接口"]
        awg_out["AWG CH1 / CH2 模拟输出"]
        osc_in["OSC CH1 / CH2 模拟输入"]
        lcr_port["LCR 测试端口"]
        analog_frontend["模拟前端\n耦合 / 衰减 / AGC"]
        ad9708["AD9708 x2\n高速 DAC"]
        ad9288["AD9288\n双通道 ADC"]
        dac8562["DAC8562\n双通道精密 DAC"]
    end

    operator -->|"点按 / 调参"| touch
    touch -->|"BSP TOUCH 输入"| lvgl
    lvgl -->|"事件分发"| userui
    userui -->|"命令提交"| backend
    backend -->|"读写寄存器"| axil_api
    axil_api -->|"SPI transaction"| gpdma
    gpdma -->|"DMA TX/RX"| spi_hosts
    spi_hosts -->|"AXI-Lite over SPI"| spi_wires
    spi_wires --> protocol
    protocol --> spi_bridge
    spi_bridge --> smartconnect
    smartconnect --> csr

    boot --> lvgl
    norflash -->|"Release XIP / signed Appli"| boot
    lvgl -->|"partial render buffers"| ltdc_dma2d
    ltdc_dma2d -->|"scanout framebuffer"| hyperram
    hyperram -->|"LTDC RGB stream"| lcd
    ui_data -->|"widgets refresh"| userui
    backend -->|"状态 / 波形 / 测量结果"| ui_data
    lcd -->|"可视反馈"| operator

    csr -->|"control/status"| dac8562_ctrl
    csr -->|"AWG cfg / FTW / phase"| awg_core
    csr -->|"frontend cfg"| adc_frontend_ctrl
    csr -->|"trigger / read address"| scope_core
    csr -->|"window cfg / result read"| iq_core
    csr -->|"start / read spectrum"| fft_core
    csr -->|"stats read"| adc_stats

    dac8562_ctrl ==>|"SPI DAC update"| dac8562
    dac8562 ==>|"AGC / 控制电压"| analog_frontend
    awg_core ==>|"8-bit DAC samples"| ad9708
    ad9708 ==>|"CH1 / CH2 waveform"| awg_out

    osc_in ==>|"输入信号"| analog_frontend
    lcr_port ==>|"测试激励 / 响应"| analog_frontend
    analog_frontend ==>|"调理后模拟信号"| ad9288
    ad9288 ==>|"ADC A/B samples"| adc_frontend_ctrl
    adc_frontend_ctrl ==>|"sample stream"| scope_core
    adc_frontend_ctrl ==>|"sample stream"| iq_core
    adc_frontend_ctrl ==>|"sample stream"| fft_core
    adc_frontend_ctrl ==>|"sample stream"| adc_stats

    scope_core -->|"block read samples"| csr
    iq_core -->|"I/Q / Mag / Phase"| csr
    fft_core -->|"spectrum / peak"| csr
    adc_stats -->|"min/max/clip/sum"| csr

    scope_core -->|"OSC waveform data"| backend
    fft_core -->|"auto / spectrum data"| backend
    iq_core -->|"LCR measurement data"| backend
    awg_core -->|"AWG status"| backend

    classDef control fill:#eef5ff,stroke:#2f6db3,color:#111827,stroke-width:1px;
    classDef data fill:#eefbf3,stroke:#23834b,color:#111827,stroke-width:1px;
    classDef analogCls fill:#fff4e6,stroke:#c26a00,color:#111827,stroke-width:1px;
    classDef storage fill:#f4f0ff,stroke:#7856c7,color:#111827,stroke-width:1px;

    class operator,touch,lcd,lvgl,userui,backend,axil_api,gpdma,spi_hosts,spi_wires,protocol,spi_bridge,smartconnect,csr control;
    class ui_data,scope_core,iq_core,fft_core,adc_stats,adc_frontend_ctrl data;
    class analog_frontend,ad9708,ad9288,dac8562,awg_out,osc_in,lcr_port,dac8562_ctrl,awg_core analogCls;
    class hyperram,norflash,ltdc_dma2d,boot storage;
```

## 图例

- 实线表示主控制路径或寄存器读写路径。
- 粗线标注表示模拟信号或高速采样数据链路。
- SPI2-5 在本系统中承载 AXI-Lite register access 和采样块读回，不是 MCU 直接接收并行 ADC 总线。
- OSC 采样源来自 FPGA 侧 AD9288/Scope 链路；图中没有使用 STM32N647 内部 ADC 作为示波器采样源。

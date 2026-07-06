/*
******************************************************************************
**
** @file        : STM32N647XX_LRUN.ld
**
** @author      : GPM Application Team
**
** @brief       : Linker script for STM32N647XX Device from STM32N6 series
**                      2048 KBytes RAM
**
**                Set heap size, stack size and stack location according
**                to application requirements.
**
**                Set memory bank area and size if external memory is used
**
**  Target      : STMicroelectronics STM32
**
**  Distribution: The file is distributed as is, without any warranty
**                of any kind.
**
******************************************************************************
** @attention
**
** Copyright (c) 2023 STMicroelectronics.
** All rights reserved.
**
** This software is licensed under terms that can be found in the LICENSE file
** in the root directory of this software component.
** If no LICENSE file comes with this software, it is provided AS-IS.
**
******************************************************************************
*/

/* Entry Point */
ENTRY(Reset_Handler)


/* Memories definition */
MEMORY
{
  RAM    (xrw)    : ORIGIN = 0x34000400,   LENGTH = 2047K
  /* HyperRAM. Physical size on this board is 16 MiB (Alientek BSP detects
   * via JEDEC ID at runtime; cap LENGTH below physical to keep .EXTRAM
   * within addressable range — going past would alias and silently corrupt
   * earlier data). */
  EXTRAM (rw)     : ORIGIN = 0x90000000,   LENGTH = 16M
}
/* Highest address of the user mode stack */
_estack = ORIGIN(RAM) + LENGTH(RAM); /* end of "RAM" Ram type memory */
_sstack = _estack - _Min_Stack_Size;

_Min_Heap_Size = 0x200;      /* required amount of heap  */
_Min_Stack_Size = 0x8000;    /* required amount of stack.
                                LVGL init/theme/label creation can recurse
                                deeply and blow the original 2 KiB stack.
                                32 KiB is still small within the 2 MiB RAM. */

/* Sections */
SECTIONS
{
  /* The startup code into "RAM" Ram type memory */
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector)) /* Startup code */
    . = ALIGN(4);
  } >RAM

  /* The program code and other data into "RAM" Ram type memory */
  .text :
  {
    . = ALIGN(4);
    *(.text)           /* .text sections (code) */
    *(.text*)          /* .text* sections (code) */
    *(.glue_7)         /* glue arm to thumb code */
    *(.glue_7t)        /* glue thumb to arm code */
    *(.eh_frame)
    *(.RamFunc)        /* .RamFunc sections */
    *(.RamFunc*)       /* .RamFunc* sections */

    KEEP (*(.init))
    KEEP (*(.fini))

    . = ALIGN(4);
    _etext = .;        /* define a global symbols at end of code */
  } >RAM

  /* Constant data into "RAM" Ram type memory */
  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)         /* .rodata sections (constants, strings, etc.) */
    *(.rodata*)        /* .rodata* sections (constants, strings, etc.) */
    . = ALIGN(4);
  } >RAM

  /* User_UI module registration table — ui_kernel iterates this at runtime */
  .ui_modules :
  {
    . = ALIGN(4);
    __start_ui_modules = .;
    KEEP(*(ui_modules))
    __stop_ui_modules = .;
    . = ALIGN(4);
  } >RAM

  .ARM.extab   : {
    . = ALIGN(4);
    *(.ARM.extab* .gnu.linkonce.armextab.*)
    . = ALIGN(4);
  } >RAM

  .ARM : {
    . = ALIGN(4);
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
    . = ALIGN(4);
  } >RAM

  .preinit_array     :
  {
    . = ALIGN(4);
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
    . = ALIGN(4);
  } >RAM

  .init_array :
  {
    . = ALIGN(4);
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
    . = ALIGN(4);
  } >RAM

  .fini_array :
  {
    . = ALIGN(4);
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
    . = ALIGN(4);
  } >RAM

  /* Used by the startup to initialize data */
  .gnu.sgstubs ALIGN(32) :
  {
    _sNSCVeneer = .;
    *(.gnu.sgstubs*)   /* Secure Gateway stubs */
    . = ALIGN(32);
    FILL(0x00);
  } >RAM
  _eNSCVeneer = .;

  /* Uninitialized data section into "RAM" Ram type memory */
  _sidata = LOADADDR(.data);

  /* Initialized data sections into "RAM" Ram type memory */
  .data :
  {
    . = ALIGN(4);
    _sdata = .;        /* create a global symbol at data start */
    *(.data)           /* .data sections */
    *(.data*)          /* .data* sections */

    . = ALIGN(4);

  } >RAM

  /* Initialized TLS data section */
  .tdata : ALIGN(4)
  {
    *(.tdata .tdata.* .gnu.linkonce.td.*)
    . = ALIGN(4);
    _edata = .;        /* define a global symbol at data end */
    PROVIDE(__data_end = .);
    PROVIDE(__tdata_end = .);
  } >RAM

  PROVIDE( __tdata_start = ADDR(.tdata) );
  PROVIDE( __tdata_size = __tdata_end - __tdata_start );

  PROVIDE( __data_start = ADDR(.data) );
  PROVIDE( __data_size = __data_end - __data_start );

  PROVIDE( __tdata_source = LOADADDR(.tdata) );
  PROVIDE( __tdata_source_end = LOADADDR(.tdata) + SIZEOF(.tdata) );
  PROVIDE( __tdata_source_size = __tdata_source_end - __tdata_source );

  PROVIDE( __data_source = LOADADDR(.data) );
  PROVIDE( __data_source_end = __tdata_source_end );
  PROVIDE( __data_source_size = __data_source_end - __data_source );


  /* Internal SRAM reserved for DMA buffers. MPU region granularity and the
   * Cortex-M55 D-cache line are both handled at 32-byte boundaries. */
  .noncacheable (NOLOAD) : ALIGN(32)
  {
    . = ALIGN(32);
    __snoncacheable = .;/* create symbol for start of section */
    KEEP(*(.noncacheable))
    KEEP(*(.noncacheable.*))
    . = ALIGN(32);
    __enoncacheable = .;  /* create symbol for end of section */
  } > RAM

  /* Uninitialized TLS data section */
  .tbss (NOLOAD) : ALIGN(4)
  {
    _sbss = .;         /* define a global symbol at bss start */
    __bss_start__ = _sbss;
    *(.tbss .tbss.*)
    . = ALIGN(4);
    PROVIDE( __tbss_end = . );
  } >RAM

  PROVIDE( __tbss_start = ADDR(.tbss) );
  PROVIDE( __tbss_size = __tbss_end - __tbss_start );
  PROVIDE( __tbss_offset = ADDR(.tbss) - ADDR(.tdata) );

  PROVIDE( __tls_base = __tdata_start );
  PROVIDE( __tls_end = __tbss_end );
  PROVIDE( __tls_size = __tls_end - __tls_base );
  PROVIDE( __tls_align = MAX(ALIGNOF(.tdata), ALIGNOF(.tbss)) );
  PROVIDE( __tls_size_align = (__tls_size + __tls_align - 1) & ~(__tls_align - 1) );
  PROVIDE( __arm32_tls_tcb_offset = MAX(8, __tls_align) );
  PROVIDE( __arm64_tls_tcb_offset = MAX(16, __tls_align) );

  .bss (NOLOAD) : ALIGN(4)
  {
    /* This is used by the startup in order to initialize the .bss section */
    *(.bss)
    *(.bss*)
    *(COMMON)

    . = ALIGN(4);
    _ebss = .;         /* define a global symbol at bss end */
    __bss_end__ = _ebss;
      PROVIDE( __bss_end = .);
  } >RAM
  PROVIDE( __non_tls_bss_start = ADDR(.bss) );

  PROVIDE( __bss_start = __tbss_start );
  PROVIDE( __bss_size = __bss_end - __bss_start );


  /* User_heap_stack section, used to check that there is enough "RAM" Ram  type memory left */
  ._user_heap_stack (NOLOAD) :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM

  /* LVGL TLSF heap — fixed 256 KiB carved from internal RAM. Moved here
   * from the tail of .EXTRAM (HyperRAM) because HyperRAM is configured
   * Non-Cacheable for the LTDC framebuffer's sake; that left every LVGL
   * widget/style/dirty-list operation hitting XSPI HyperBus with no
   * D-cache benefit. Internal RAM access via D-cache is 10-25x faster.
   * Size chosen with ~2.5x margin over expected peak (~100 KB for current
   * widget tree); link will fail at build time if RAM is exhausted. */
  ._lvgl_heap (NOLOAD) : ALIGN(8)
  {
    _lvgl_heap_start = .;
    . = . + 256K;
    _lvgl_heap_end = .;
  } >RAM

  /* Lua interpreter heap: fixed 128 KiB carved from internal RAM.
   * LuaEngine feeds this range to a dedicated TLSF pool through
   * lua_newstate(), keeping script allocations isolated from newlib,
   * ThreadX, and LVGL heaps. */
  ._lua_heap (NOLOAD) : ALIGN(8)
  {
    _lua_heap_start = .;
    . = . + 128K;
    _lua_heap_end = .;
  } >RAM

  /* Remove information from the compiler libraries */
  /DISCARD/ :
  {
    libc.a:* ( * )
    libm.a:* ( * )
    libgcc.a:* ( * )
  }

  /* External RAM section */
  .EXTRAM (NOLOAD) :
  {
    . = ALIGN(8);
    _sextram = .;
    *(.EXTRAM)
    . = ALIGN(8);
    _eextram = .;
    /* _lvgl_heap_* moved to ._lvgl_heap section in RAM. EXTRAM tail is
     * unused for now — available for future signal-path data buffers. */
  } >EXTRAM

  .ARM.attributes 0 : { *(.ARM.attributes) }
}

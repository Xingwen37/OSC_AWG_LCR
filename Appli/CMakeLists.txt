cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

message("Build type: " ${CMAKE_BUILD_TYPE})

set(FPGA_SPI_GPDMA_STARTUP_TEST 0 CACHE STRING "Run FPGA SPI/GPDMA startup test")
set(FPGA_SPI_CONNECTIVITY_STARTUP_TEST 0 CACHE STRING "Run retained SPI2/SPI3/SPI4/SPI5 FPGA connectivity startup test")
set(AD_DA_SPI_ENTRY_STARTUP_TEST 0 CACHE STRING "Verify AD/DA register access through SPI2/SPI3/SPI4/SPI5")
set(DAC8562_CLOSED_LOOP_STARTUP_TEST 0 CACHE STRING "Run DAC8562 FPGA register closed-loop startup test")
set(DAC8562_TEST_SPI_BUS 2 CACHE STRING "DAC8562 startup test FPGA SPI bus: 2, 3, 4, or 5")
set(AD9708_FULL_STARTUP_TEST 0 CACHE STRING "Run AD9708 full startup test")
set(AD9708_SCOPE_SWEEP_TEST 0 CACHE STRING "Run AD9708 scope sweep test")
set(AD9708_TEST_SPI_BUS 4 CACHE STRING "AD9708 startup/scope test FPGA SPI bus: 2, 3, 4, or 5")
set(AD9288_SCOPE_STARTUP_TEST 0 CACHE STRING "Run AD9288 scope/capture startup test over ac7100b_ad_da_regs")
set(AD9288_TEST_SPI_BUS 4 CACHE STRING "AD9288 scope startup test FPGA SPI bus: 2, 3, 4, or 5")
set(FS_SDNAND_STARTUP_TEST 0 CACHE STRING "Run SD NAND FatFs startup test")
set(FS_SDNAND_STARTUP_FORMAT_ON_FAIL 0 CACHE STRING "Format SD NAND when startup test sees no filesystem")
set(ESP8266_STARTUP_TEST 0 CACHE STRING "Run ESP8266 AT startup test over USART2")
set(ESP8266_TCP_SERVER_TEST 0 CACHE STRING "Run ESP8266 TCP echo server startup test")
set(ESP8266_TCP_CONTROL_DEMO 0 CACHE STRING "Run ESP8266 SoftAP TCP control demo")
set(ESP8266_LUA_SERVICE 0 CACHE STRING "Run ESP8266 WiFi Lua script service")
set(ESP8266_TCP_TEST_MODE 2 CACHE STRING "ESP8266 TCP test mode: 1=SoftAP, 2=STA")
set(ESP8266_TCP_TEST_STA_SSID "" CACHE STRING "ESP8266 TCP test STA Wi-Fi SSID")
set(ESP8266_TCP_TEST_STA_PASSWORD "" CACHE STRING "ESP8266 TCP test STA Wi-Fi password")
set(ESP8266_UART_BAUDRATE 460800 CACHE STRING "ESP8266 runtime USART2 baudrate after AT handshake")
set(FPGA_SPI_GPDMA_A_SPI_BUS 2 CACHE STRING "FPGA SPI/GPDMA startup test channel A bus: 2, 3, 4, or 5")
set(FPGA_SPI_GPDMA_B_SPI_BUS 3 CACHE STRING "FPGA SPI/GPDMA startup test channel B bus: 2, 3, 4, or 5")

math(EXPR _esp8266_tcp_service_count
     "${ESP8266_TCP_SERVER_TEST} + ${ESP8266_TCP_CONTROL_DEMO} + ${ESP8266_LUA_SERVICE}")
if(_esp8266_tcp_service_count GREATER 1)
    message(FATAL_ERROR "ESP8266_TCP_SERVER_TEST, ESP8266_TCP_CONTROL_DEMO, and ESP8266_LUA_SERVICE are mutually exclusive")
endif()

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Compiler options
# -mcpu=cortex-m55 default-enables MVE.fp + MVE.1 (Helium SIMD).
# Explicitly setting -mfpu=fpv5-d16 SUPPRESSES MVE — only standard FPv5
# scalar FPU survives. Removed so __ARM_FEATURE_MVE is defined and Arm-2D's
# Helium codepaths activate. The default cortex-m55 FPU configuration
# already provides FPv5 + MVE.fp, so we don't lose scalar FP capability.
set(STM32_MCU_FLAGS  "-mcpu=cortex-m55 -mfloat-abi=hard -mcmse " )

#Linker options
# Debug:   Load-and-Run from internal RAM, data in external XSPI1 RAM
# Release: Code in external XSPI2 flash, data in external XSPI1 RAM
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(STM32_LINKER_SCRIPT STM32N647XX_ROMxspi2_RAMxspi1.ld)
else()
    set(STM32_LINKER_SCRIPT STM32N647XX_LRUN_RAMxspi1.ld)
endif()
set(STM32_LINKER_OPTION  )

# Set the project name
set(CMAKE_PROJECT_NAME AWG_OSC_Appli)
project(${CMAKE_PROJECT_NAME})

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Include mx-generated
include("mx-generated.cmake")

# newlib-nano omits floating-point printf formatting unless this symbol is
# explicitly pulled in. OSC labels use %f/%g for axes, toolbars, and keypad.
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
    -u _printf_float
)


# In order to use CMake for cross-compiling
set(CMAKE_CXX_COMPILER_FORCED "true")

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # LVGL examples/porting/* (and LVGL's own internals) default to
    # `#include "lvgl/lvgl.h"`. We put lvgl-release-v9.0/ directly on the
    # include path, so `lvgl.h` resolves bare but `lvgl/lvgl.h` does not.
    # This define flips those headers to the bare-include branch.
    LV_LVGL_H_INCLUDE_SIMPLE
    TX_INCLUDE_USER_DEFINE_FILE
    FPGA_SPI_GPDMA_STARTUP_TEST=${FPGA_SPI_GPDMA_STARTUP_TEST}
    FPGA_SPI_GPDMA_A_SPI_BUS=${FPGA_SPI_GPDMA_A_SPI_BUS}
    FPGA_SPI_GPDMA_B_SPI_BUS=${FPGA_SPI_GPDMA_B_SPI_BUS}
    FPGA_SPI_CONNECTIVITY_STARTUP_TEST=${FPGA_SPI_CONNECTIVITY_STARTUP_TEST}
    AD_DA_SPI_ENTRY_STARTUP_TEST=${AD_DA_SPI_ENTRY_STARTUP_TEST}
    DAC8562_CLOSED_LOOP_STARTUP_TEST=${DAC8562_CLOSED_LOOP_STARTUP_TEST}
    DAC8562_TEST_SPI_BUS=${DAC8562_TEST_SPI_BUS}
    AD9708_FULL_STARTUP_TEST=${AD9708_FULL_STARTUP_TEST}
    AD9708_SCOPE_SWEEP_TEST=${AD9708_SCOPE_SWEEP_TEST}
    AD9708_TEST_SPI_BUS=${AD9708_TEST_SPI_BUS}
    AD9288_SCOPE_STARTUP_TEST=${AD9288_SCOPE_STARTUP_TEST}
    AD9288_TEST_SPI_BUS=${AD9288_TEST_SPI_BUS}
    FS_SDNAND_STARTUP_TEST=${FS_SDNAND_STARTUP_TEST}
    FS_SDNAND_STARTUP_FORMAT_ON_FAIL=${FS_SDNAND_STARTUP_FORMAT_ON_FAIL}
    ESP8266_STARTUP_TEST=${ESP8266_STARTUP_TEST}
    ESP8266_TCP_SERVER_TEST=${ESP8266_TCP_SERVER_TEST}
    ESP8266_TCP_CONTROL_DEMO=${ESP8266_TCP_CONTROL_DEMO}
    ESP8266_LUA_SERVICE=${ESP8266_LUA_SERVICE}
    ESP8266_TCP_TEST_MODE=${ESP8266_TCP_TEST_MODE}
    ESP8266_TCP_TEST_STA_SSID="${ESP8266_TCP_TEST_STA_SSID}"
    ESP8266_TCP_TEST_STA_PASSWORD="${ESP8266_TCP_TEST_STA_PASSWORD}"
    ESP8266_UART_BAUDRATE=${ESP8266_UART_BAUDRATE}
)

if(CMAKE_BUILD_TYPE STREQUAL "FastDebug")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE DEBUG)
endif()

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# BSP — Alientek ATK-CNN647B peripheral drivers under <root>/BSP/<NAME>/.
# Add a folder name to BSP_MODULES to enable its sources and headers. BSP/ itself
# is on the include path, plus each enabled module folder, so user code can use
# either Alientek style — `#include "./RGBLCD/rgblcd.h"` — or the bare-name style
# the BSP sources use internally — `#include "rgblcd.h"`.
#
# The vendor BSP drop has ~40 drivers; many reference HAL modules not enabled
# in this project's .ioc (ADC, DTS, IWDG, FDCAN, SAI, FMC) or external add-on
# packs (DCMIPP/ISP, ext-mem-loader). Enable only what's needed; grow the list
# as features land. CONFIGURE_DEPENDS lets Ninja pick up new files in an
# already-enabled folder without re-running cmake.
set(BSP_MODULES
    SYS
    LED
    KEY
    UART
    HyperRAM
    NORFlash
    RGBLCD
    TOUCH
    EEPROM
    SD_NAND
    ESP8266
)

set(BSP_SOURCES "")
set(BSP_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/../BSP")
foreach(_mod IN LISTS BSP_MODULES)
    set(_dir "${CMAKE_CURRENT_SOURCE_DIR}/../BSP/${_mod}")
    if(NOT IS_DIRECTORY "${_dir}")
        message(FATAL_ERROR "BSP module not found: ${_dir}")
    endif()
    file(GLOB _srcs CONFIGURE_DEPENDS "${_dir}/*.c")
    list(APPEND BSP_SOURCES ${_srcs})
    list(APPEND BSP_INCLUDE_DIRS "${_dir}")
endforeach()

# Per-file exclusions (header still on include path, just not compiled standalone):
#   lcd_ex.c             — `#include`d into lcd.c (Alientek pattern); compiling
#                          it separately would produce duplicate symbols.
#   norflash_by25fq128el.c — driver for a different SPI-NOR chip; the board has
#                          MX25UM25645G, so only norflash_mx25um25645g.c applies.
#   extmem_user_driver.c — needs ST's external-memory-loader add-on pack
#                          (stm32_extmem.h), which isn't vendored here.
list(FILTER BSP_SOURCES EXCLUDE REGEX "/lcd_ex\\.c$")
list(FILTER BSP_SOURCES EXCLUDE REGEX "/norflash_by25fq128el\\.c$")
list(FILTER BSP_SOURCES EXCLUDE REGEX "/extmem_user_driver\\.c$")

# LVGL — full v9.0 release at <root>/lvgl-release-v9.0/, configured via
# <root>/LVGL/lv_conf.h. Two include paths are needed:
#   - LVGL/                : carries our project-specific lv_conf.h, which
#                            LVGL's lv_conf_internal.h finds via __has_include().
#   - lvgl-release-v9.0/   : LVGL's own font files do bare `#include "lvgl.h"`.
#   - ${LVGL_COMPAT_DIR}/  : User_UI sources do `#include "lvgl/lvgl.h"` and
#                            `#include "lvgl/src/lv_conf_internal.h"` — those
#                            paths don't exist under our drop layout, so we
#                            generate forwarder headers under the build dir
#                            that re-include the real headers. User_UI sees
#                            them through this include path.
set(LVGL_ROOT  "${CMAKE_CURRENT_SOURCE_DIR}/../lvgl-release-v9.0")
set(LVGL_CONF  "${CMAKE_CURRENT_SOURCE_DIR}/../LVGL")

# Generate User_UI lvgl-prefix forwarders into ${CMAKE_CURRENT_BINARY_DIR}/lvgl_compat.
# file(WRITE) re-runs every configure, which is fine; the content is constant
# as long as LVGL_ROOT doesn't move.
set(LVGL_COMPAT_DIR "${CMAKE_CURRENT_BINARY_DIR}/lvgl_compat")
file(MAKE_DIRECTORY "${LVGL_COMPAT_DIR}/lvgl/src")
file(WRITE "${LVGL_COMPAT_DIR}/lvgl/lvgl.h"
     "#ifndef LVGL_FWD_H\n#define LVGL_FWD_H\n#include \"${LVGL_ROOT}/lvgl.h\"\n#endif\n")
file(WRITE "${LVGL_COMPAT_DIR}/lvgl/src/lv_conf_internal.h"
     "#ifndef LV_CONF_INTERNAL_FWD_H\n#define LV_CONF_INTERNAL_FWD_H\n#include \"${LVGL_ROOT}/src/lv_conf_internal.h\"\n#endif\n")

file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS "${LVGL_ROOT}/src/*.c")

# Exclude platform drivers and GPU backends we don't use. Their headers are
# guarded by #if LV_USE_*, but their .c files reference OS headers (SDL.h,
# X11/Xlib.h, windows.h, fcntl.h on POSIX, etc.) that don't exist in our
# bare-metal toolchain. Disabling LV_USE_* in lv_conf.h is not enough —
# the compiler still parses includes before evaluating #if guards.
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/libs/thorvg/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/others/vg_lite_tvg/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/sdl/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/x11/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/windows/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/nuttx/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/evdev/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/display/drm/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/display/fb/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/display/tft_espi/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/draw/nxp/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/draw/renesas/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/draw/sdl/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/draw/vg_lite/")

# lv_tlsf.c is gated by `#if LV_USE_STDLIB_MALLOC == LV_STDLIB_BUILTIN`. We
# run in CUSTOM mode (BSP/SYS/lvgl_heap.c provides the LVGL allocator) but
# still reuse LVGL's TLSF as the underlying free-list. Override the gate for
# this one translation unit so the tlsf functions are emitted regardless.
set_source_files_properties(
    "${LVGL_ROOT}/src/stdlib/builtin/lv_tlsf.c"
    PROPERTIES COMPILE_DEFINITIONS "LV_USE_STDLIB_MALLOC=LV_STDLIB_BUILTIN"
)

# Arm-2D — ARM official Helium SIMD acceleration library. Vendored under
# vendor/Arm-2D/ at v1.2.6. Used by LVGL's Helium blend backend
# (lv_blend_helium.h includes lv_blend_arm2d.h, gated by LV_USE_DRAW_ARM2D_SYNC).
# A user-supplied arm_2d_cfg.h is required by arm_2d_features.h; we copied
# Library/Include/template/arm_2d_cfg.h to Library/Include/arm_2d_cfg.h
# so the bare `#include "arm_2d_cfg.h"` resolves on this include path.
set(ARM2D_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../vendor/Arm-2D")
file(GLOB_RECURSE ARM2D_SOURCES CONFIGURE_DEPENDS
     "${ARM2D_ROOT}/Library/Source/*.c")

# Arm-2D's Helium codepaths (e.g. __arm_2d_utils_helium.h, __arm_2d_paving_helium.h)
# rely on implicit conversions between MVE vector types of equal bit-width
# (uint16x8_t ↔ uint32x4_t ↔ int8x16_t etc.). armclang accepts these by default;
# GCC 14 rejects them under strict ACLE rules. -flax-vector-conversions tells
# GCC to allow them, which is the documented escape hatch for vendor code that
# predates GCC's strictness. Apply ONLY to Arm-2D sources to keep the rest of
# the build under strict checking.
set_source_files_properties(${ARM2D_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-flax-vector-conversions")

# CMSIS-DSP — Arm-2D's __arm_2d_math.h unconditionally includes arm_math.h
# from CMSIS-DSP for fixed-point helpers. Vendored under vendor/CMSIS-DSP/
# at v1.17.0. Most CMSIS-DSP symbols Arm-2D touches are __STATIC_FORCEINLINE
# in headers, but Arm-2D's transform path links against arm_sin_q31 /
# arm_cos_q31 / arm_sin_f32 / arm_cos_f32 from FastMathFunctions, which
# need the fixed sin/cos lookup tables in CommonTables.
# arm_dsp_config.h was copied from Testing/ to Include/ to satisfy
# arm_math_types.h.
#
# Excluded from compilation:
#   *_f16 / *F16 — require __fp16 / _Float16 not enabled in our toolchain
#   arm_vexp_*  / arm_vlog_*  — vendor-specific vector exp/log helpers
#                              not needed by Arm-2D and bring in extra
#                              headers we'd otherwise have to vendor.
#   CommonTables.c / FastMathFunctions.c — "all-in-one" #include aggregators
#                              that duplicate symbols already in the per-
#                              function .c files we glob.
# *.c files NOT used by Arm-2D will be stripped by --gc-sections.
set(CMSIS_DSP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../vendor/CMSIS-DSP")
file(GLOB CMSIS_DSP_FAST_MATH CONFIGURE_DEPENDS
     "${CMSIS_DSP_ROOT}/Source/FastMathFunctions/*.c")
file(GLOB CMSIS_DSP_TABLES CONFIGURE_DEPENDS
     "${CMSIS_DSP_ROOT}/Source/CommonTables/*.c")
list(FILTER CMSIS_DSP_FAST_MATH EXCLUDE REGEX "_f16\\.c$|F16\\.c$|arm_vexp_|arm_vlog_|arm_vinverse_|/FastMathFunctions\\.c$")
list(FILTER CMSIS_DSP_TABLES    EXCLUDE REGEX "_f16\\.c$|F16\\.c$|/CommonTables\\.c$")
set(CMSIS_DSP_SOURCES ${CMSIS_DSP_FAST_MATH} ${CMSIS_DSP_TABLES})

# LVGL porting layer — project-owned, lives under Appli/UserLVGLPort/.
# Previously sourced from lvgl-release-v9.0/examples/porting/, but those are
# upstream templates living under a directory excluded from version control
# (.gitignore). Moving the port source into Appli/ lets it be tracked, and
# decouples local edits from the LVGL drop so future LVGL upgrades don't
# silently lose them.
#
# LVGL has no tick template; tick is wired in stm32n6xx_it.c (TIM3 period
# callback → lv_tick_inc(1)) and TIM3 is started in main.c.
set(LVGL_PORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/UserLVGLPort")
file(GLOB LVGL_PORT_SOURCES CONFIGURE_DEPENDS "${LVGL_PORT_DIR}/*.c")

# UserShims — bare-metal replacements for hosted-libc symbols pulled in by
# headers we can't modify. Currently:
#   - pthread.h / pthread.c: shadows newlib's <pthread.h> (which is gated off
#     in nano profile and links to a nonexistent libpthread). User_UI's
#     data/ui_sync.h includes <pthread.h> on the LV_OS_NONE branch.
# Placed FIRST in the include path so this `pthread.h` wins over newlib's.
set(USER_SHIMS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/UserShims")
file(GLOB USER_SHIMS_SOURCES CONFIGURE_DEPENDS "${USER_SHIMS_DIR}/*.c")

# FatFs - copied from the Alientek 39_FatFs package into this repository.
# The project-specific configuration and diskio glue live under Appli/FatFs;
# the reusable FatFs sources stay under vendor/FATFS so CubeMX regeneration
# cannot remove them from its generated Middlewares tree.
set(FATFS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../vendor/FATFS")
set(FATFS_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/FatFs")
set(FILESYSTEM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/FileSystem")
file(GLOB FATFS_CORE_SOURCES CONFIGURE_DEPENDS
     "${FATFS_ROOT}/FatFs/source/*.c")
file(GLOB FATFS_APP_SOURCES CONFIGURE_DEPENDS
     "${FATFS_APP_DIR}/*.c")
file(GLOB FILESYSTEM_SOURCES CONFIGURE_DEPENDS
     "${FILESYSTEM_DIR}/*.c")

# Lua 5.4.8 - official upstream source vendored under vendor/lua-5.4.8.
# Build only the interpreter core plus the small standard-library subset that
# LuaEngine registers manually; do not compile the standalone lua/luac tools or
# linit.c, because the firmware owns the exposed library surface.
set(LUA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../vendor/lua-5.4.8")
set(LUA_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/LuaEngine")
set(LUA_SOURCES
    ${LUA_ROOT}/src/lapi.c
    ${LUA_ROOT}/src/lauxlib.c
    ${LUA_ROOT}/src/lbaselib.c
    ${LUA_ROOT}/src/lcode.c
    ${LUA_ROOT}/src/lcorolib.c
    ${LUA_ROOT}/src/lctype.c
    ${LUA_ROOT}/src/ldebug.c
    ${LUA_ROOT}/src/ldo.c
    ${LUA_ROOT}/src/ldump.c
    ${LUA_ROOT}/src/lfunc.c
    ${LUA_ROOT}/src/lgc.c
    ${LUA_ROOT}/src/llex.c
    ${LUA_ROOT}/src/lmem.c
    ${LUA_ROOT}/src/lobject.c
    ${LUA_ROOT}/src/lopcodes.c
    ${LUA_ROOT}/src/lparser.c
    ${LUA_ROOT}/src/lstate.c
    ${LUA_ROOT}/src/lstring.c
    ${LUA_ROOT}/src/lstrlib.c
    ${LUA_ROOT}/src/ltable.c
    ${LUA_ROOT}/src/ltablib.c
    ${LUA_ROOT}/src/ltm.c
    ${LUA_ROOT}/src/lundump.c
    ${LUA_ROOT}/src/lvm.c
    ${LUA_ROOT}/src/lzio.c
)
file(GLOB LUA_ENGINE_SOURCES CONFIGURE_DEPENDS "${LUA_ENGINE_DIR}/*.c")
set_source_files_properties(${LUA_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-Os")

# ThreadX - middleware is vendored under the project root, while project-specific
# startup/config/app glue lives under Appli/ThreadX and Appli/AZURE_RTOS.
# SysTick is owned by ThreadX; HAL tick is moved to TIM7 in
# Core/Src/stm32n6xx_hal_timebase_tim.c and LVGL keeps using TIM3.
set(THREADX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../vendor/THREADX")
if(NOT IS_DIRECTORY "${THREADX_ROOT}")
    message(FATAL_ERROR "ThreadX middleware not found: ${THREADX_ROOT}")
endif()
set(THREADX_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ThreadX/App")
set(AZURE_RTOS_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/AZURE_RTOS/App")
file(GLOB THREADX_COMMON_SOURCES CONFIGURE_DEPENDS
     "${THREADX_ROOT}/common/src/*.c")
file(GLOB THREADX_PORT_SOURCES CONFIGURE_DEPENDS
     "${THREADX_ROOT}/ports/cortex_m55/gnu/src/*.c"
     "${THREADX_ROOT}/ports/cortex_m55/gnu/src/*.S")
file(GLOB THREADX_APP_SOURCES CONFIGURE_DEPENDS
     "${THREADX_APP_DIR}/*.c"
     "${THREADX_APP_DIR}/*.S"
     "${AZURE_RTOS_APP_DIR}/*.c")
set(THREADX_SOURCES
    ${THREADX_COMMON_SOURCES}
    ${THREADX_PORT_SOURCES}
    ${THREADX_APP_SOURCES}
)

# User_UI — application GUI layer (MVP architecture). Entry points are
# ui_kernel_init() / ui_kernel_tick() in core/ui_kernel.c. Modules self-register
# via UI_MODULE_REGISTER constructor attribute, so __libc_init_array runs them
# before main() reaches ui_kernel_init().
set(USER_UI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../User_UI")
file(GLOB_RECURSE USER_UI_SOURCES CONFIGURE_DEPENDS "${USER_UI_DIR}/*.c")

# Add include paths
# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${USER_SHIMS_DIR}
    ${FILESYSTEM_DIR}
    ${FATFS_APP_DIR}
    ${FATFS_ROOT}/FatFs/source
    ${LUA_ROOT}/src
    ${LUA_ENGINE_DIR}
    ${LVGL_COMPAT_DIR}
    ${BSP_INCLUDE_DIRS}
    ${LVGL_CONF}
    ${LVGL_ROOT}
    ${LVGL_PORT_DIR}
    ${THREADX_APP_DIR}
    ${AZURE_RTOS_APP_DIR}
    ${THREADX_ROOT}/common/inc
    ${THREADX_ROOT}/ports/cortex_m55/gnu/inc
    ${USER_UI_DIR}
    ${ARM2D_ROOT}/Library/Include
    ${CMSIS_DSP_ROOT}/Include
    ${CMSIS_DSP_ROOT}/PrivateInclude
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/ad_da_spi_entry_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/ad9288_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/ad9708.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/ad9708_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/dac8562_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/fpga_axil.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/fpga_fft.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/fpga_spi_connectivity_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/fpga_spi_loopback.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/stm32n6xx_hal_timebase_tim.c
    ${BSP_SOURCES}
    ${LVGL_SOURCES}
    ${LVGL_PORT_SOURCES}
    ${USER_SHIMS_SOURCES}
    ${FATFS_CORE_SOURCES}
    ${FATFS_APP_SOURCES}
    ${FILESYSTEM_SOURCES}
    ${LUA_SOURCES}
    ${LUA_ENGINE_SOURCES}
    ${THREADX_SOURCES}
    ${USER_UI_SOURCES}
    ${ARM2D_SOURCES}
    ${CMSIS_DSP_SOURCES}
)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined libraries
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Validate that STM32CubeMX code is compatible with C standard
if((CMAKE_C_STANDARD EQUAL 90) OR (CMAKE_C_STANDARD EQUAL 99))
    message(ERROR "Generated code requires C11 or higher")
endif()



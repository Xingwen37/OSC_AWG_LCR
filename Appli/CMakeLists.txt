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

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Compiler options
set(STM32_MCU_FLAGS  "-mcpu=cortex-m55 -mfpu=fpv5-d16 -mfloat-abi=hard -mcmse " )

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


# In order to use CMake for cross-compiling
set(CMAKE_CXX_COMPILER_FORCED "true")

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # LVGL examples/porting/* (and LVGL's own internals) default to
    # `#include "lvgl/lvgl.h"`. We put lvgl-release-v9.0/ directly on the
    # include path, so `lvgl.h` resolves bare but `lvgl/lvgl.h` does not.
    # This define flips those headers to the bare-include branch.
    LV_LVGL_H_INCLUDE_SIMPLE
)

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
#   - lvgl-release-v9.0/   : User_UI does bare `#include "lvgl.h"`, and LVGL's
#                            own font files do the same.
set(LVGL_ROOT  "${CMAKE_CURRENT_SOURCE_DIR}/../lvgl-release-v9.0")
set(LVGL_CONF  "${CMAKE_CURRENT_SOURCE_DIR}/../LVGL")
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

# User_UI — application GUI layer (MVP architecture). Entry points are
# ui_app_init() / ui_app_update() in ui_app.c, which call into the
# presenter_all_modules_* fan-out in presenters/presenter_global.c.
set(USER_UI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../User_UI")
file(GLOB_RECURSE USER_UI_SOURCES CONFIGURE_DEPENDS "${USER_UI_DIR}/*.c")

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${BSP_INCLUDE_DIRS}
    ${LVGL_CONF}
    ${LVGL_ROOT}
    ${LVGL_PORT_DIR}
    ${USER_UI_DIR}
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${BSP_SOURCES}
    ${LVGL_SOURCES}
    ${LVGL_PORT_SOURCES}
    ${USER_UI_SOURCES}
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










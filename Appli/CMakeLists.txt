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
    # Add user defined symbols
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

# LVGL — trimmed v9.0 release at <root>/LVGL/lvgl/, configured via
# <root>/LVGL/lv_conf.h. Two include paths are needed:
#   - LVGL/               : User_UI uses `#include "lvgl/lvgl.h"` and LVGL's
#                           lv_conf_internal.h finds lv_conf.h via __has_include().
#   - LVGL/lvgl/          : LVGL's own font files do bare `#include "lvgl.h"`.
#
# Glob recursively under src/. Per-feature .c files are guarded internally with
# `#if LV_USE_*` so disabled subsystems compile to empty translation units —
# safe even though we trimmed unused subdirs from src/drivers, src/draw,
# src/libs, src/others. CONFIGURE_DEPENDS lets Ninja pick up new .c files
# (e.g. user-added fonts) without re-running cmake manually.
set(LVGL_ROOT  "${CMAKE_CURRENT_SOURCE_DIR}/../LVGL/lvgl")
set(LVGL_CONF  "${CMAKE_CURRENT_SOURCE_DIR}/../LVGL")
file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS "${LVGL_ROOT}/src/*.c")

# LVGL porting layer — adapts LVGL to this board's LTDC + HyperRAM framebuffer.
# Held separate from BSP so BSP stays GUI-framework-agnostic, and from User_UI
# so application code doesn't depend on LVGL internals beyond lvgl/lvgl.h.
set(LVGL_PORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../LVGL/lvgl_port")
file(GLOB LVGL_PORT_SOURCES CONFIGURE_DEPENDS "${LVGL_PORT_DIR}/*.c")

# User_UI — application GUI layer (MVP architecture).
# Modules register themselves via UI_MODULE_REGISTER into the "ui_modules"
# linker section; ui_kernel iterates that section at runtime.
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










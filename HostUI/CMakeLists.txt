# HostUI — Windows host-side remote control & display software for the
# AWG_OSC instrument.
#
# Runs the SAME User_UI (and LVGL) as the MCU on a PC. The intent is that
# operating this UI controls the real instrument over the Ai-WB2 WiFi link
# and displays real measurements; the mock backend is the offline fallback
# when no device is connected (remote path is currently stubbed — see
# remote/).
#
# Standalone CMake project — completely independent from the firmware build
# (root CMakeLists.txt / Appli/). PC-only layer:
#   - main_pc.c              entry point + LVGL Windows (GDI) display/mouse
#   - mock/ui_mock_backend.c local fallback backend (replaces
#                            bridge/ui_fpga_backend.c: FPGA/HAL/ThreadX)
#   - remote/                remote-device link + command forwarding (stubs)
#   - control/               local debug injection (TCP server + GUI panel)
#   - compat/                pthread shim (SRWLOCK) + empty-shell fpga_axil.h /
#                            tx_api.h so bridge/ui_fpga_backend.h parses on PC
#
# Toolchain: MinGW-w64 GCC (UI_MODULE_REGISTER relies on
# __attribute__((constructor)); MSVC is not supported).
#
# Build:
#   cmake -S HostUI -B HostUI/build -G Ninja
#   cmake --build HostUI/build -j

cmake_minimum_required(VERSION 3.20)
project(AWG_OSC_HostUI C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(LVGL_ROOT   "${REPO_ROOT}/lvgl-release-v9.0")
set(USER_UI_DIR "${REPO_ROOT}/User_UI")

# ---------------------------------------------------------------------------
# lvgl-prefix forwarder headers (same trick as Appli/CMakeLists.txt):
# User_UI sources do `#include "lvgl/lvgl.h"` and
# `#include "lvgl/src/lv_conf_internal.h"` — those paths don't exist under
# the lvgl-release-v9.0/ drop layout, so generate forwarders in the build dir.
# ---------------------------------------------------------------------------
set(LVGL_COMPAT_DIR "${CMAKE_BINARY_DIR}/lvgl_compat")
file(MAKE_DIRECTORY "${LVGL_COMPAT_DIR}/lvgl/src")
file(WRITE "${LVGL_COMPAT_DIR}/lvgl/lvgl.h"
     "#ifndef LVGL_FWD_H\n#define LVGL_FWD_H\n#include \"${LVGL_ROOT}/lvgl.h\"\n#endif\n")
file(WRITE "${LVGL_COMPAT_DIR}/lvgl/src/lv_conf_internal.h"
     "#ifndef LV_CONF_INTERNAL_FWD_H\n#define LV_CONF_INTERNAL_FWD_H\n#include \"${LVGL_ROOT}/src/lv_conf_internal.h\"\n#endif\n")

# ---------------------------------------------------------------------------
# LVGL sources. Same exclusion list as the firmware, EXCEPT drivers/windows/
# is kept — that's the PC display + mouse driver (LV_USE_WINDOWS in
# Simulator/lv_conf.h).
# ---------------------------------------------------------------------------
file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS "${LVGL_ROOT}/src/*.c")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/libs/thorvg/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/others/vg_lite_tvg/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/sdl/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/x11/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/nuttx/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/evdev/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/display/drm/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/display/fb/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/drivers/display/tft_espi/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/draw/nxp/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/draw/renesas/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/draw/sdl/")
list(FILTER LVGL_SOURCES EXCLUDE REGEX "/draw/vg_lite/")

# ---------------------------------------------------------------------------
# User_UI — the shared GUI layer, compiled unmodified. Only the hardware
# backend (HAL/SPI/FPGA/ThreadX) is excluded; mock/ui_mock_backend.c provides
# its command processing + status globals instead.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE USER_UI_SOURCES CONFIGURE_DEPENDS "${USER_UI_DIR}/*.c")
list(FILTER USER_UI_SOURCES EXCLUDE REGEX "/bridge/ui_fpga_backend\\.c$")

add_executable(${PROJECT_NAME}
    main_pc.c
    mock/ui_mock_backend.c
    compat/pthread_win32.c
    control/lcr_inject.c
    control/control_server.c
    control/control_panel.c
    remote/remote_link.c
    remote/remote_backend.c
    ${LVGL_SOURCES}
    ${USER_UI_SOURCES}
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}          # lv_conf.h (found via __has_include)
    ${CMAKE_CURRENT_SOURCE_DIR}/compat   # pthread.h / fpga_axil.h / tx_api.h shims
    ${CMAKE_CURRENT_SOURCE_DIR}/mock
    ${CMAKE_CURRENT_SOURCE_DIR}/control
    ${CMAKE_CURRENT_SOURCE_DIR}/remote
    ${LVGL_COMPAT_DIR}
    ${LVGL_ROOT}
    ${USER_UI_DIR}
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    # User_UI / LVGL fonts do bare `#include "lvgl.h"`; lvgl-release-v9.0/ is
    # directly on the include path, so flip lvgl-prefix includes to the bare
    # branch (same as firmware).
    LV_LVGL_H_INCLUDE_SIMPLE
)

target_compile_options(${PROJECT_NAME} PRIVATE -Wall)

# gdi32/user32: LVGL Windows driver (window, DIB framebuffer, StretchBlt).
# ws2_32: control_server.c (TCP line-protocol debug port).
target_link_libraries(${PROJECT_NAME} PRIVATE gdi32 user32 ws2_32)

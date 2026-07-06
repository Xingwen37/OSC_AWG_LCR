cmake_minimum_required(VERSION 3.22)
include(ExternalProject)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# In order to use CMake for cross-compiling
set(CMAKE_CXX_COMPILER_FORCED "true")

# Set the project name
set(CMAKE_PROJECT_NAME AWG_OSC)

# Core project settings
project(${CMAKE_PROJECT_NAME})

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

# ----------------------------------------------------------------------------
# Patch mx-generated.cmake at configure time so Debug/Release Appli builds
# land in separate directories.
#
# Why: mx-generated.cmake (CubeMX-managed, "Do not modify") writes
# BINARY_DIR = <root>/Appli/build with no build-type suffix. ExternalProject_Add
# then refuses to reconfigure the Appli sub-project when CMAKE_BUILD_TYPE
# changes — the previous build type's CMakeCache.txt sticks and you end up
# linking with the wrong .ld script. Symptom: "Build Release" produces a
# Debug-style ELF (entry point in 0x34xxxxxx RAM instead of 0x70xxxxxx flash).
#
# Trick: read the generated file, string-replace the path, write the patched
# copy into the build dir, and include that. Survives CubeMX regeneration
# because we never touch the original file.
# ----------------------------------------------------------------------------
file(READ "${CMAKE_SOURCE_DIR}/mx-generated.cmake" _mx_content)
string(REPLACE
    "/Appli/build"
    "/Appli/build/${CMAKE_BUILD_TYPE}"
    _mx_content "${_mx_content}")
string(REPLACE
    "-DCMAKE_BUILD_TYPE=\${CMAKE_BUILD_TYPE}"
    "-DCMAKE_BUILD_TYPE=\${CMAKE_BUILD_TYPE} -DFPGA_SPI_GPDMA_STARTUP_TEST=${FPGA_SPI_GPDMA_STARTUP_TEST} -DFPGA_SPI_GPDMA_A_SPI_BUS=${FPGA_SPI_GPDMA_A_SPI_BUS} -DFPGA_SPI_GPDMA_B_SPI_BUS=${FPGA_SPI_GPDMA_B_SPI_BUS} -DFPGA_SPI_CONNECTIVITY_STARTUP_TEST=${FPGA_SPI_CONNECTIVITY_STARTUP_TEST} -DAD_DA_SPI_ENTRY_STARTUP_TEST=${AD_DA_SPI_ENTRY_STARTUP_TEST} -DDAC8562_CLOSED_LOOP_STARTUP_TEST=${DAC8562_CLOSED_LOOP_STARTUP_TEST} -DDAC8562_TEST_SPI_BUS=${DAC8562_TEST_SPI_BUS} -DAD9708_FULL_STARTUP_TEST=${AD9708_FULL_STARTUP_TEST} -DAD9708_SCOPE_SWEEP_TEST=${AD9708_SCOPE_SWEEP_TEST} -DAD9708_TEST_SPI_BUS=${AD9708_TEST_SPI_BUS} -DAD9288_SCOPE_STARTUP_TEST=${AD9288_SCOPE_STARTUP_TEST} -DAD9288_TEST_SPI_BUS=${AD9288_TEST_SPI_BUS} -DFS_SDNAND_STARTUP_TEST=${FS_SDNAND_STARTUP_TEST} -DFS_SDNAND_STARTUP_FORMAT_ON_FAIL=${FS_SDNAND_STARTUP_FORMAT_ON_FAIL} -DESP8266_STARTUP_TEST=${ESP8266_STARTUP_TEST} -DESP8266_TCP_SERVER_TEST=${ESP8266_TCP_SERVER_TEST} -DESP8266_TCP_CONTROL_DEMO=${ESP8266_TCP_CONTROL_DEMO} -DESP8266_LUA_SERVICE=${ESP8266_LUA_SERVICE} -DESP8266_TCP_TEST_MODE=${ESP8266_TCP_TEST_MODE} -DESP8266_TCP_TEST_STA_SSID=${ESP8266_TCP_TEST_STA_SSID} -DESP8266_TCP_TEST_STA_PASSWORD=${ESP8266_TCP_TEST_STA_PASSWORD} -DESP8266_UART_BAUDRATE=${ESP8266_UART_BAUDRATE}"
    _mx_content "${_mx_content}")
set(_mx_patched "${CMAKE_BINARY_DIR}/mx-generated-patched.cmake")
file(WRITE "${_mx_patched}" "${_mx_content}")

# Include patched external project file
include("${_mx_patched}")


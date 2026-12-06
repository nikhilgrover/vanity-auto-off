cmake_minimum_required(VERSION 3.16)

# Dual-mode CMake:
#  - Pass -DBUILD_HOST_TESTS=ON to compile and run unit tests natively on macOS/Linux
#  - Otherwise builds bare-metal Raspberry Pi Pico firmware via PICO_SDK_PATH
option(BUILD_HOST_TESTS "Build native host C++17 unit tests without Pico SDK" OFF)

if(BUILD_HOST_TESTS)
  project(vanity_auto_off_tests LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)

  add_executable(test_suite tests/test_suite.cpp)
  target_include_directories(test_suite PRIVATE src)
  target_compile_options(test_suite PRIVATE -Wall -Wextra -Werror)
else()
  if(NOT DEFINED ENV{PICO_SDK_PATH} AND NOT DEFINED PICO_SDK_PATH)
    message(FATAL_ERROR "Set PICO_SDK_PATH for Pico firmware builds, or pass -DBUILD_HOST_TESTS=ON for macOS/Linux unit tests.")
  endif()

  include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

  project(vanity_auto_off LANGUAGES C CXX ASM)
  set(CMAKE_C_STANDARD 11)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)

  pico_sdk_init()

  add_executable(vanity_auto_off
    src/main.cpp
  )

  target_include_directories(vanity_auto_off PRIVATE src)
  target_compile_options(vanity_auto_off PRIVATE -Wall -Wextra)

  target_link_libraries(vanity_auto_off
    pico_stdlib
    hardware_i2c
    hardware_uart
    hardware_watchdog
  )

  # Enable USB CDC serial telemetry (disable UART0 stdio so UART1 stays clean for LD2410C)
  pico_enable_stdio_usb(vanity_auto_off 1)
  pico_enable_stdio_uart(vanity_auto_off 0)

  pico_add_extra_outputs(vanity_auto_off)
endif()

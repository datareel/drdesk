# CMake build for the drdesk GUI applications.
#
# Linux:
#   cmake -S . -B build -DDATAREEL_DIR=../datareel
#   cmake --build build -j
#
# Windows (from a Visual Studio developer prompt):
#   cmake -S . -B build -DDATAREEL_DIR=..\datareel -DwxWidgets_ROOT_DIR=E:\3plibs\wxWidgets-3.3.4
#   cmake --build build --config Release
#
# wxWidgets is found with wx-config on Linux (set wxWidgets_CONFIG_EXECUTABLE
# to pick a specific build) and with wxWidgets_ROOT_DIR on Windows.

cmake_minimum_required(VERSION 3.16)

project(drdesk
  VERSION 2.1.0
  DESCRIPTION "DataReel Desktop (DRDesk) GUI application framework"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(DATAREEL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../datareel" CACHE PATH
  "Path to a DataReel 7.0 or later source tree (https://datareel.com/downloads/datareel/)")
option(DRDESK_USE_OPENSSL "Windows: build DataReel with OpenSSL instead of Schannel (Linux always uses OpenSSL)" OFF)
option(DRDESK_SHARED_DATAREEL
  "Build DataReel as a shared library (.so/.dll) that can be patched on its own. Required by sbrowser." OFF)
option(DRDESK_BUILD_SBROWSER
  "Build the DataReel Secure Browser (needs the wxWidgets webview library and DRDESK_SHARED_DATAREEL)" ON)
option(DRDESK_STATIC_RUNTIME
  "MSVC: link the static C runtime (/MT). Must match how wxWidgets was built." OFF)

if(MSVC AND DRDESK_STATIC_RUNTIME)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# 12/04/2026: smaller, faster programs from GCC and Clang. Link time
# optimization across each program and library, and the linker drops
# functions and data nothing uses and shared libraries nothing calls.
# DataReel built here gets the same options. Measured on Ubuntu 24.04
# (GCC 13): the programs and libraries are 12 to 38 percent smaller
# (sbrowser-app 1.72 to 1.39 MB, libdatareel.so 2.13 to 1.88 MB),
# which is less to read from disk and map into memory at start-up.
# MSVC builds are not changed (its Release linker already removes
# unused code with /OPT:REF).
option(DRDESK_OPTIMIZE
  "GCC and Clang: link time optimization and removal of unused code in release builds" ON)
if(DRDESK_OPTIMIZE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  include(CheckIPOSupported)
  check_ipo_supported(RESULT _drdesk_ipo OUTPUT _drdesk_ipo_msg LANGUAGES CXX)
  if(_drdesk_ipo)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO ON)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL ON)
  else()
    message(STATUS "drdesk: link time optimization not available: ${_drdesk_ipo_msg}")
  endif()
  add_compile_options($<$<NOT:$<CONFIG:Debug>>:-ffunction-sections>
    $<$<NOT:$<CONFIG:Debug>>:-fdata-sections>)
  if(NOT APPLE)
    add_link_options($<$<NOT:$<CONFIG:Debug>>:LINKER:--gc-sections>
      $<$<NOT:$<CONFIG:Debug>>:LINKER:--as-needed>)
  endif()
endif()

# wxWidgets 3.2 is the oldest supported release, 3.3.4 is the primary target.
find_package(wxWidgets 3.2 REQUIRED COMPONENTS html net core base)
include(${wxWidgets_USE_FILE})

include(cmake/datareel.cmake)

# Framework library shared by the applications
add_subdirectory(drdeskfw)

# Builds one GUI application from its source file(s) and links drdeskfw.
#   drdesk_add_app(<name> SOURCES <files...>)
function(drdesk_add_app name)
  cmake_parse_arguments(ARG "" "" "SOURCES" ${ARGN})
  set(srcs ${ARG_SOURCES})
  if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/drapp.rc")
    list(APPEND srcs drapp.rc)
  endif()
  add_executable(${name} WIN32 ${srcs})
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(${name} PRIVATE drdeskfw)
  if(MSVC)
    # wx/msw/wx.rc already embeds the common controls manifest
    target_link_options(${name} PRIVATE /MANIFEST:NO)
  endif()
  # Each application gets its own folder: <prefix>/<name>/<name>
  install(TARGETS ${name} RUNTIME DESTINATION ${name})
  if(WIN32 AND DRDESK_SHARED_DATAREEL)
    # Windows finds a DLL next to the program
    add_custom_command(TARGET ${name} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:datareel> $<TARGET_FILE_DIR:${name}>)
  endif()
endfunction()

add_subdirectory(drskel)
add_subdirectory(drsplit)
add_subdirectory(echoserv)
add_subdirectory(httpspy)
add_subdirectory(mdigrid)

# Template for new applications, built so it keeps compiling
add_subdirectory(templates/newapp)

# DataReel Secure Browser (wxWebView): see sbrowser/README.md
if(DRDESK_BUILD_SBROWSER)
  add_subdirectory(sbrowser)
endif()

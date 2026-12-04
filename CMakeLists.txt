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
  VERSION 2.0.0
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

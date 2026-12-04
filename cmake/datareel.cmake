# Builds the DataReel library through its own CMakeLists.txt (DataReel 7.0
# or later) with the wxWidgets display options the GUI applications need,
# and adds the drdesk_datareel interface target the applications link. The
# DataReel configuration macros are PUBLIC on DataReel::datareel because the
# DataReel headers change layout based on them, so every application is
# compiled with the same set.

if(NOT EXISTS "${DATAREEL_DIR}/include/gxdlcode.h")
  message(FATAL_ERROR
    "DataReel not found in DATAREEL_DIR=${DATAREEL_DIR}. Download "
    "https://datareel.com/downloads/datareel/ and pass -DDATAREEL_DIR=<path>.")
endif()
file(STRINGS "${DATAREEL_DIR}/version.txt" DATAREEL_VERSION LIMIT_COUNT 1)
if(NOT EXISTS "${DATAREEL_DIR}/CMakeLists.txt" OR
   DATAREEL_VERSION VERSION_LESS 7.0)
  message(FATAL_ERROR
    "DATAREEL_DIR=${DATAREEL_DIR} is DataReel ${DATAREEL_VERSION}. "
    "DataReel 7.0 or later is required: the servers use the DataReel 7 "
    "gxSocket and C++ standard library threads.")
endif()
message(STATUS "DataReel ${DATAREEL_VERSION}: ${DATAREEL_DIR}")

# DataReel build options used by the GUI applications
set(DATAREEL_GUI WX CACHE STRING "" FORCE)
set(DATAREEL_NATIVE_TYPES OFF CACHE BOOL "" FORCE)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(DATAREEL_64BIT_DATABASE ON CACHE BOOL "" FORCE)
else()
  set(DATAREEL_64BIT_DATABASE OFF CACHE BOOL "" FORCE)
endif()
# DataReel 7 always builds with TLS: OpenSSL on Linux, and Schannel
# (DataReel's Windows default) or OpenSSL with DRDESK_USE_OPENSSL on Windows.
if(DRDESK_USE_OPENSSL OR NOT WIN32)
  set(DATAREEL_SSL OPENSSL CACHE STRING "" FORCE)
else()
  set(DATAREEL_SSL SCHANNEL CACHE STRING "" FORCE)
endif()

# DRDESK_SHARED_DATAREEL builds DataReel as a shared library
# (libdatareel.so.7, datareel.dll) so it can be patched without
# rebuilding the programs; the secure browser (sbrowser) needs it.
# With a static wxWidgets (the usual Windows build) a DataReel DLL built
# with wxWidgets message boxes would hold a second copy of wxWidgets, so
# the shared Windows build shows DataReel's messages on the console.
if(DRDESK_SHARED_DATAREEL)
  set(_drdesk_saved_shared ${BUILD_SHARED_LIBS})
  set(BUILD_SHARED_LIBS ON)
  if(WIN32)
    set(DATAREEL_GUI CONSOLE CACHE STRING "" FORCE)
  endif()
endif()

add_subdirectory(${DATAREEL_DIR} datareel)

if(DRDESK_SHARED_DATAREEL)
  set(BUILD_SHARED_LIBS ${_drdesk_saved_shared})
endif()

# Application level definitions that DataReel's own CMake does not set
add_library(drdesk_datareel INTERFACE)
target_link_libraries(drdesk_datareel INTERFACE DataReel::datareel)
target_compile_definitions(drdesk_datareel INTERFACE
  __USE_CLIPBOARD_FUNCTIONS__ __USE_ONLINE_HELP__ __USE_MSW_PRINTING__
  $<IF:$<CONFIG:Debug>,__APP_DEBUG_VERSION__,>)

if(WIN32)
  target_compile_definitions(drdesk_datareel INTERFACE __GUI_THREAD_SAFE__)
else()
  target_compile_definitions(drdesk_datareel INTERFACE
    __USE_CRC32_TABLE_FUNCTIONS__ __USE_EDS_TEST_FUNCTIONS__)
endif()

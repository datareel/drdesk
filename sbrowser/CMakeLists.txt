# DataReel Secure Browser (sbrowser): a locked-down browser for banking,
# credit card and brokerage sites. See README.md and docs/security.md.
#
# Built as:
#   sbrowser            the guard (users start this): checks the SHA-256 of
#                       every file below, cleans the environment, starts
#                       sbrowser-app. Links only the C/C++ runtime.
#   sbrowser-app        launcher and site windows (drdeskfw and the UI are
#                       linked statically)
#   libsbpolicy.so      the security policy (sbpolicy.dll on Windows), shared
#                       so it can be patched without a rebuild
#   libdatareel.so.7    DataReel 7, shared (datareel.dll), DRDESK_SHARED_DATAREEL
#   sbrowser.manifest   SHA-256 of the files above, written after each build
#                       and again by install
#
# The web engine (WebKitGTK, WebView2), OpenSSL or Schannel, and on Linux
# wxWidgets are the operating system's shared libraries and are updated
# with it.

if(NOT DRDESK_SHARED_DATAREEL)
  message(STATUS "sbrowser: skipped. It needs DataReel as a shared library: "
    "configure with -DDRDESK_SHARED_DATAREEL=ON")
  return()
endif()

find_package(wxWidgets 3.2 COMPONENTS webview html net core base QUIET)
if(NOT wxWidgets_FOUND)
  message(STATUS "sbrowser: skipped. The wxWidgets webview library was not found "
    "(Linux: libwxgtk-webview3.2-dev or a wxWidgets build with wxUSE_WEBVIEW and WebKitGTK; "
    "Windows: wxWidgets built with wxUSE_WEBVIEW_EDGE)")
  return()
endif()

set(SB_BIN ${CMAKE_BINARY_DIR}/sbrowser/bin)
set(SB_INSTALL_DIR "sbrowser" CACHE STRING
  "Install folder for sbrowser under CMAKE_INSTALL_PREFIX (all files in one folder)")

# Every sbrowser file goes in one folder: the guard checks that folder,
# and the programs load libraries only from it.
set_target_properties(datareel PROPERTIES
  LIBRARY_OUTPUT_DIRECTORY ${SB_BIN}
  RUNTIME_OUTPUT_DIRECTORY ${SB_BIN}
  BUILD_WITH_INSTALL_RPATH ON
  INSTALL_RPATH "\$ORIGIN")
if(MSVC)
  foreach(cfg Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER ${cfg} CFG)
    set_target_properties(datareel PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY_${CFG} ${SB_BIN}
      LIBRARY_OUTPUT_DIRECTORY_${CFG} ${SB_BIN})
  endforeach()
endif()

function(sb_output target)
  set_target_properties(${target} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${SB_BIN}
    LIBRARY_OUTPUT_DIRECTORY ${SB_BIN}
    BUILD_WITH_INSTALL_RPATH ON
    INSTALL_RPATH "\$ORIGIN")
  if(MSVC)
    foreach(cfg Debug Release RelWithDebInfo MinSizeRel)
      string(TOUPPER ${cfg} CFG)
      set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${CFG} ${SB_BIN}
        LIBRARY_OUTPUT_DIRECTORY_${CFG} ${SB_BIN})
    endforeach()
  endif()
  if(UNIX AND NOT APPLE)
    # DT_RPATH, not DT_RUNPATH: LD_LIBRARY_PATH cannot override it, and
    # it applies to the libraries' own dependencies too. Full RELRO and
    # no executable stack.
    target_link_options(${target} PRIVATE -Wl,--disable-new-dtags
      -Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack)
  endif()
endfunction()

function(sb_hardening target)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE -Wall -Wextra
      -fstack-protector-strong -fstack-clash-protection
      $<$<NOT:$<CONFIG:Debug>>:-D_FORTIFY_SOURCE=2>)
  elseif(MSVC)
    # C4251: std members of exported classes; every part is built with the
    # same compiler and runtime
    target_compile_options(${target} PRIVATE /W3 /guard:cf /sdl /wd4251)
    target_link_options(${target} PRIVATE /guard:cf /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA)
  endif()
endfunction()

# ---------------------------------------------------------------------
# sbpolicy: the security policy, shared
# ---------------------------------------------------------------------
add_library(sbpolicy SHARED policy/sbpolicy.cpp)
target_include_directories(sbpolicy PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/policy
  ${CMAKE_CURRENT_SOURCE_DIR}/guard)
target_compile_definitions(sbpolicy PUBLIC SBPOLICY_SHARED PRIVATE SBPOLICY_EXPORTS)
target_link_libraries(sbpolicy PUBLIC DataReel::datareel)
set_target_properties(sbpolicy PROPERTIES
  CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
sb_output(sbpolicy)
sb_hardening(sbpolicy)

# ---------------------------------------------------------------------
# sbrowser-app: launcher and site windows
# ---------------------------------------------------------------------
set(SB_APP_SOURCES
  drapp.cpp launcher.cpp sitedlg.cpp sitewin.cpp engine.cpp
  components.cpp sbtools.cpp smartcard.cpp fidokey.cpp backup.cpp)
if(WIN32)
  list(APPEND SB_APP_SOURCES drapp.rc)
endif()
add_executable(sbrowser-app WIN32 ${SB_APP_SOURCES})
target_compile_definitions(sbrowser-app PRIVATE SB_DATAREEL_VERSION="${DATAREEL_VERSION}")
target_include_directories(sbrowser-app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(sbrowser-app PRIVATE drdeskfw sbpolicy ${wxWidgets_LIBRARIES})
sb_output(sbrowser-app)
sb_hardening(sbrowser-app)

if(UNIX)
  # components.cpp reads the OpenSSL version DataReel runs with
  find_package(OpenSSL REQUIRED)
  target_link_libraries(sbrowser-app PRIVATE OpenSSL::Crypto)
endif()

if(UNIX AND NOT APPLE)
  # Native WebKitGTK calls: certificate pins on the engine's own
  # connection, download refusal, permission requests, cookie deletion.
  # Must be the WebKitGTK that wxWidgets' webview library uses.
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(SB_WEBKIT QUIET webkit2gtk-4.1)
    if(NOT SB_WEBKIT_FOUND)
      pkg_check_modules(SB_WEBKIT QUIET webkit2gtk-4.0)
    endif()
    # 12/04/2026: the launcher's screen lock watch (launcher.cpp) uses
    # GIO with or without WebKitGTK; without WebKitGTK nothing else
    # brought its headers, and the build stopped at gio/gio.h
    pkg_check_modules(SB_GIO QUIET gio-2.0)
    if(SB_GIO_FOUND)
      target_include_directories(sbrowser-app PRIVATE ${SB_GIO_INCLUDE_DIRS})
      target_link_libraries(sbrowser-app PRIVATE ${SB_GIO_LIBRARIES})
    endif()
  endif()
  if(SB_WEBKIT_FOUND)
    target_compile_definitions(sbrowser-app PRIVATE SB_HAVE_WEBKITGTK)
    target_include_directories(sbrowser-app PRIVATE ${SB_WEBKIT_INCLUDE_DIRS})
    target_link_libraries(sbrowser-app PRIVATE ${SB_WEBKIT_LIBRARIES})
    message(STATUS "sbrowser: WebKitGTK ${SB_WEBKIT_VERSION} native hardening on")
    # Smart card and YubiKey (PIV) certificate sign-in
    pkg_check_modules(SB_P11KIT QUIET p11-kit-1)
    if(SB_P11KIT_FOUND)
      target_compile_definitions(sbrowser-app PRIVATE SB_HAVE_P11KIT)
      target_include_directories(sbrowser-app PRIVATE ${SB_P11KIT_INCLUDE_DIRS})
      target_link_libraries(sbrowser-app PRIVATE ${SB_P11KIT_LIBRARIES})
      message(STATUS "sbrowser: p11-kit ${SB_P11KIT_VERSION}: smart card sign-in on")
    else()
      message(WARNING "sbrowser: p11-kit development files not found: no smart card "
        "certificate sign-in (install p11-kit-devel or libp11-kit-dev).")
    endif()
    # Security keys and passkeys (WebAuthn bridge): libfido2 for the
    # key, libpsl for the public suffix list
    pkg_check_modules(SB_FIDO2 QUIET libfido2)
    pkg_check_modules(SB_PSL QUIET libpsl)
    option(SBROWSER_SOFT_FIDO "Test build only: a software security key in memory" OFF)
    if(SB_PSL_FOUND AND (SB_FIDO2_FOUND OR SBROWSER_SOFT_FIDO))
      target_compile_definitions(sbrowser-app PRIVATE SB_HAVE_LIBPSL)
      target_include_directories(sbrowser-app PRIVATE ${SB_PSL_INCLUDE_DIRS})
      target_link_libraries(sbrowser-app PRIVATE ${SB_PSL_LIBRARIES})
      if(SBROWSER_SOFT_FIDO)
        target_compile_definitions(sbrowser-app PRIVATE SB_SOFT_FIDO)
        message(WARNING "sbrowser: TEST BUILD with a software security key. Never ship it.")
      else()
        target_compile_definitions(sbrowser-app PRIVATE SB_HAVE_FIDO2)
        target_include_directories(sbrowser-app PRIVATE ${SB_FIDO2_INCLUDE_DIRS})
        target_link_libraries(sbrowser-app PRIVATE ${SB_FIDO2_LIBRARIES})
        message(STATUS "sbrowser: libfido2 ${SB_FIDO2_VERSION}: security key sign-in on")
        if(SB_FIDO2_VERSION VERSION_LESS 1.14)
          # No fido_assert_authdata_raw_ptr(): fidokey.cpp unwraps the CBOR
          target_compile_definitions(sbrowser-app PRIVATE SB_FIDO2_NO_ASSERT_RAW)
        endif()
      endif()
    else()
      message(WARNING "sbrowser: libfido2 or libpsl development files not found: no "
        "security key (FIDO2) sign-in (install libfido2-devel and libpsl-devel, or "
        "libfido2-dev and libpsl-dev).")
    endif()
  else()
    message(WARNING "sbrowser: WebKitGTK development files not found. The browser "
      "builds, but without engine certificate pinning, download refusal and "
      "permission denial (install libwebkit2gtk-4.1-dev or webkit2gtk4.1-devel).")
  endif()
endif()

if(WIN32)
  # WebView2 native settings (dev tools, autofill, downloads, permissions,
  # certificate errors). WebView2.h comes from the Microsoft.Web.WebView2
  # NuGet package, which the wxWidgets Edge backend also uses.
  set(SB_WEBVIEW2_INCLUDE "" CACHE PATH
    "Folder with WebView2.h (Microsoft.Web.WebView2 NuGet package build/native/include)")
  if(SB_WEBVIEW2_INCLUDE AND EXISTS "${SB_WEBVIEW2_INCLUDE}/WebView2.h")
    target_include_directories(sbrowser-app PRIVATE ${SB_WEBVIEW2_INCLUDE})
    target_compile_definitions(sbrowser-app PRIVATE SB_HAVE_WEBVIEW2_H)
    # wxWidgets' Edge backend loads WebView2Loader.dll from the program
    # folder (wxUSE_WEBVIEW_EDGE_STATIC=0, the default)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
      set(_wv2arch x64)
    else()
      set(_wv2arch x86)
    endif()
    set(SB_WEBVIEW2_LOADER "${SB_WEBVIEW2_INCLUDE}/../${_wv2arch}/WebView2Loader.dll")
    if(EXISTS "${SB_WEBVIEW2_LOADER}")
      file(MAKE_DIRECTORY ${SB_BIN})
      configure_file(${SB_WEBVIEW2_LOADER} ${SB_BIN}/WebView2Loader.dll COPYONLY)
      install(FILES ${SB_WEBVIEW2_LOADER} DESTINATION ${SB_INSTALL_DIR})
      set(SB_EXTRA_MANIFEST ";WebView2Loader.dll")
    else()
      message(WARNING "sbrowser: ${SB_WEBVIEW2_LOADER} not found; copy WebView2Loader.dll "
	"next to sbrowser-app.exe")
    endif()
  else()
    message(WARNING "sbrowser: set SB_WEBVIEW2_INCLUDE to the folder with WebView2.h. "
      "Without it downloads, autofill, dev tools and certificate error clicks are "
      "not locked down in the engine.")
  endif()
  # Implicitly linked DLLs only from the program folder and System32
  # (LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)
  target_link_options(sbrowser-app PRIVATE /DEPENDENTLOADFLAG:0xA00)
  target_link_libraries(sbrowser-app PRIVATE version wtsapi32)
  if(MSVC)
    target_link_options(sbrowser-app PRIVATE /MANIFEST:NO)
  endif()
endif()

# ---------------------------------------------------------------------
# sbrowser: the guard
# ---------------------------------------------------------------------
if(WIN32)
  add_executable(sbrowser WIN32 guard/sbguard.cpp sbguard.rc)
  target_link_options(sbrowser PRIVATE /DEPENDENTLOADFLAG:0x800)
else()
  add_executable(sbrowser guard/sbguard.cpp)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_link_options(sbrowser PRIVATE -static-libstdc++ -static-libgcc)
  endif()
endif()
sb_output(sbrowser)
sb_hardening(sbrowser)

# ---------------------------------------------------------------------
# Manifest: written after every build of the browser files
# ---------------------------------------------------------------------
if(WIN32)
  set(SB_MANIFEST_FILES
    "$<TARGET_FILE_NAME:sbrowser-app>;$<TARGET_FILE_NAME:sbpolicy>;$<TARGET_FILE_NAME:datareel>${SB_EXTRA_MANIFEST}")
else()
  set(SB_MANIFEST_FILES
    "$<TARGET_FILE_NAME:sbrowser-app>;$<TARGET_SONAME_FILE_NAME:sbpolicy>;$<TARGET_SONAME_FILE_NAME:datareel>")
endif()
add_custom_target(sbrowser_manifest ALL
  COMMAND ${CMAKE_COMMAND} -DDIR=${SB_BIN} "-DFILES=${SB_MANIFEST_FILES}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/make_manifest.cmake
  DEPENDS sbrowser-app sbpolicy datareel sbrowser
  COMMENT "sbrowser: writing sbrowser.manifest"
  VERBATIM)

# Site and policy samples, and the CVE baseline, next to the programs
foreach(f baseline.cfg policy.cfg.sample)
  configure_file(config/${f} ${SB_BIN}/${f} COPYONLY)
endforeach()
file(GLOB SB_HELP_FILES ${CMAKE_CURRENT_SOURCE_DIR}/docs/help/*)
file(MAKE_DIRECTORY ${SB_BIN}/help)
foreach(f ${SB_HELP_FILES})
  get_filename_component(n ${f} NAME)
  configure_file(${f} ${SB_BIN}/help/${n} COPYONLY)
endforeach()
file(GLOB SB_SAMPLE_SITES ${CMAKE_CURRENT_SOURCE_DIR}/config/sites/*.site)
file(MAKE_DIRECTORY ${SB_BIN}/sample-sites)
foreach(f ${SB_SAMPLE_SITES})
  get_filename_component(n ${f} NAME)
  configure_file(${f} ${SB_BIN}/sample-sites/${n} COPYONLY)
endforeach()
# 12/04/2026: default sites, added to each user's sites once (Claude Code)
file(GLOB SB_DEFAULT_SITES ${CMAKE_CURRENT_SOURCE_DIR}/config/default-sites/*.site)
file(MAKE_DIRECTORY ${SB_BIN}/default-sites)
foreach(f ${SB_DEFAULT_SITES})
  get_filename_component(n ${f} NAME)
  configure_file(${f} ${SB_BIN}/default-sites/${n} COPYONLY)
endforeach()

# ---------------------------------------------------------------------
# Tests (no display needed)
# ---------------------------------------------------------------------
add_executable(sbpolicy_test tests/policy_test.cpp)
target_link_libraries(sbpolicy_test PRIVATE sbpolicy)
sb_output(sbpolicy_test)
if(NOT TARGET check)
  add_custom_target(sbrowser_check
    COMMAND sbpolicy_test ${CMAKE_CURRENT_SOURCE_DIR}/tests
    DEPENDS sbpolicy_test
    WORKING_DIRECTORY ${SB_BIN})
endif()

# ---------------------------------------------------------------------
# Install: one folder, manifest written again for the installed files
# ---------------------------------------------------------------------
# Import and static libraries (datareel.lib, sbpolicy.lib) are not
# needed to run and are not in the manifest: install them only with
# --component devel (12/06/2026)
install(TARGETS sbrowser sbrowser-app sbpolicy datareel
  RUNTIME DESTINATION ${SB_INSTALL_DIR}
  LIBRARY DESTINATION ${SB_INSTALL_DIR}
  ARCHIVE DESTINATION ${SB_INSTALL_DIR}/lib COMPONENT devel EXCLUDE_FROM_ALL)
install(FILES config/baseline.cfg config/policy.cfg.sample DESTINATION ${SB_INSTALL_DIR})
install(FILES ${SB_SAMPLE_SITES} DESTINATION ${SB_INSTALL_DIR}/sample-sites)
install(FILES ${SB_DEFAULT_SITES} DESTINATION ${SB_INSTALL_DIR}/default-sites)
install(FILES ${SB_HELP_FILES} DESTINATION ${SB_INSTALL_DIR}/help)
install(CODE "
  set(_dir \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${SB_INSTALL_DIR}\")
  execute_process(COMMAND \"${CMAKE_COMMAND}\" -DDIR=\${_dir}
    \"-DFILES=${SB_MANIFEST_FILES}\"
    -P \"${CMAKE_CURRENT_SOURCE_DIR}/cmake/make_manifest.cmake\"
    RESULT_VARIABLE _rv)
  if(NOT _rv EQUAL 0)
    message(FATAL_ERROR \"sbrowser: could not write sbrowser.manifest\")
  endif()")

# Writes sbrowser.manifest in DIR: the SHA-256 of each file in FILES
# (names in DIR), one "<hash>  <name>" line each. The guard (sbrowser)
# checks these before it starts the browser.
#
#   cmake -DDIR=<folder> -DFILES="a;b;c" -P make_manifest.cmake

if(NOT DIR OR NOT FILES)
  message(FATAL_ERROR "make_manifest.cmake: DIR and FILES are required")
endif()

set(_text "# DataReel Secure Browser manifest: SHA-256 of the program files.\n")
string(APPEND _text "# Written by the build or install. Do not edit: the browser will not start\n")
string(APPEND _text "# if a file listed here was changed.\n")
foreach(_f IN LISTS FILES)
  if(NOT EXISTS "${DIR}/${_f}")
    message(FATAL_ERROR "make_manifest.cmake: ${DIR}/${_f} is missing")
  endif()
  # SHA-256 of the file a library SONAME link points to
  get_filename_component(_real "${DIR}/${_f}" REALPATH)
  file(SHA256 "${_real}" _hash)
  string(APPEND _text "${_hash}  ${_f}\n")
endforeach()
file(WRITE "${DIR}/sbrowser.manifest" "${_text}")
if(UNIX AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.19)
  file(CHMOD "${DIR}/sbrowser.manifest" PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
endif()

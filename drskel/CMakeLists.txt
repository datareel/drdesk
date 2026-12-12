drdesk_add_app(drskel SOURCES drapp.cpp)

# The splash screen logo is loaded from bitmaps/ next to the executable
add_custom_command(TARGET drskel POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/bitmaps $<TARGET_FILE_DIR:drskel>/bitmaps)
install(DIRECTORY bitmaps DESTINATION drskel)

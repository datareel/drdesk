# drdeskfw: the DataReel wxWidgets application framework library shared by
# the GUI applications (program config, application class, main frame,
# text window, thread safe text output) and the MDI, grid, printing, and
# status window classes.

add_library(drdeskfw STATIC
  src/p_config.cpp
  src/winapp.cpp
  src/appicon.cpp
  src/m_frame.cpp
  src/textwin.cpp
  src/posttext.cpp
  src/launch.cpp
  src/gridwin.cpp
  src/printing.cpp
  src/pagesetup.cpp
  src/statframe.cpp
  src/statpanel.cpp
  src/docframe.cpp
  src/mdiframe.cpp)
target_include_directories(drdeskfw PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(drdeskfw PUBLIC drdesk_datareel ${wxWidgets_LIBRARIES})

cmake_minimum_required(VERSION 3.21)
project(tides LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB tides_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM tides_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(tides_core STATIC ${tides_sources})
target_include_directories(tides_core PUBLIC src)
target_link_libraries(tides_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(tides_core PUBLIC -Wall -Wextra)

add_executable(tides src/main.cpp src/resources.qrc)
target_link_libraries(tides PRIVATE tides_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(tides_tests tests/tides_tests.cpp src/resources.qrc)
target_link_libraries(tides_tests PRIVATE tides_core Qt6::Test)
add_test(NAME tides_tests COMMAND tides_tests)
# The sun tests check Berlin's almanac times, so they run on Berlin's clock
# wherever the machine is.
set_tests_properties(tides_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TZ=Europe/Berlin" TIMEOUT 120)

# The rotation's rules and the daemon, with no window.
add_executable(engine_tests tests/engine_tests.cpp)
target_link_libraries(engine_tests PRIVATE tides_core Qt6::Test)
add_test(NAME engine_tests COMMAND engine_tests)
set_tests_properties(engine_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TZ=Europe/Berlin")

# The bar plugin's status reading, in the JavaScript it is written in.
add_test(NAME plugin_model COMMAND node ${CMAKE_SOURCE_DIR}/tests/plugin_model.test.js)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS tides RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/tides.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/tides.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/tides)
# The rotation runs as a user service; $XDG_DATA_HOME/systemd/user is where
# systemd looks for one installed under ~/.local.
configure_file(share/tides.service.in ${CMAKE_BINARY_DIR}/tides.service @ONLY)
install(FILES ${CMAKE_BINARY_DIR}/tides.service DESTINATION ${CMAKE_INSTALL_DATADIR}/systemd/user)

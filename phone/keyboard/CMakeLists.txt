# The on-screen keyboard of Crumpet OS on a phone. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-keyboard LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick WaylandClient Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client xkbcommon)
pkg_get_variable(PROTOCOLS wayland-protocols pkgdatadir)

# What decides, without a screen: the tests use it alone.
add_library(keyboard-board STATIC src/emoji.cpp src/layout.cpp src/typing.cpp src/board.cpp)
target_include_directories(keyboard-board PUBLIC src)
target_link_libraries(keyboard-board PUBLIC Qt6::Core)

add_executable(crumpet-keyboard src/main.cpp src/panel.cpp src/keyboard.cpp)
qt_generate_wayland_protocol_client_sources(crumpet-keyboard
    FILES ${PROTOCOLS}/unstable/input-method/input-method-unstable-v1.xml)
# What is made from the protocol uses wl_keyboard and leaves out where that comes from.
target_compile_options(crumpet-keyboard PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include wayland-client-protocol.h>")
set(KEYBOARD_DATA "${CMAKE_INSTALL_DATADIR}/crumpet-phone/keyboard")
target_compile_definitions(crumpet-keyboard PRIVATE DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-phone/keyboard")
target_link_libraries(crumpet-keyboard PRIVATE keyboard-board Qt6::Quick Qt6::WaylandClient PkgConfig::WAYLAND_CLIENT)

enable_testing()
add_executable(keyboard-test tests/board.cpp)
target_compile_definitions(keyboard-test PRIVATE LAYOUTS="${CMAKE_CURRENT_SOURCE_DIR}/layouts")
target_link_libraries(keyboard-test PRIVATE keyboard-board Qt6::Test)
add_test(NAME keyboard COMMAND keyboard-test)

install(TARGETS crumpet-keyboard RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# Plain files on purpose, not built into the program: whoever wants to change them can.
install(DIRECTORY ui layouts DESTINATION ${KEYBOARD_DATA})
# KWin starts what this names, and does not look in PATH for it: so the whole path goes in.
configure_file(session/io.github.oncrumpet.keyboard.desktop.in io.github.oncrumpet.keyboard.desktop @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/io.github.oncrumpet.keyboard.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

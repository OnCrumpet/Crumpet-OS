# A phone as remote, keyboard and mouse of a TV. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-remote LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Network WebSockets WaylandClient Test)
find_package(PlasmaWaylandProtocols REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)
pkg_check_modules(QRENCODE REQUIRED IMPORTED_TARGET libqrencode)
pkg_check_modules(XKB REQUIRED IMPORTED_TARGET xkbcommon)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)

# What works without a screen: the tests use it alone.
add_library(parts STATIC src/decide.cpp src/seal.cpp src/phones.cpp src/arrivals.cpp src/family.cpp)
target_link_libraries(parts PUBLIC Qt6::Core Qt6::Network PkgConfig::SODIUM)

add_executable(crumpet-remote src/main.cpp src/hands.cpp src/visit.cpp src/server.cpp src/picture.cpp)
qt6_generate_wayland_protocol_client_sources(crumpet-remote PRIVATE_CODE FILES ${PLASMA_WAYLAND_PROTOCOLS_DIR}/fake-input.xml)
target_compile_definitions(crumpet-remote PRIVATE DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-remote")
target_link_libraries(crumpet-remote PRIVATE parts Qt6::Quick Qt6::DBus Qt6::WebSockets Qt6::WaylandClient
    PkgConfig::QRENCODE PkgConfig::XKB PkgConfig::WAYLAND)

enable_testing()
add_executable(parts-test tests/parts.cpp)
target_compile_definitions(parts-test PRIVATE HERE="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(parts-test PRIVATE parts Qt6::Test)
add_test(NAME parts COMMAND parts-test)

# Phones that may come in and others that may not, against the real server but with no screen.
add_executable(talk-test tests/talk.cpp src/visit.cpp src/server.cpp src/hands.h)
target_compile_definitions(talk-test PRIVATE PAGE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/page" WORDS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/words")
target_link_libraries(talk-test PRIVATE parts Qt6::Gui Qt6::WebSockets Qt6::Test)
# What is used after it is gone often looks right all the same, so this one is watched for it.
target_compile_options(talk-test PRIVATE -fsanitize=address)
target_link_options(talk-test PRIVATE -fsanitize=address)
add_test(NAME talk COMMAND talk-test)
set_tests_properties(talk PROPERTIES ENVIRONMENT ASAN_OPTIONS=detect_leaks=0)
set_tests_properties(parts talk PROPERTIES TIMEOUT 60)

install(TARGETS crumpet-remote RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui page words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-remote)
install(FILES session/crumpet-remote.service DESTINATION lib/systemd/user)
install(CODE "file(MAKE_DIRECTORY \$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/lib/systemd/user/graphical-session.target.wants)
file(CREATE_LINK ../crumpet-remote.service \$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/lib/systemd/user/graphical-session.target.wants/crumpet-remote.service SYMBOLIC)")
install(FILES session/io.github.oncrumpet.remote.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES page/icon.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME io.github.oncrumpet.remote.svg)

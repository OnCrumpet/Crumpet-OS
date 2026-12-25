# Phones and computers show films, music, pictures and their screen on the TV. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-cast LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Network WaylandClient Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
pkg_get_variable(PROTOCOLS wayland-protocols pkgdatadir)

# What a home network is, and speaking twelve languages, is the same as for the phone as remote.
set(REMOTE ${CMAKE_CURRENT_SOURCE_DIR}/../remote/src)

# What works without a screen: the tests use it alone.
add_library(parts STATIC src/always.h src/rules.cpp src/xml.cpp src/kids.cpp src/guests.cpp src/stage.cpp src/player.cpp src/cell.cpp src/dlna.cpp src/fcast.cpp src/door.cpp
    ${REMOTE}/decide.cpp)
qt6_generate_wayland_protocol_client_sources(parts PRIVATE_CODE FILES ${PROTOCOLS}/staging/security-context/security-context-v1.xml)
target_include_directories(parts PUBLIC src ${REMOTE})
target_link_libraries(parts PUBLIC Qt6::Gui Qt6::Network Qt6::WaylandClient PkgConfig::WAYLAND)

add_executable(crumpet-cast src/main.cpp)
target_compile_definitions(crumpet-cast PRIVATE DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-cast")
target_link_libraries(crumpet-cast PRIVATE parts Qt6::Quick Qt6::DBus)

enable_testing()
foreach(name rules ways page)
    add_executable(${name}-test tests/${name}.cpp)
    target_compile_definitions(${name}-test PRIVATE HERE="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(${name}-test PRIVATE parts Qt6::Test)
    add_test(NAME ${name} COMMAND ${name}-test)
    set_tests_properties(${name} PROPERTIES TIMEOUT 120 ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endforeach()

target_link_libraries(page-test PRIVATE Qt6::Quick)
set_tests_properties(page PROPERTIES TIMEOUT 300 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

install(TARGETS crumpet-cast RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-cast)
install(FILES session/keys.conf session/sound.conf DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-cast)
install(FILES session/crumpet-cast.service DESTINATION lib/systemd/user)
install(CODE "file(MAKE_DIRECTORY \$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/lib/systemd/user/graphical-session.target.wants)
file(CREATE_LINK ../crumpet-cast.service \$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/lib/systemd/user/graphical-session.target.wants/crumpet-cast.service SYMBOLIC)")
install(FILES session/io.github.oncrumpet.cast.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/io.github.oncrumpet.cast.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

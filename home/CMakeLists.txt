# Crumpet's own home screen for the TV. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-home LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Svg Test)
find_package(KF6Service REQUIRED)
find_package(KF6KIO REQUIRED)
find_package(KF6GlobalAccel REQUIRED)
find_package(KF6PulseAudioQt REQUIRED)
find_package(KF6NetworkManagerQt REQUIRED)
find_package(KF6BluezQt REQUIRED)
find_package(KWayland REQUIRED)
find_package(PolkitQt6-1 REQUIRED)
find_package(KF6Screen REQUIRED)
find_package(LayerShellQt REQUIRED)

# What decides, without a screen or a device: the tests use it alone.
add_library(decide STATIC src/decide.cpp src/cec.cpp)
target_link_libraries(decide PUBLIC Qt6::Core)

add_executable(crumpet-home
    src/main.cpp src/agent.cpp src/apps.cpp src/windows.cpp src/keys.cpp src/pads.cpp src/sound.cpp
    src/network.cpp src/device.cpp src/notices.cpp src/pictures.cpp src/tv.cpp src/bluetooth.cpp src/family.cpp)
target_compile_definitions(crumpet-home PRIVATE UI_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home/ui")
target_link_libraries(crumpet-home PRIVATE decide Qt6::Quick Qt6::DBus Qt6::Svg KF6::Service
    KF6::KIOGui KF6::GlobalAccel KF6::PulseAudioQt KF6::Screen KF6::NetworkManagerQt KF6::BluezQt Plasma::KWaylandClient
    LayerShellQt::Interface PolkitQt6-1::Agent)

enable_testing()
add_executable(decide-test tests/decide.cpp)
target_link_libraries(decide-test PRIVATE decide Qt6::Test)
add_test(NAME decide COMMAND decide-test)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME family COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/family.py)

install(TARGETS crumpet-home RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# Plain files on purpose, not built into the program: whoever wants to change them can.
install(DIRECTORY ui DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home)
install(PROGRAMS session/crumpet-tv-session session/crumpet-home-switch DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS session/start DESTINATION lib/crumpet-home)
# Keeps the children's profiles and their time. A part of the system, out of the apps' reach.
install(PROGRAMS family/family DESTINATION lib/crumpet-os)
install(PROGRAMS family/crumpet-os-family DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES family/crumpet-os-family.socket family/crumpet-os-family.service DESTINATION lib/systemd/system)
install(FILES session/kwinrc session/kdeglobals DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/xdg)
install(FILES session/crumpet-tv.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions)
install(FILES session/crumpet-home.target DESTINATION lib/systemd/user)
install(FILES session/io.github.oncrumpet.home.desktop session/io.github.oncrumpet.home.try.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/home.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME io.github.oncrumpet.home.svg)

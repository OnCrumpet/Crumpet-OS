# Crumpet's own interface for phones: home screen, lock screen and keyboard. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-phone LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)
enable_testing()

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Network Svg Test)
find_package(PkgConfig REQUIRED)
find_package(ICU REQUIRED COMPONENTS i18n uc)
find_package(KF6Config REQUIRED)
find_package(KF6Service REQUIRED)
find_package(KF6KIO REQUIRED)
find_package(KF6GlobalAccel REQUIRED)
find_package(KF6IdleTime REQUIRED)
find_package(KF6PulseAudioQt REQUIRED)
find_package(KF6NetworkManagerQt REQUIRED)
find_package(KF6BluezQt REQUIRED)
find_package(KWayland REQUIRED)
find_package(KF6Screen REQUIRED)
find_package(LayerShellQt REQUIRED)
find_package(PolkitQt6-1 REQUIRED)

# What knows the device is the TV's.
set(shared ${CMAKE_CURRENT_SOURCE_DIR}/../home)
add_executable(crumpet-phone
    src/main.cpp src/swipe.cpp src/touch.h src/cutout.cpp src/battery.cpp src/lights.cpp src/power.cpp src/startcode.cpp
    ${shared}/src/agent.cpp ${shared}/src/apps.cpp ${shared}/src/bluetooth.cpp ${shared}/src/decide.cpp ${shared}/src/device.cpp ${shared}/src/fetch.cpp ${shared}/src/keys.cpp ${shared}/src/news.cpp ${shared}/src/question.cpp ${shared}/src/saves.cpp
    ${shared}/src/network.cpp ${shared}/src/notices.cpp ${shared}/src/pictures.cpp ${shared}/src/pin.cpp
    ${shared}/src/sound.cpp ${shared}/src/turning.cpp ${shared}/src/windows.cpp ${shared}/weather/src/clock.cpp
    ${shared}/setup/src/setup.cpp ${shared}/setup/src/choose.cpp)
set(UI "${CMAKE_INSTALL_DATADIR}/crumpet-home")
target_compile_definitions(crumpet-phone PRIVATE UI_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home" SCREENS_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-phone/screens")
target_link_libraries(crumpet-phone PRIVATE Qt6::Quick Qt6::DBus Qt6::Svg ICU::i18n ICU::uc KF6::ConfigCore KF6::Service KF6::KIOGui
    KF6::GlobalAccel KF6::IdleTime KF6::PulseAudioQt KF6::Screen KF6::ScreenDpms KF6::NetworkManagerQt KF6::BluezQt
    Plasma::KWaylandClient LayerShellQt::Interface PolkitQt6-1::Agent)

# KWin's way for programs that change the screen.
find_package(Qt6 6.8 REQUIRED COMPONENTS WaylandClient)
find_package(PlasmaWaylandProtocols REQUIRED)
qt6_generate_wayland_protocol_client_sources(crumpet-phone PRIVATE_CODE FILES
    ${PLASMA_WAYLAND_PROTOCOLS_DIR}/kde-output-device-v2.xml ${PLASMA_WAYLAND_PROTOCOLS_DIR}/kde-output-management-v2.xml)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
target_link_libraries(crumpet-phone PRIVATE Qt6::WaylandClient PkgConfig::WAYLAND)

add_executable(swipe-test tests/swipe.cpp src/swipe.cpp)
target_link_libraries(swipe-test PRIVATE Qt6::Test)
add_test(NAME swipe COMMAND swipe-test)
add_executable(cutout-test tests/cutout.cpp src/cutout.cpp)
target_compile_definitions(cutout-test PRIVATE SCREENS_DIR="")
target_link_libraries(cutout-test PRIVATE Qt6::Gui Qt6::Svg Qt6::Test)
add_test(NAME cutout COMMAND cutout-test)
set_tests_properties(cutout PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
add_executable(words-test tests/words.cpp)
target_compile_definitions(words-test PRIVATE ROOT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(words-test PRIVATE Qt6::Test)
add_test(NAME words COMMAND words-test)

install(TARGETS crumpet-phone RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# Plain files on purpose, not built into the program: whoever wants to change them can.
install(DIRECTORY ui/ DESTINATION ${UI}/phone)
install(DIRECTORY words DESTINATION ${UI}/phone)
install(DIRECTORY ${shared}/ui ${shared}/words DESTINATION ${UI})
install(PROGRAMS session/crumpet-phone-session session/crumpet-phone-switch DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS session/start session/no-pin session/check-pin DESTINATION lib/crumpet-phone)
install(PROGRAMS session/emergency-in-plasma DESTINATION lib/crumpet-os)
install(FILES session/kwinrc session/kdeglobals DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-phone/xdg)
install(FILES session/crumpet-home/apps.conf DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-phone/xdg/crumpet-home)
install(FILES session/crumpet-phone.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions)
install(FILES session/io.github.oncrumpet.phone.desktop session/io.github.oncrumpet.phone.try.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/crumpet-phone.target DESTINATION lib/systemd/user)
install(FILES ${shared}/session/home.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME io.github.oncrumpet.phone.svg)
# Apps keep their old shape when the screen turns while it is locked. In Plasma's interface too.
install(DIRECTORY ${shared}/turned/ DESTINATION ${CMAKE_INSTALL_DATADIR}/kwin/scripts/crumpet-turned)

add_subdirectory(ear)
add_subdirectory(emergency)
add_subdirectory(keyboard)
add_subdirectory(lock)
add_subdirectory(weather)

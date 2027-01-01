# Crumpet's own home screen for the TV. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-home LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)

# The first setup is on every edition, the home screen only on the TV.
option(TV_HOME "Build the home screen for the TV too" ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Svg Network Test QuickTest)
find_package(ICU REQUIRED COMPONENTS i18n uc)
find_package(KF6Config REQUIRED)
find_package(KF6NetworkManagerQt REQUIRED)
find_package(KF6BluezQt REQUIRED)
find_package(LayerShellQt REQUIRED)

# What decides, without a screen or a device: the tests use it alone.
add_library(decide STATIC src/decide.cpp src/cec.cpp src/mix.cpp src/news.cpp src/pin.cpp src/question.cpp src/fetch.cpp src/saves.cpp src/ask.cpp src/ear.cpp)
target_link_libraries(decide PUBLIC Qt6::Core)
add_library(choose STATIC setup/src/choose.cpp setup/src/things.cpp)
target_link_libraries(choose PUBLIC Qt6::Core PRIVATE ICU::i18n ICU::uc)

add_executable(crumpet-setup setup/src/main.cpp setup/src/looks.cpp setup/src/setup.cpp src/aloud.cpp src/casting.cpp src/network.cpp src/bluetooth.cpp src/pads.cpp src/pictures.cpp)
target_compile_definitions(crumpet-setup PRIVATE SHARE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home")
target_link_libraries(crumpet-setup PRIVATE choose decide Qt6::Quick Qt6::DBus Qt6::Svg KF6::ConfigCore KF6::NetworkManagerQt KF6::BluezQt)

# The screens of an install stick.
add_executable(crumpet-install install/src/main.cpp install/src/engine.cpp setup/src/looks.cpp setup/src/setup.cpp src/aloud.cpp src/pads.cpp src/pictures.cpp)
target_compile_definitions(crumpet-install PRIVATE SHARE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home")
target_link_libraries(crumpet-install PRIVATE choose decide Qt6::Quick Qt6::DBus Qt6::Svg Qt6::Network KF6::ConfigCore)

add_executable(keep setup/src/keep.cpp)
target_link_libraries(keep PRIVATE Qt6::Gui)
add_executable(cover setup/src/cover.cpp)
target_link_libraries(cover PRIVATE Qt6::Gui LayerShellQt::Interface)

enable_testing()
add_executable(decide-test tests/decide.cpp src/aloud.cpp)
target_link_libraries(decide-test PRIVATE decide Qt6::Test)
target_compile_definitions(decide-test PRIVATE HOME_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME decide COMMAND decide-test)
add_executable(games-test tests/games.cpp)
target_link_libraries(games-test PRIVATE decide Qt6::Test)
add_test(NAME games COMMAND games-test)
add_executable(mix-test tests/mix.cpp)
target_compile_definitions(mix-test PRIVATE HOME_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(mix-test PRIVATE decide Qt6::Test)
add_test(NAME mix COMMAND mix-test)
add_executable(news-test tests/news.cpp)
target_compile_definitions(news-test PRIVATE UPDATER="${CMAKE_CURRENT_SOURCE_DIR}/../mkosi.extra/usr/lib/crumpet-os/updater")
target_link_libraries(news-test PRIVATE decide Qt6::Test)
add_test(NAME news COMMAND news-test)
add_executable(pin-test tests/pin.cpp)
target_compile_definitions(pin-test PRIVATE ROOT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(pin-test PRIVATE decide Qt6::Test)
add_test(NAME pin COMMAND pin-test)
add_executable(question-test tests/question.cpp)
target_compile_definitions(question-test PRIVATE SERVICE="${CMAKE_CURRENT_SOURCE_DIR}/../mkosi.extra/usr/lib/systemd/system/crumpet-os-change@.service")
target_link_libraries(question-test PRIVATE decide Qt6::Test)
add_test(NAME question COMMAND question-test)
add_executable(ask-test tests/ask.cpp radio/src/stations.cpp)
target_compile_definitions(ask-test PRIVATE HOME_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(ask-test PRIVATE decide Qt6::Network Qt6::Test)
add_test(NAME ask COMMAND ask-test)
add_executable(setup-test setup/src/test.cpp)
target_compile_definitions(setup-test PRIVATE HOME_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(setup-test PRIVATE choose Qt6::Gui Qt6::Test)
add_test(NAME setup COMMAND setup-test)
add_executable(buttons-test setup/tests/main.cpp src/pictures.cpp)
target_compile_definitions(buttons-test PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/setup/tests")
target_link_libraries(buttons-test PRIVATE Qt6::Quick Qt6::Svg Qt6::QuickTest)
add_test(NAME buttons COMMAND buttons-test)
set_tests_properties(buttons PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

install(TARGETS crumpet-setup RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS keep cover crumpet-install RUNTIME DESTINATION lib/crumpet-setup)
# Plain files on purpose, not built into the program: whoever wants to change them can.
install(DIRECTORY ui DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home)
install(FILES setup/Setup.qml setup/SoundPage.qml setup/Practice.qml setup/FirstRemote.qml setup/Offer.qml DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/setup)
install(DIRECTORY chinese DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home PATTERN "*.py" EXCLUDE)
install(FILES install/Install.qml install/DiskBar.qml DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/install)
install(DIRECTORY install/words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/install)
install(DIRECTORY setup/words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/setup)
install(PROGRAMS setup/start DESTINATION lib/crumpet-setup)
install(FILES setup/kwinrc DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-setup/xdg)

add_subdirectory(backup)

if(NOT TV_HOME)
    return()
endif()

find_package(KF6Service REQUIRED)
find_package(KF6KIO REQUIRED)
find_package(KF6GlobalAccel REQUIRED)
find_package(KF6PulseAudioQt REQUIRED)
find_package(KWayland REQUIRED)
find_package(PolkitQt6-1 REQUIRED)
find_package(KF6Screen REQUIRED)
find_package(PkgConfig REQUIRED)
# The small sounds are handed to the sound server by its own library, which PulseAudioQt uses too.
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse libpulse-mainloop-glib)
# Reads the music of the home screen and the sounds of its buttons.
pkg_check_modules(OPUS REQUIRED IMPORTED_TARGET opusfile)

add_executable(crumpet-home
    src/main.cpp src/agent.cpp src/aloud.cpp src/casting.cpp src/door.cpp src/apps.cpp src/windows.cpp src/keys.cpp src/pads.cpp src/pointer.cpp src/sound.cpp
    src/network.cpp src/device.cpp src/notices.cpp src/pictures.cpp src/tv.cpp src/bluetooth.cpp src/family.cpp
    src/playing.cpp src/corner.cpp src/hush.cpp src/progress.cpp src/batteries.cpp src/clicks.cpp src/music.cpp src/sharper.cpp src/listen.cpp setup/src/setup.cpp weather/src/clock.cpp)
target_compile_definitions(crumpet-home PRIVATE UI_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home/ui")
target_link_libraries(crumpet-home PRIVATE choose decide KF6::ConfigCore Qt6::Quick Qt6::DBus Qt6::Svg KF6::Service
    KF6::KIOGui KF6::GlobalAccel KF6::PulseAudioQt KF6::Screen KF6::NetworkManagerQt KF6::BluezQt Plasma::KWaylandClient
    LayerShellQt::Interface PolkitQt6-1::Agent PkgConfig::PULSE PkgConfig::OPUS)

# On a TV the first setup asks where the sound comes out. A desktop shows that itself.
pkg_check_modules(PULSE_SIMPLE REQUIRED IMPORTED_TARGET libpulse-simple)
target_sources(crumpet-setup PRIVATE src/sound.cpp setup/src/trial.cpp)
target_compile_definitions(crumpet-setup PRIVATE WITH_SOUND)
target_link_libraries(crumpet-setup PRIVATE KF6::PulseAudioQt PkgConfig::PULSE_SIMPLE)

add_executable(behind-test tests/behind.cpp)
target_link_libraries(behind-test PRIVATE Qt6::Gui Qt6::Test)
add_test(NAME behind COMMAND behind-test)
add_executable(sharper-test tests/sharper.cpp src/sharper.cpp)
target_link_libraries(sharper-test PRIVATE decide KF6::ConfigCore Qt6::DBus Qt6::Test)
add_test(NAME sharper COMMAND dbus-run-session -- $<TARGET_FILE:sharper-test>)
add_executable(listen-test tests/listen.cpp src/listen.cpp)
target_compile_definitions(listen-test PRIVATE SPEECH_DIR="${CMAKE_CURRENT_SOURCE_DIR}/speech")
target_link_libraries(listen-test PRIVATE decide Qt6::Test)
add_test(NAME listen COMMAND listen-test)
add_executable(casting-test tests/casting.cpp src/casting.cpp)
target_link_libraries(casting-test PRIVATE Qt6::Test)
target_compile_definitions(casting-test PRIVATE CAST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../cast")
add_test(NAME casting COMMAND casting-test)
add_executable(playing-test tests/playing.cpp src/playing.cpp)
target_link_libraries(playing-test PRIVATE Qt6::DBus Qt6::Test)
add_test(NAME playing COMMAND dbus-run-session -- $<TARGET_FILE:playing-test>)
# KWin's script as it is, with a stand-in for KWin.
find_package(Qt6 6.8 REQUIRED COMPONENTS Qml)
add_executable(corner-test tests/corner.cpp)
target_compile_definitions(corner-test PRIVATE SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/session/kwin-script/contents/code/main.js")
target_link_libraries(corner-test PRIVATE Qt6::Qml Qt6::Test)
add_test(NAME corner COMMAND corner-test)
add_executable(pads-test tests/pads.cpp src/pads.cpp)
target_link_libraries(pads-test PRIVATE decide Qt6::Gui Qt6::Test)
add_test(NAME pads COMMAND pads-test)
set_tests_properties(pads PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# KWin's way for programs that press keys and move the pointer.
find_package(Qt6 6.8 REQUIRED COMPONENTS WaylandClient)
find_package(PlasmaWaylandProtocols REQUIRED)
qt6_generate_wayland_protocol_client_sources(crumpet-home PRIVATE_CODE FILES ${PLASMA_WAYLAND_PROTOCOLS_DIR}/fake-input.xml)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
target_link_libraries(crumpet-home PRIVATE Qt6::WaylandClient PkgConfig::WAYLAND)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME family COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/family.py)
add_test(NAME start COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/start.sh)
add_test(NAME one-site COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/one-site.sh)

add_subdirectory(photos)
add_subdirectory(help)
add_subdirectory(weather)
add_subdirectory(files)
add_subdirectory(live)
add_subdirectory(films)
add_subdirectory(radio)

install(TARGETS crumpet-home RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY words ask DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home)
install(DIRECTORY music/layers/ music/changes DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/music)
install(DIRECTORY clicks DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home FILES_MATCHING PATTERN "*.ogg")
install(PROGRAMS session/crumpet-tv-session session/crumpet-home-switch DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS session/start session/one-site DESTINATION lib/crumpet-home)
install(PROGRAMS speech/get DESTINATION lib/crumpet-speech)
install(FILES speech/models DESTINATION lib/crumpet-speech)
# Keeps the children's profiles and their time. A part of the system, out of the apps' reach.
install(PROGRAMS family/family DESTINATION lib/crumpet-os)
install(PROGRAMS family/crumpet-os-family DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES family/crumpet-os-family.socket family/crumpet-os-family.service DESTINATION lib/systemd/system)
install(FILES session/kwinrc session/kwinrulesrc session/kdeglobals session/kcminputrc DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/xdg)
# KDE's apps read each colour from kdeglobals. With only a scheme's name there, their buttons are
# black on dark grey.
install(DIRECTORY session/colours DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home)
install(DIRECTORY session/nothing/ DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/crumpet-nothing)
install(DIRECTORY session/kwin-script/ DESTINATION ${CMAKE_INSTALL_DATADIR}/kwin/scripts/crumpet-tv)
install(FILES session/crumpet-tv.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions)
install(FILES session/crumpet-home.target DESTINATION lib/systemd/user)
install(FILES session/io.github.oncrumpet.home.desktop session/io.github.oncrumpet.home.try.desktop
    session/io.github.oncrumpet.home.only.youtubekids.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/home.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME io.github.oncrumpet.home.svg)
install(FILES ui/signs/only-cartoons.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME io.github.oncrumpet.home.only.youtubekids.svg)

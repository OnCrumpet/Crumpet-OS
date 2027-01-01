# Live TV. See README.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Svg Test)
find_package(MpvQt REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

# What reads a broadcast and works the tuner. Links Qt alone, under the LGPL.
set(air src/text.cpp src/mux.cpp src/filter.cpp src/plan.cpp src/tuner.cpp src/store.cpp src/receiver.cpp src/channels.cpp)
add_library(air STATIC ${air})
target_link_libraries(air PUBLIC Qt6::Core)

# mpv plays it, in this program. Arch builds mpv and FFmpeg under the GPL, so this program is
# under it as well, although our code is not: docs/LICENCES.md.
add_executable(crumpet-live src/main.cpp src/live.cpp src/picture.cpp src/remote.h
    ../photos/src/looks.h ../photos/src/single.h ../setup/src/setup.cpp ../src/pads.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-live PRIVATE SHARE_DIR="${share}")
target_link_libraries(crumpet-live PRIVATE air choose decide Qt6::Quick Qt6::DBus Qt6::Svg KF6::ConfigCore MpvQt::MpvQt PkgConfig::MPV)

# Built anew for the test, so that it stops at each read past the end of something.
add_executable(live-test tests/live.cpp ${air})
target_compile_definitions(live-test PRIVATE LIVE_DIR="${CMAKE_CURRENT_SOURCE_DIR}" QT_FORCE_ASSERTS _GLIBCXX_ASSERTIONS)
target_link_libraries(live-test PRIVATE Qt6::Test)
add_test(NAME live COMMAND live-test)
set_tests_properties(live PROPERTIES TIMEOUT 120)

# The app without its screens: with mpv, and a radio station that the test makes with ffmpeg.
add_executable(watch-test tests/watch.cpp src/live.cpp src/picture.cpp)
target_link_libraries(watch-test PRIVATE air Qt6::Quick Qt6::DBus Qt6::Test MpvQt::MpvQt PkgConfig::MPV)
add_test(NAME watch COMMAND watch-test)
set_tests_properties(watch PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 240)

install(TARGETS crumpet-live RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui/ DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/live)
install(DIRECTORY words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/live)
install(FILES session/io.github.oncrumpet.live.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/live.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.live.svg)
install(FILES session/crumpet-live-guide.service session/crumpet-live-guide.timer DESTINATION lib/systemd/user)

# Listen. See README.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Concurrent DBus Network Svg Test)
find_package(KF6KIO REQUIRED)
find_package(KF6Service REQUIRED)
find_package(KF6WindowSystem REQUIRED)
# The list of podcasts is packed.
find_package(ZLIB REQUIRED)
# Reads the names, the artists and the covers in songs. LGPL-2.1-only or MPL-1.1.
pkg_check_modules(TAGLIB REQUIRED IMPORTED_TARGET taglib>=2)
set(looker "${CMAKE_INSTALL_PREFIX}/lib/crumpet-home/crumpet-radio-look" CACHE STRING "Where Listen finds the program that looks into songs")

add_library(tune STATIC src/stations.cpp src/songs.cpp src/shows.cpp)
target_link_libraries(tune PUBLIC Qt6::Network PRIVATE ZLIB::ZLIB)
set(player src/radio.cpp src/deck.cpp src/finder.cpp src/kept.cpp src/marks.cpp src/podcasts.cpp src/library.cpp src/playlists.cpp src/covers.cpp src/share.cpp src/cell.cpp ../photos/src/drives.cpp ../photos/src/open.cpp)

# It links Qt and KDE Frameworks, both under the LGPL. mpv is a program of its own.
add_executable(crumpet-radio src/main.cpp src/remote.h ${player} ../photos/src/looks.h ../photos/src/single.h ../photos/src/phone.cpp
    ../setup/src/setup.cpp ../src/aloud.cpp ../src/pads.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-radio PRIVATE HELPER="${looker}" SHARE_DIR="${share}" SOUND="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-cast/sound.conf")
target_link_libraries(crumpet-radio PRIVATE tune work choose decide Qt6::Quick Qt6::Concurrent Qt6::DBus Qt6::Svg KF6::KIOCore KF6::KIOGui KF6::Service KF6::WindowSystem KF6::ConfigCore)

add_executable(crumpet-radio-look src/look.cpp)
target_link_libraries(crumpet-radio-look PRIVATE Qt6::Core PkgConfig::TAGLIB)

# What needs neither a screen nor a player.
add_executable(radio-test tests/radio.cpp src/finder.cpp src/kept.cpp)
target_compile_definitions(radio-test PRIVATE RADIO_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(radio-test PRIVATE tune Qt6::Test)
add_test(NAME radio COMMAND radio-test)
set_tests_properties(radio PROPERTIES TIMEOUT 120)

add_executable(shows-test tests/shows.cpp src/kept.cpp src/marks.cpp src/podcasts.cpp)
target_link_libraries(shows-test PRIVATE tune Qt6::Concurrent Qt6::Test ZLIB::ZLIB)
add_test(NAME shows COMMAND shows-test)
set_tests_properties(shows PROPERTIES TIMEOUT 120)

# The app without its screens: with mpv, a station and songs that the test makes.
add_executable(play-test tests/play.cpp src/remote.h ${player})
target_compile_definitions(play-test PRIVATE HELPER="$<TARGET_FILE:crumpet-radio-look>")
target_link_libraries(play-test PRIVATE tune work Qt6::Quick Qt6::Concurrent Qt6::DBus Qt6::Test KF6::KIOCore)
add_dependencies(play-test crumpet-radio-look)
# A build may be told of a proxy (mkosi hands it in). mpv would ask it for the stations on this machine.
add_test(NAME play COMMAND env -u http_proxy -u https_proxy -u HTTP_PROXY -u HTTPS_PROXY -u all_proxy -u ALL_PROXY
         dbus-run-session -- $<TARGET_FILE:play-test>)
set_tests_properties(play PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen TIMEOUT 240)

install(TARGETS crumpet-radio RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS crumpet-radio-look RUNTIME DESTINATION lib/crumpet-home)
install(DIRECTORY ui/ DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/radio)
install(FILES known.json DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/radio)
install(DIRECTORY words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/radio)
install(FILES session/io.github.oncrumpet.radio.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/radio.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.radio.svg)

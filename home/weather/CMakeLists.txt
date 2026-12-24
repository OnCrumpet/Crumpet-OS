# Weather and clock. See README.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Network Svg Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PULSE_SIMPLE REQUIRED IMPORTED_TARGET libpulse-simple)
set(share "${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home")

# What decides, without a network, a screen or a clock: the tests use it alone.
add_library(sky STATIC src/forecast.cpp src/bells.cpp src/towns.cpp)
target_link_libraries(sky PUBLIC Qt6::Core)

add_executable(crumpet-weather src/main.cpp src/weather.cpp src/clock.cpp src/choices.cpp src/source.cpp src/looks.h src/single.h
    ../setup/src/setup.cpp ../src/aloud.cpp ../src/pads.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-weather PRIVATE SHARE_DIR="${share}")
target_link_libraries(crumpet-weather PRIVATE sky choose decide Qt6::Quick Qt6::DBus Qt6::Network Qt6::Svg KF6::ConfigCore)

add_executable(crumpet-clock src/keep.cpp src/keeper.cpp src/chime.cpp src/choices.cpp src/source.cpp)
target_link_libraries(crumpet-clock PRIVATE sky Qt6::DBus Qt6::Network PkgConfig::PULSE_SIMPLE)

add_executable(sky-test tests/sky.cpp)
target_compile_definitions(sky-test PRIVATE WEATHER_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(sky-test PRIVATE sky Qt6::Test)
add_library(sound-stand-in MODULE tests/sound.cpp)
set_target_properties(sound-stand-in PROPERTIES CXX_VISIBILITY_PRESET default AUTOMOC OFF)
target_include_directories(sound-stand-in PRIVATE ${PULSE_SIMPLE_INCLUDE_DIRS})
add_test(NAME sky COMMAND sky-test)
add_test(NAME clock COMMAND dbus-run-session -- $<TARGET_FILE:Python3::Interpreter> ${CMAKE_CURRENT_SOURCE_DIR}/tests/clock.py $<TARGET_FILE:crumpet-clock> $<TARGET_FILE:sound-stand-in>)

install(TARGETS crumpet-weather crumpet-clock RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui/ DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/weather)
install(DIRECTORY words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/weather)
install(DIRECTORY places DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/weather FILES_MATCHING PATTERN "*.tsv")
install(FILES session/io.github.oncrumpet.weather.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/weather.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.weather.svg)
install(FILES session/crumpet-clock.service session/crumpet-clock-early.service DESTINATION lib/systemd/user)
install(FILES session/io.github.oncrumpet.clock.service DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)

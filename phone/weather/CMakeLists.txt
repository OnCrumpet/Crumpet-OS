# The weather for a phone. What knows it is the TV's, in home/weather; how it looks is in ui/.
pkg_check_modules(PULSE_SIMPLE REQUIRED IMPORTED_TARGET libpulse-simple)
set(weather ${shared}/weather)
add_library(sky STATIC ${weather}/src/forecast.cpp ${weather}/src/bells.cpp ${weather}/src/towns.cpp)
target_link_libraries(sky PUBLIC Qt6::Core)

add_executable(crumpet-weather src/main.cpp ${weather}/src/weather.cpp ${weather}/src/clock.cpp ${weather}/src/choices.cpp ${weather}/src/source.cpp
    ${weather}/src/looks.h ${weather}/src/single.h
    ${shared}/src/pictures.cpp ${shared}/setup/src/setup.cpp ${shared}/setup/src/choose.cpp)
target_compile_definitions(crumpet-weather PRIVATE SHARE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home")
target_link_libraries(crumpet-weather PRIVATE sky Qt6::Quick Qt6::DBus Qt6::Network Qt6::Svg ICU::i18n ICU::uc KF6::ConfigCore)

# Looks after the forecast for the home screen. It could keep timers and alarms too, as on the TV,
# but on a phone KDE's clock has those.
add_executable(crumpet-clock ${weather}/src/keep.cpp ${weather}/src/keeper.cpp ${weather}/src/chime.cpp ${weather}/src/choices.cpp ${weather}/src/source.cpp
    ${shared}/setup/src/choose.cpp)
target_link_libraries(crumpet-clock PRIVATE sky Qt6::DBus Qt6::Network ICU::i18n ICU::uc PkgConfig::PULSE_SIMPLE)

install(TARGETS crumpet-weather crumpet-clock RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui/ DESTINATION ${UI}/weather)
install(DIRECTORY ${weather}/words DESTINATION ${UI}/weather)
install(DIRECTORY ${weather}/places DESTINATION ${UI}/weather FILES_MATCHING PATTERN "*.tsv")
install(FILES io.github.oncrumpet.weather.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${weather}/session/weather.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.weather.svg)
install(FILES ${weather}/session/crumpet-clock.service DESTINATION lib/systemd/user)
install(FILES ${weather}/session/io.github.oncrumpet.clock.service DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)

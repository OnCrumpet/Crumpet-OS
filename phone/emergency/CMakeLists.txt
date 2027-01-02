# Emergency calls. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-emergency LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)
enable_testing()
find_package(PkgConfig REQUIRED)
pkg_check_modules(SYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
find_library(PHONENUMBER phonenumber REQUIRED)

# What decides and dials. No Qt in it, as it also has to work before there is a session.
add_library(emergency-numbers STATIC src/numbers.cpp)
target_include_directories(emergency-numbers PUBLIC src)
target_link_libraries(emergency-numbers PUBLIC ${PHONENUMBER})
add_executable(emergency-call src/call.cpp)
target_link_libraries(emergency-call PRIVATE emergency-numbers PkgConfig::SYSTEMD)
add_executable(emergency-numbers-test tests/numbers.cpp)
target_link_libraries(emergency-numbers-test PRIVATE emergency-numbers)
add_test(NAME emergency-numbers COMMAND emergency-numbers-test)
install(TARGETS emergency-call RUNTIME DESTINATION lib/crumpet-os)

# The page for it. It lies over the lock screen, as KDE's telephone does.
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Svg Test WaylandClient)
find_package(ICU REQUIRED COMPONENTS i18n uc)
find_package(KF6Config REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
pkg_get_variable(PLASMA_PROTOCOLS plasma-wayland-protocols pkgdatadir)
if(NOT PLASMA_PROTOCOLS)
    set(PLASMA_PROTOCOLS ${CMAKE_INSTALL_PREFIX}/share/plasma-wayland-protocols)
endif()
set(shared ${CMAKE_CURRENT_SOURCE_DIR}/../../home)
set(UI "${CMAKE_INSTALL_DATADIR}/crumpet-home")
add_executable(crumpet-emergency src/main.cpp src/help.cpp ../src/cutout.cpp ${shared}/weather/src/looks.h
    ${shared}/src/pictures.cpp ${shared}/setup/src/setup.cpp ${shared}/setup/src/choose.cpp)
qt_generate_wayland_protocol_client_sources(crumpet-emergency FILES ${PLASMA_PROTOCOLS}/kde-lockscreen-overlay-v1.xml)
target_compile_definitions(crumpet-emergency PRIVATE SHARE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home" LIB_DIR="${CMAKE_INSTALL_PREFIX}/lib/crumpet-os"
    SCREENS_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-phone/screens")
target_link_libraries(crumpet-emergency PRIVATE Qt6::Quick Qt6::DBus Qt6::Svg Qt6::WaylandClient PkgConfig::WAYLAND_CLIENT ICU::i18n ICU::uc KF6::ConfigCore)

add_executable(emergency-help-test tests/help.cpp src/help.cpp src/help.h)
target_include_directories(emergency-help-test PRIVATE src)
target_link_libraries(emergency-help-test PRIVATE Qt6::DBus Qt6::Test)
add_test(NAME emergency-help COMMAND emergency-help-test)

install(TARGETS crumpet-emergency RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui/ DESTINATION ${UI}/emergency)
install(DIRECTORY words DESTINATION ${UI}/emergency)
install(FILES session/io.github.oncrumpet.emergency.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/crumpet-emergency.service DESTINATION lib/systemd/user)

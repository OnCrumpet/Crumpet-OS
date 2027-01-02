# The lock for turning, beside the clock. What talks to KWin is the phone's too.
find_package(Plasma REQUIRED)
find_package(Qt6 6.8 REQUIRED COMPONENTS WaylandClient)
find_package(PlasmaWaylandProtocols REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
set(shared ${CMAKE_CURRENT_SOURCE_DIR}/../../home/src)

plasma_add_applet(io.github.oncrumpet.turning
    QML_SOURCES main.qml
    CPP_SOURCES applet.cpp applet.h ../words.cpp ../words.h ${shared}/turning.cpp ${shared}/turning.h)
qt6_generate_wayland_protocol_client_sources(io.github.oncrumpet.turning PRIVATE_CODE FILES
    ${PLASMA_WAYLAND_PROTOCOLS_DIR}/kde-output-device-v2.xml ${PLASMA_WAYLAND_PROTOCOLS_DIR}/kde-output-management-v2.xml)
target_include_directories(io.github.oncrumpet.turning PRIVATE .. ${shared})
target_compile_definitions(io.github.oncrumpet.turning PRIVATE WORDS_DIR="${CMAKE_INSTALL_PREFIX}/share/crumpet-desk/words")
target_link_libraries(io.github.oncrumpet.turning PRIVATE Qt6::Core Qt6::Qml Qt6::WaylandClient Plasma::Plasma KF6::CoreAddons PkgConfig::WAYLAND)

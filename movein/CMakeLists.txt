# Brings someone's things from the device they had before. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-movein LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)
# With the home screen's files, whose colours, letters and lists it uses.
set(share "${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home" CACHE STRING "Where it finds ui/ and movein/")

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Network WebSockets Svg Qml Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)
pkg_check_modules(QRENCODE REQUIRED IMPORTED_TARGET libqrencode)

# What works without a screen: the tests use it alone. How the two devices talk is the remote's.
add_library(parts STATIC src/place.cpp src/keeper.cpp src/guest.cpp src/door.cpp ../remote/src/decide.cpp ../remote/src/seal.cpp)
target_link_libraries(parts PUBLIC Qt6::Core Qt6::DBus Qt6::Network Qt6::WebSockets PkgConfig::SODIUM)

add_executable(crumpet-movein src/main.cpp src/looks.h ../remote/src/picture.cpp ../home/src/pictures.cpp)
target_compile_definitions(crumpet-movein PRIVATE SHARE_DIR="${share}")
target_link_libraries(crumpet-movein PRIVATE parts Qt6::Quick Qt6::Svg PkgConfig::QRENCODE)

enable_testing()
foreach(test parts talk)
    add_executable(${test}-test tests/${test}.cpp)
    target_compile_definitions(${test}-test PRIVATE HERE="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(${test}-test PRIVATE parts Qt6::Qml Qt6::Test)
    add_test(NAME ${test} COMMAND ${test}-test)
endforeach()
# The page's script waits for files and networks, which Qt's own JavaScript cannot do.
find_program(NODE node)
if(NODE)
    add_test(NAME page COMMAND ${NODE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/page.js)
    set_tests_properties(page PROPERTIES TIMEOUT 60)
else()
    message(WARNING "node is missing: the page's script is not tested")
endif()
set_tests_properties(parts talk PROPERTIES TIMEOUT 240)

install(TARGETS crumpet-movein RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ui/Main.qml DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/movein)
install(DIRECTORY page words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/movein)
install(FILES ../remote/page/nacl.js DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/movein/page)
install(FILES session/io.github.oncrumpet.movein.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES page/icon.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME io.github.oncrumpet.movein.svg)

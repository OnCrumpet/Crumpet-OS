# The screen goes off at the ear. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-ear LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)
enable_testing()
find_package(Qt6 6.8 REQUIRED COMPONENTS Gui DBus Test)
find_package(KF6Screen REQUIRED)

add_executable(crumpet-ear src/main.cpp src/ear.cpp)
target_link_libraries(crumpet-ear PRIVATE Qt6::Gui Qt6::DBus KF6::ScreenDpms)
add_executable(ear-test tests/ear.cpp src/ear.cpp)
target_include_directories(ear-test PRIVATE src)
target_link_libraries(ear-test PRIVATE Qt6::Test)
add_test(NAME ear COMMAND ear-test)

install(TARGETS crumpet-ear RUNTIME DESTINATION lib/crumpet-os)
# Plasma Mobile starts it from here, and ../session/crumpet-phone.target in our own interface.
install(FILES session/io.github.oncrumpet.ear.desktop DESTINATION /etc/xdg/autostart)

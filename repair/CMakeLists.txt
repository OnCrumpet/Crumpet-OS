# The screen that helps when Crumpet OS doesn't start. See README.md.
cmake_minimum_required(VERSION 3.25)
project(crumpet-repair LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
pkg_check_modules(TEXT REQUIRED IMPORTED_TARGET freetype2 harfbuzz fribidi)
pkg_check_modules(DRM REQUIRED IMPORTED_TARGET libdrm)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(NOTO /usr/share/fonts CACHE PATH "Where the Noto fonts are")

# Only the letters that are used, so that this fits in the start file.
set(FONTS "${CMAKE_CURRENT_BINARY_DIR}/fonts")
file(GLOB WORDS CONFIGURE_DEPENDS words/*.json)
add_custom_command(OUTPUT "${FONTS}/done"
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/fonts.py" "${NOTO}" "${CMAKE_CURRENT_SOURCE_DIR}/words" "${FONTS}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${FONTS}/done"
    DEPENDS fonts.py ${WORDS})
add_custom_target(fonts ALL DEPENDS "${FONTS}/done")

add_executable(crumpet-repair-screen src/main.cpp src/page.cpp src/paint.cpp src/words.cpp src/display.cpp src/input.cpp src/cec.cpp)
target_compile_definitions(crumpet-repair-screen PRIVATE SHARE="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-repair")
target_link_libraries(crumpet-repair-screen PRIVATE PkgConfig::TEXT PkgConfig::DRM)

enable_testing()
add_test(NAME pages COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/pages.py"
    $<TARGET_FILE:crumpet-repair-screen> "${CMAKE_CURRENT_SOURCE_DIR}" "${FONTS}")
add_test(NAME emergency COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/emergency.py" "${CMAKE_CURRENT_SOURCE_DIR}")

install(TARGETS crumpet-repair-screen RUNTIME DESTINATION lib/crumpet-os)
install(DIRECTORY words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-repair)
install(DIRECTORY "${FONTS}" DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-repair FILES_MATCHING PATTERN "*.[ot]tf")
install(PROGRAMS repair ask-start-code DESTINATION lib/crumpet-os)

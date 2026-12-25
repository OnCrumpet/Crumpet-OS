# Crumpet Help. See README.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Svg Test)
set(help_share "${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home" CACHE STRING "Where Crumpet Help finds ui/ and help/")

add_executable(crumpet-help src/main.cpp src/help.cpp src/looks.h ../src/aloud.cpp ../src/natural.cpp ../src/pads.cpp ../src/decide.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-help PRIVATE SHARE_DIR="${help_share}")
target_link_libraries(crumpet-help PRIVATE Qt6::Quick Qt6::DBus Qt6::Svg)

# Ready for each language, and only if every answer is still true. Made at each build, since the
# answers rest on files all over the repository.
add_custom_target(help-answers ALL
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/make.py ${CMAKE_CURRENT_BINARY_DIR}/made
    COMMENT "Checking the answers of Crumpet Help" VERBATIM)

add_test(NAME answers COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/make.py)
add_executable(help-test tests/help.cpp src/help.cpp ../src/door.cpp)
target_link_libraries(help-test PRIVATE Qt6::DBus Qt6::Test)
# On a bus of its own, where it also asks as the program asks the home screen.
add_test(NAME help COMMAND dbus-run-session -- $<TARGET_FILE:help-test>)

install(TARGETS crumpet-help RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui/ ${CMAKE_CURRENT_BINARY_DIR}/made/ DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/help)
install(FILES session/io.github.oncrumpet.help.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/help.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.help.svg)

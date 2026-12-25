# Crumpet Backup, on every edition. See README.md.
add_executable(crumpet-backup src/main.cpp src/engine.cpp src/looks.h ../src/pads.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-backup PRIVATE SHARE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home" ENGINE="${CMAKE_INSTALL_PREFIX}/lib/crumpet-home/backup-engine")
target_link_libraries(crumpet-backup PRIVATE decide Qt6::Quick Qt6::DBus Qt6::Svg)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME backup COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/engine.py)
add_test(NAME backup-rules COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/rules.py)
add_test(NAME backup-far COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/far.py)
add_test(NAME backup-more COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/more.py)
add_test(NAME backup-words COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/words.py)

install(TARGETS crumpet-backup RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS engine DESTINATION lib/crumpet-home RENAME backup-engine)
install(DIRECTORY ui/ DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/backup)
install(DIRECTORY words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/backup)
install(FILES session/crumpet-backup.service session/crumpet-backup.timer DESTINATION lib/systemd/user)
install(FILES session/io.github.oncrumpet.backup.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/backup.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.backup.svg)

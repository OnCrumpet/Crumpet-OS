# Crumpet Films. See README.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Network Svg Test)
find_package(KF6KIO REQUIRED)
find_package(KF6Service REQUIRED)

add_library(shelf STATIC src/shelf.cpp src/scan.cpp)
target_link_libraries(shelf PUBLIC read Qt6::Core)

# It links Qt and KDE Frameworks, both under the LGPL. Films are played by crumpet-photos-open, and
# pictures out of them come from the ffmpeg command: programs of their own, as in ../photos.
add_executable(crumpet-films src/main.cpp src/library.cpp src/covers.cpp src/share.cpp src/seen.h
    ../photos/src/film.cpp ../photos/src/drives.cpp ../photos/src/open.cpp ../photos/src/looks.h ../photos/src/single.h
    ../setup/src/setup.cpp ../src/aloud.cpp ../src/pads.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-films PRIVATE HELPER="${helper}" SHARE_DIR="${share}")
target_link_libraries(crumpet-films PRIVATE shelf work choose decide Qt6::Quick Qt6::DBus Qt6::Svg KF6::KIOCore KF6::KIOGui KF6::Service KF6::ConfigCore)

add_executable(shelf-test tests/shelf.cpp)
target_compile_definitions(shelf-test PRIVATE FILMS_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(shelf-test PRIVATE shelf Qt6::Test)
add_test(NAME shelf COMMAND shelf-test)

# The app without its screens, with folders and a film that the test makes.
add_executable(library-test tests/library.cpp src/library.cpp src/covers.cpp src/share.cpp ../photos/src/drives.cpp ../photos/src/open.cpp)
target_link_libraries(library-test PRIVATE shelf work Qt6::Quick Qt6::DBus Qt6::Test KF6::KIOCore)
add_test(NAME library COMMAND dbus-run-session -- $<TARGET_FILE:library-test>)
set_tests_properties(library PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen TIMEOUT 180)

install(TARGETS crumpet-films RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui/ DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/films)
install(DIRECTORY words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/films)
install(FILES session/io.github.oncrumpet.films.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/films.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.films.svg)

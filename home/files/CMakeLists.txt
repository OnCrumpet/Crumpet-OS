# Crumpet Files. See README.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Network Quick DBus Svg Test)
find_package(KF6KIO REQUIRED)
find_package(KF6Service REQUIRED)

add_library(disk STATIC src/disk.cpp)
target_link_libraries(disk PUBLIC Qt6::Core)

add_library(work STATIC src/work.cpp src/network.cpp src/names.h)
target_link_libraries(work PUBLIC disk Qt6::Network KF6::KIOCore)

# It links Qt and KDE Frameworks, both under the LGPL. What talks to the network and opens other
# people's pictures are programs of their own.
add_executable(crumpet-files src/main.cpp src/folder.cpp src/places.cpp src/opener.cpp src/names.h
    ../photos/src/drives.cpp ../photos/src/pictures.cpp ../photos/src/open.cpp ../photos/src/looks.h ../photos/src/single.h
    ../src/pads.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-files PRIVATE HELPER="${helper}" SHARE_DIR="${share}")
target_link_libraries(crumpet-files PRIVATE work decide Qt6::Quick Qt6::DBus Qt6::Svg KF6::KIOCore KF6::KIOGui KF6::Service)

add_executable(files-test tests/files.cpp)
target_compile_definitions(files-test PRIVATE FILES_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(files-test PRIVATE disk Qt6::Test)
add_test(NAME files COMMAND files-test)
add_executable(work-test tests/work.cpp)
target_link_libraries(work-test PRIVATE work Qt6::Test)
add_test(NAME work COMMAND work-test)

install(TARGETS crumpet-files RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY ui/ DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/files)
install(DIRECTORY words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/files)
install(FILES session/io.github.oncrumpet.files.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/files.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.files.svg)

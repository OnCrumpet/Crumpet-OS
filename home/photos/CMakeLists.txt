# Crumpet Photos. See README.md.
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick DBus Multimedia Network Svg Test)
find_package(KF6WindowSystem 6.19 REQUIRED)
set(helper "${CMAKE_INSTALL_PREFIX}/lib/crumpet-home/crumpet-photos-open" CACHE STRING "Where Crumpet Photos finds its second program")
set(share "${CMAKE_INSTALL_FULL_DATADIR}/crumpet-home" CACHE STRING "Where Crumpet Photos finds ui/ and photos/")

add_library(read STATIC src/read.cpp)
target_link_libraries(read PUBLIC Qt6::Core)

# This one links Qt and KWindowSystem alone, both under the LGPL.
add_executable(crumpet-photos src/main.cpp src/library.cpp src/drives.cpp src/pictures.cpp src/open.cpp src/film.cpp src/phone.cpp src/homepicture.cpp src/looks.h src/single.h
    ../src/pads.cpp ../src/decide.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-photos PRIVATE HELPER="${helper}" SHARE_DIR="${share}")
target_link_libraries(crumpet-photos PRIVATE read Qt6::Quick Qt6::DBus Qt6::Network Qt6::Svg KF6::WindowSystem)

# This one loads FFmpeg and the libraries for an iPhone's photos, through Qt.
add_executable(crumpet-photos-open src/helper.cpp src/player.cpp src/steps.cpp src/open.cpp src/looks.h ../src/pads.cpp ../src/decide.cpp ../src/pictures.cpp)
target_compile_definitions(crumpet-photos-open PRIVATE SHARE_DIR="${share}")
target_link_libraries(crumpet-photos-open PRIVATE Qt6::Quick Qt6::DBus Qt6::Multimedia Qt6::Svg)

add_executable(read-test tests/read.cpp)
target_compile_definitions(read-test PRIVATE PHOTOS_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(read-test PRIVATE read Qt6::Test)
add_test(NAME read COMMAND read-test)

add_executable(steps-test tests/steps.cpp src/steps.cpp)
target_link_libraries(steps-test PRIVATE Qt6::Test)
add_test(NAME steps COMMAND steps-test)

add_executable(film-test tests/film.cpp src/film.cpp)
target_compile_definitions(film-test PRIVATE HELPER="${CMAKE_CURRENT_SOURCE_DIR}/tests/player-stand-in.sh")
target_link_libraries(film-test PRIVATE Qt6::Quick Qt6::Test)
add_test(NAME film COMMAND film-test)
set_tests_properties(film PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

add_executable(phone-test tests/phone.cpp src/phone.cpp)
target_link_libraries(phone-test PRIVATE Qt6::Gui Qt6::Network Qt6::Test KF6::WindowSystem)
add_test(NAME phone COMMAND phone-test)
set_tests_properties(phone PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# Its second program always fails here.
add_executable(homepicture-test tests/homepicture.cpp src/homepicture.cpp src/pictures.cpp src/open.cpp)
target_compile_definitions(homepicture-test PRIVATE HELPER="/bin/false")
target_link_libraries(homepicture-test PRIVATE Qt6::Quick Qt6::Test)
add_test(NAME homepicture COMMAND homepicture-test)
set_tests_properties(homepicture PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

add_executable(drives-test tests/drives.cpp src/drives.cpp)
target_link_libraries(drives-test PRIVATE Qt6::DBus Qt6::Test)
# On a bus of its own, where the test itself is udisks.
add_test(NAME drives COMMAND dbus-run-session -- sh -c "DBUS_SYSTEM_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS exec \"$0\"" $<TARGET_FILE:drives-test>)

install(TARGETS crumpet-photos RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS crumpet-photos-open RUNTIME DESTINATION lib/crumpet-home)
install(DIRECTORY ui/ DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/photos)
install(DIRECTORY words DESTINATION ${CMAKE_INSTALL_DATADIR}/crumpet-home/photos)
install(FILES session/io.github.oncrumpet.photos.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES session/photos.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.oncrumpet.photos.svg)

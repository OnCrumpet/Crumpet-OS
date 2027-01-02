# What Crumpet OS adds to Plasma on the desk edition: a password for the lock screen (README.md), a window that
# formats sticks (format/README.md), and a lock for turning (docs/TURNING.md).
cmake_minimum_required(VERSION 3.25)
project(crumpet-desk LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
# Or the page becomes a library that nothing can load.
set(BUILD_SHARED_LIBS ON)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
# System Settings finds a page by the name of its file.
set(CMAKE_SHARED_MODULE_PREFIX "")
add_compile_options(-Wall -Wextra)
# Or something that is missing is only noticed when Plasma tries to load it.
add_link_options(-Wl,--no-undefined)

find_package(ECM 6 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Qml Quick QuickControls2 Widgets)
find_package(KF6KCMUtils REQUIRED)
find_package(KF6CoreAddons REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# The page in System Settings. What talks to the system is the same as on the TV and the phone.
kcmutils_add_qml_kcm(kcm_crumpet_lock SOURCES module.cpp module.h words.cpp words.h ../home/src/pin.cpp ../home/src/pin.h)
target_include_directories(kcm_crumpet_lock PRIVATE ../home/src)
target_compile_definitions(kcm_crumpet_lock PRIVATE WORDS_DIR="${CMAKE_INSTALL_PREFIX}/share/crumpet-desk/words")
target_link_libraries(kcm_crumpet_lock PRIVATE Qt6::Core Qt6::Qml Qt6::Quick KF6::KCMUtilsQuick KF6::CoreAddons)

add_subdirectory(turning)
# Apps keep their old shape when the screen turns while it is locked.
install(DIRECTORY ../home/turned/ DESTINATION share/kwin/scripts/crumpet-turned)

install(DIRECTORY words DESTINATION share/crumpet-desk)
# What PAM asks when somebody wants to open the lock. The first is the phone's: no choice was made, or "no".
install(PROGRAMS ../phone/session/no-pin DESTINATION lib/crumpet-desk RENAME no-password)
install(PROGRAMS check-password DESTINATION lib/crumpet-desk)

# "Format a stick or memory card", in the menu of apps and when one is plugged in.
add_executable(crumpet-format format/main.cpp)
target_compile_definitions(crumpet-format PRIVATE SHARE_DIR="${CMAKE_INSTALL_PREFIX}/share/crumpet-desk/format"
  LIB_DIR="${CMAKE_INSTALL_PREFIX}/lib/crumpet-desk")
target_link_libraries(crumpet-format PRIVATE Qt6::Core Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets)
install(TARGETS crumpet-format DESTINATION bin)
install(PROGRAMS format/format-stick DESTINATION lib/crumpet-desk)
install(FILES format/Main.qml format/Format.qml DESTINATION share/crumpet-desk/format)
install(DIRECTORY format/words DESTINATION share/crumpet-desk/format)
install(FILES format/io.github.oncrumpet.format.desktop DESTINATION share/applications)
install(FILES format/crumpet-format-stick.desktop DESTINATION share/solid/actions)

enable_testing()
# The page itself, with a stand-in for the system. Nothing else notices when a new Plasma cannot load it.
find_program(QMLTESTRUNNER qmltestrunner HINTS /usr/lib/qt6/bin REQUIRED)
add_test(NAME page COMMAND ${QMLTESTRUNNER} -input ${CMAKE_CURRENT_SOURCE_DIR}/tests/tst_page.qml)
add_test(NAME format-window COMMAND ${QMLTESTRUNNER} -input ${CMAKE_CURRENT_SOURCE_DIR}/tests/tst_format.qml)
set_tests_properties(page format-window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
add_test(NAME format-stick COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/format.py)
add_test(NAME lock COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/lock.py)

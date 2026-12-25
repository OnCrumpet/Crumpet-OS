cmake_minimum_required(VERSION 3.24)
project(crumpet_upscaler LANGUAGES CXX)
find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
set(QT_MAJOR_VERSION 6)
include(KDEInstallDirs)
include(KDECMakeSettings) # Without this the settings page becomes something nobody can open.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_AUTOMOC ON)
list(APPEND CMAKE_AUTOMOC_MACRO_NAMES KWIN_EFFECT_FACTORY_SUPPORTED_ENABLED K_PLUGIN_CLASS_WITH_JSON)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets OpenGL DBus Quick Qml)
find_package(KF6 REQUIRED COMPONENTS CoreAddons Config KCMUtils I18n)
find_package(KWin REQUIRED COMPONENTS kwineffects)

set(FILTERS ${KDE_INSTALL_FULL_DATADIR}/crumpet-os/upscaler)
add_library(crumpet_upscaler MODULE upscaler.cpp)
set_target_properties(crumpet_upscaler PROPERTIES PREFIX "")
target_compile_definitions(crumpet_upscaler PRIVATE FILTERS="${FILTERS}")
target_link_libraries(crumpet_upscaler KWin::kwin KF6::CoreAddons KF6::ConfigCore Qt6::DBus epoxy)
install(TARGETS crumpet_upscaler DESTINATION ${KDE_INSTALL_PLUGINDIR}/kwin/effects/plugins)

# Only the TV's settings have pages of this kind.
option(TV_SETTINGS "Build the page for Plasma Bigscreen's settings" OFF)
if(TV_SETTINGS)
  add_subdirectory(settings)
endif()

# The trained networks, turned into steps for the graphics chip.
set(NETWORKS "" CACHE PATH "Folder with fsrcnnx.glsl and anime4k.glsl")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_target(filters ALL COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/make-filters.py ${NETWORKS} ${CMAKE_BINARY_DIR}/filters)
install(DIRECTORY ${CMAKE_BINARY_DIR}/filters/ DESTINATION ${FILTERS})

enable_testing()
add_executable(test_pace test.cpp)
add_test(NAME pace COMMAND test_pace)

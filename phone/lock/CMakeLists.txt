# The lock screen of Crumpet's phone interface. Nothing to build: plain files, read as they are.
cmake_minimum_required(VERSION 3.25)
project(crumpet-phone-lock LANGUAGES NONE)

install(FILES metadata.json DESTINATION share/plasma/shells/io.github.oncrumpet.phone)
install(DIRECTORY contents DESTINATION share/plasma/shells/io.github.oncrumpet.phone)

# QML may not read files from the disk, so the texts of all languages become one script.
file(GLOB files CONFIGURE_DEPENDS words/*.json)
set(texts "// Made from phone/lock/words.\n.pragma library\nconst all = {\n")
foreach(one ${files})
    get_filename_component(language ${one} NAME_WE)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${one})
    file(READ ${one} words)
    string(APPEND texts "\"${language}\": ${words},\n")
endforeach()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/Texts.js "${texts}}\n")
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/Texts.js DESTINATION share/plasma/shells/io.github.oncrumpet.phone/contents/lockscreen)
install(FILES xdg/plasmashellrc xdg/kscreenlockerrc DESTINATION share/crumpet-phone/xdg)

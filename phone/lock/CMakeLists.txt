# The lock screen of Crumpet's phone interface. Nothing to build: plain files, read as they are.
cmake_minimum_required(VERSION 3.25)
project(crumpet-phone-lock LANGUAGES NONE)

install(FILES metadata.json DESTINATION share/plasma/shells/io.github.oncrumpet.phone)
install(DIRECTORY contents DESTINATION share/plasma/shells/io.github.oncrumpet.phone)
install(FILES xdg/plasmashellrc xdg/kscreenlockerrc DESTINATION share/crumpet-phone/xdg)

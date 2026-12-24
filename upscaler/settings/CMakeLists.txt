kcmutils_add_qml_kcm(kcm_mediacenter_crumpet_upscaler SOURCES settings.cpp)
target_link_libraries(kcm_mediacenter_crumpet_upscaler Qt6::DBus Qt6::Quick KF6::KCMUtilsQuick KF6::ConfigCore)

# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.25)

project(rabiska VERSION 0.1.0 DESCRIPTION "Uma folha eterna de digitação" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Quick Sql)

qt_standard_project_setup()

qt_add_executable(rabiska
    src/main.cpp
    src/CollectionFavorites.cpp
    src/Entry.cpp
    src/EntryParser.cpp
    src/EntryRepository.cpp
    src/CaptureController.cpp
)

qt_add_resources(rabiska "rabiska_qml"
    PREFIX "/"
    FILES qml/Main.qml qml/Theme.qml
)

target_link_libraries(rabiska PRIVATE Qt6::Quick Qt6::Sql)

if(ANDROID)
    find_package(Qt6 6.4 REQUIRED COMPONENTS QuickControls2)
    target_link_libraries(rabiska PRIVATE Qt6::QuickControls2)

    # Private APK built with the selected Qt Android kit. ABI is supplied by
    # the kit/toolchain after the device architecture has been confirmed.
    set_target_properties(rabiska PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_PACKAGE_NAME "io.github.marcelositr.Rabiska"
        QT_ANDROID_APP_NAME "Rabiska"
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE 1
        QT_ANDROID_MIN_SDK_VERSION 28
        QT_ANDROID_COMPILE_SDK_VERSION "37.0"
        QT_ANDROID_TARGET_SDK_VERSION 37
    )
endif()

include(GNUInstallDirs)

if(NOT ANDROID)
    install(TARGETS rabiska
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )

    install(FILES data/io.github.marcelositr.Rabiska.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )

    install(FILES data/io.github.marcelositr.Rabiska.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    )

    install(FILES data/io.github.marcelositr.Rabiska.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
    )
endif()

include(CTest)
if(BUILD_TESTING AND NOT ANDROID)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()

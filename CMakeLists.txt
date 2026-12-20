# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.21)

project(rabiska VERSION 0.1.0 DESCRIPTION "Uma folha eterna de digitação" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Quick Sql)

qt_standard_project_setup()

qt_add_executable(rabiska MANUAL_FINALIZATION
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
        QT_ANDROID_COMPILE_SDK_VERSION 36
        QT_ANDROID_TARGET_SDK_VERSION 36
    )
endif()

if(NOT DEFINED QT6_IS_SHARED_LIBS_BUILD)
    message(FATAL_ERROR "Qt did not report whether its libraries are shared or static.")
endif()

# Shared Linux Qt loads installed QML plugins at runtime. Its distro packages
# may not ship CMake targets for every dynamic plugin, so the static-plugin
# import scan is both unnecessary and noisy there. Keep finalization for
# Android packaging, other desktop platforms, and every static Qt build.
if(ANDROID OR WIN32 OR APPLE OR NOT QT6_IS_SHARED_LIBS_BUILD)
    qt_finalize_target(rabiska)
else()
    message(STATUS "Shared Qt on Unix: QML plugins will be resolved by the runtime loader.")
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

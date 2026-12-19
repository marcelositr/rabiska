# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.21)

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

include(GNUInstallDirs)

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

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()

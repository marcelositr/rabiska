cmake_minimum_required(VERSION 3.21)

project(rabiska VERSION 0.1.0 DESCRIPTION "Uma folha eterna de digitação" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 REQUIRED COMPONENTS Quick Sql)

qt_standard_project_setup()

qt_add_executable(rabiska
    src/main.cpp
    src/Entry.cpp
    src/EntryParser.cpp
    src/EntryRepository.cpp
    src/CaptureController.cpp
)

set_source_files_properties(qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)

qt_add_qml_module(rabiska
    URI Rabiska
    RESOURCE_PREFIX /qt/qml
    VERSION 1.0
    QML_FILES qml/Main.qml
)

target_link_libraries(rabiska PRIVATE Qt6::Quick Qt6::Sql)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()

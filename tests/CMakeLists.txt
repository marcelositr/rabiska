qt_add_executable(rabiska-tests
    smoke_test.cpp
    ../src/CollectionFavorites.cpp
    ../src/Entry.cpp
    ../src/CaptureController.cpp
    ../src/EntryParser.cpp
    ../src/EntryRepository.cpp
)

target_include_directories(rabiska-tests PRIVATE ../src)
target_link_libraries(rabiska-tests PRIVATE Qt6::Test Qt6::Sql)
add_test(NAME rabiska-tests COMMAND rabiska-tests)
set_tests_properties(rabiska-tests PROPERTIES ENVIRONMENT "TZ=UTC")

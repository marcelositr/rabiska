qt_add_executable(rabiska-tests
    smoke_test.cpp
)

target_link_libraries(rabiska-tests
    PRIVATE
        Qt6::Test
)

add_test(NAME rabiska-tests COMMAND rabiska-tests)

find_package(Qt6 6.5 REQUIRED COMPONENTS Test)

function(add_notes_test TEST_NAME SOURCE_FILE)
    add_executable(${TEST_NAME} ${SOURCE_FILE})
    target_link_libraries(${TEST_NAME} PRIVATE
        notes_core
        Qt6::Test
    )
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
    set_tests_properties(${TEST_NAME} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()

add_notes_test(test_markdown_codec test_markdown_codec.cpp)
add_notes_test(test_block_document test_block_document.cpp)
add_notes_test(test_dropcap_layout test_dropcap_layout.cpp)
add_notes_test(test_index_database test_index_database.cpp)
add_notes_test(test_vault_manager test_vault_manager.cpp)
add_notes_test(test_git_history test_git_history.cpp)

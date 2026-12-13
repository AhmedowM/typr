function(typrpp_add_test name)
    add_executable(typrpp_test_${name} ${ARGN})
    target_link_libraries(typrpp_test_${name} PRIVATE typr::typrpp)
    add_test(NAME typrpp_${name} COMMAND typrpp_test_${name})
    set_tests_properties(typrpp_${name} PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
endfunction()

typrpp_add_test(logger test_logger.cpp)
typrpp_add_test(engine test_engine.cpp)
typrpp_add_test(content test_content.cpp db_helpers.cpp)
target_link_libraries(typrpp_test_content PRIVATE sqlite3)
typrpp_add_test(repository test_repository.cpp)

function(typr_add_c_test name source)
    add_executable(typr_test_${name} ${source} ${ARGN})
    target_link_libraries(typr_test_${name} PRIVATE typr::typr)
    target_include_directories(typr_test_${name} PRIVATE
        ${PROJECT_SOURCE_DIR}/include/typr
        ${PROJECT_SOURCE_DIR}/src/typr/core
        ${PROJECT_SOURCE_DIR}/src/typr/format
    )
    add_test(NAME typr_${name} COMMAND typr_test_${name})
    set_tests_properties(typr_${name} PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
endfunction()

# White-box engine test accesses private engine_internal.h helpers (engineGetSession, updateTime),
# which are intentionally not exported from libtypr. Compile engine sources directly as static.
add_executable(typr_test_engine
    test_engine.c
    ${PROJECT_SOURCE_DIR}/src/typr/core/engine.c
    ${PROJECT_SOURCE_DIR}/src/typr/core/signal.c
    ${PROJECT_SOURCE_DIR}/src/typr/content/content.c
    ${PROJECT_SOURCE_DIR}/src/typr/format/formatter.c
    ${PROJECT_SOURCE_DIR}/src/typr/db/repository.c
    ${PROJECT_SOURCE_DIR}/src/typr/utils/logger.c
)
target_compile_definitions(typr_test_engine PRIVATE TYPR_STATIC)
target_include_directories(typr_test_engine PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_BINARY_DIR}/include
    ${PROJECT_SOURCE_DIR}/include/typr
    ${PROJECT_BINARY_DIR}/include/typr
    ${PROJECT_SOURCE_DIR}/src/typr/core
    ${PROJECT_SOURCE_DIR}/src/typr/content
    ${PROJECT_SOURCE_DIR}/src/typr/format
    ${PROJECT_SOURCE_DIR}/src/typr/db
    ${PROJECT_SOURCE_DIR}/src/typr/utils
)
target_link_libraries(typr_test_engine PRIVATE sqlite3)
add_test(NAME typr_engine COMMAND typr_test_engine)
set_tests_properties(typr_engine PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

typr_add_c_test(content test_content.c)
target_link_libraries(typr_test_content PRIVATE sqlite3)

# formatter is an internal module (not exported from libtypr), so compile it directly for unit testing
typr_add_c_test(formatter test_formatter.c ${PROJECT_SOURCE_DIR}/src/typr/format/formatter.c)

typr_add_c_test(repository test_repository.c)
typr_add_c_test(logger test_logger.c)
typr_add_c_test(concurrency test_concurrency.c)

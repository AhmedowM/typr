function(typr_add_test target_name source_file)
    add_executable(${target_name} ${source_file})
    target_link_libraries(${target_name} PRIVATE typr::typr)
    if(TYPR_NO_EXCEPTIONS)
        if(MSVC)
            target_compile_options(${target_name} PRIVATE /EHs-c- /GR-)
        else()
            target_compile_options(${target_name} PRIVATE -fno-exceptions $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
        endif()
    endif()
    add_test(NAME ${target_name} COMMAND ${target_name})
    set_tests_properties(${target_name} PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    )
endfunction()

typr_add_test(typr_test_cpp_core test_cpp_core.cpp)
target_sources(typr_test_cpp_core PRIVATE
    ${PROJECT_SOURCE_DIR}/src/typr/utf8.cpp
    ${PROJECT_SOURCE_DIR}/src/typr/text_pipeline.cpp
)
target_include_directories(typr_test_cpp_core PRIVATE
    ${PROJECT_SOURCE_DIR}/src/typr
)

typr_add_test(typr_test_c_api test_c_api.c)

typr_add_test(typr_test_json test_json.cpp)
target_compile_definitions(typr_test_json PRIVATE
    TYPR_ASSETS_CONTENT_DIR="${PROJECT_SOURCE_DIR}/assets/content"
)

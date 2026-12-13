add_executable(usage usage.c)
target_link_libraries(usage PRIVATE typr::typr)
target_include_directories(usage PRIVATE ${PROJECT_SOURCE_DIR}/include/typr)

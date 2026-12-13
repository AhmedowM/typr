# ---- libtyprpp (C++23 bindings for libtypr) ----

configure_file(
    ${PROJECT_SOURCE_DIR}/include/typrpp/version.hpp.in
    ${PROJECT_BINARY_DIR}/include/typrpp/version.hpp
    @ONLY
)

set(TYPRPP_CPP_SOURCES
    content.cpp
    engine.cpp
    error.cpp
    logger.cpp
    repository.cpp
    snapshot.cpp
    version.cpp
)

add_library(typrpp STATIC ${TYPRPP_CPP_SOURCES})
add_library(typr::typrpp ALIAS typrpp)

set_target_properties(typrpp PROPERTIES
    OUTPUT_NAME typrpp
    POSITION_INDEPENDENT_CODE ON
)

target_include_directories(typrpp
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(typrpp PUBLIC typr)

if(MSVC)
    target_compile_options(typrpp PRIVATE /W4 /wd4267 /wd4244)
else()
    target_compile_options(typrpp PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---- Install ----
install(TARGETS typrpp
    EXPORT typrTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES ${PROJECT_SOURCE_DIR}/include/typrpp.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/typrpp/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/typrpp
    FILES_MATCHING PATTERN "*.hpp"
)

install(FILES ${PROJECT_BINARY_DIR}/include/typrpp/version.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/typrpp
)

# ---- libtypr (C17 typing engine) ----

configure_file(
    ${PROJECT_SOURCE_DIR}/include/typr/version.h.in
    ${PROJECT_BINARY_DIR}/include/typr/version.h
    @ONLY
)

set(TYPR_C_SOURCES
    core/engine.c
    core/signal.c
    content/content.c
    format/formatter.c
    db/repository.c
    utils/logger.c
)

add_library(typr ${TYPR_C_SOURCES})
add_library(typr::typr ALIAS typr)

set_target_properties(typr PROPERTIES
    OUTPUT_NAME typr
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    C_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

# Produce typr.dll (not libtypr.dll) on Windows MinGW/GCC as well as MSVC,
# while keeping libtypr.so / libtypr.dylib on Unix/macOS.
if(WIN32 AND BUILD_SHARED_LIBS)
    set_target_properties(typr PROPERTIES PREFIX "")
endif()

if(BUILD_SHARED_LIBS)
    target_compile_definitions(typr PRIVATE TYPR_BUILDING_DLL)
else()
    target_compile_definitions(typr PUBLIC TYPR_STATIC)
endif()

target_include_directories(typr
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include/typr
        ${PROJECT_BINARY_DIR}/include/typr
        ${CMAKE_CURRENT_SOURCE_DIR}/core
        ${CMAKE_CURRENT_SOURCE_DIR}/content
        ${CMAKE_CURRENT_SOURCE_DIR}/format
        ${CMAKE_CURRENT_SOURCE_DIR}/db
        ${CMAKE_CURRENT_SOURCE_DIR}/utils
)

target_link_libraries(typr PRIVATE sqlite3)

if(MSVC)
    target_compile_options(typr PRIVATE /W3 /wd4267 /wd4244)
else()
    target_compile_options(typr PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---- Install ----
install(TARGETS typr
    EXPORT typrTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES ${PROJECT_SOURCE_DIR}/include/typr.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/typr/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/typr
    FILES_MATCHING PATTERN "*.h"
)

install(FILES ${PROJECT_BINARY_DIR}/include/typr/version.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/typr
)

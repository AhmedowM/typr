# ---- libtypr (C++23 core engine + extern "C" ABI) ----

configure_file(
    ${PROJECT_SOURCE_DIR}/include/typr/version.hpp.in
    ${PROJECT_BINARY_DIR}/include/typr/version.hpp
    @ONLY
)

configure_file(
    ${PROJECT_SOURCE_DIR}/include/typr/version.h.in
    ${PROJECT_BINARY_DIR}/include/typr/version.h
    @ONLY
)

set(TYPR_SOURCES
    error.cpp
    utf8.cpp
    clock.cpp
    stats.cpp
    text_pipeline.cpp
    content.cpp
    repository.cpp
    engine.cpp
    c_api.cpp
)

if(TYPR_ENABLE_SQLITE)
    list(APPEND TYPR_SOURCES
        sqlite_content.cpp
        sqlite_repository.cpp
    )
endif()

add_library(typr ${TYPR_SOURCES})
add_library(typr::typr ALIAS typr)

set_target_properties(typr PROPERTIES
    OUTPUT_NAME typr
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    CXX_VISIBILITY_PRESET hidden
    C_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    POSITION_INDEPENDENT_CODE ON
)

if(WIN32 AND BUILD_SHARED_LIBS)
    set_target_properties(typr PROPERTIES PREFIX "")
endif()

if(BUILD_SHARED_LIBS)
    target_compile_definitions(typr PRIVATE TYPR_BUILDING_DLL)
else()
    target_compile_definitions(typr PUBLIC TYPR_STATIC)
endif()

if(TYPR_ENABLE_SQLITE)
    target_compile_definitions(typr PRIVATE TYPR_ENABLE_SQLITE=1)
    target_link_libraries(typr PRIVATE sqlite3)
endif()

target_include_directories(typr
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(MSVC)
    target_compile_options(typr PRIVATE /W4 /wd4267 /wd4244 $<$<CONFIG:Release>:/Gy /Gw>)
    target_link_options(typr PRIVATE $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)
    if(TYPR_NO_EXCEPTIONS)
        target_compile_options(typr PRIVATE /EHs-c- /GR-)
        target_compile_definitions(typr PUBLIC _HAS_EXCEPTIONS=0)
    endif()
else()
    target_compile_options(typr PRIVATE -Wall -Wextra -Wpedantic $<$<CONFIG:Release>:-ffunction-sections -fdata-sections>)
    if(MINGW OR (UNIX AND NOT APPLE AND NOT EMSCRIPTEN))
        target_link_options(typr PRIVATE $<$<CONFIG:Release>:-Wl,--gc-sections -s>)
    elseif(WIN32)
        target_link_options(typr PRIVATE $<$<CONFIG:Release>:-Wl,/OPT:REF,/OPT:ICF>)
    elseif(APPLE)
        target_link_options(typr PRIVATE $<$<CONFIG:Release>:-Wl,-dead_strip>)
    endif()
    if(TYPR_NO_EXCEPTIONS)
        target_compile_options(typr PRIVATE -fno-exceptions -fno-rtti)
        if(WIN32)
            target_compile_definitions(typr PUBLIC _HAS_EXCEPTIONS=0)
        endif()
    endif()
endif()

# ---- Install ----
install(TARGETS typr
    EXPORT typrTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES
    ${PROJECT_SOURCE_DIR}/include/typr.hpp
    ${PROJECT_SOURCE_DIR}/include/typr.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/typr/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/typr
    FILES_MATCHING
        PATTERN "*.hpp"
        PATTERN "*.h"
)

install(FILES
    ${PROJECT_BINARY_DIR}/include/typr/version.hpp
    ${PROJECT_BINARY_DIR}/include/typr/version.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/typr
)

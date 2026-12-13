cmake_minimum_required(VERSION 3.25)

# ---- Version from root git tag ----
execute_process(
    COMMAND git describe --tags --abbrev=0
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE TYPR_GIT_TAG
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

if(TYPR_GIT_TAG MATCHES "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
    set(TYPR_INIT_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
else()
    set(TYPR_INIT_VERSION "0.1.0")
endif()

execute_process(
    COMMAND git describe --tags --always --dirty
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE TYPR_GIT_DESCRIBE
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT TYPR_GIT_DESCRIBE)
    set(TYPR_GIT_DESCRIBE "v${TYPR_INIT_VERSION}")
endif()

# Must be set before project() for CMake 3.25+ compiler detection
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 23 CACHE STRING "")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(typr VERSION ${TYPR_INIT_VERSION} LANGUAGES C CXX)

if(MSVC)
    add_compile_options(/utf-8)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

message(STATUS "typr version: ${PROJECT_VERSION} (${TYPR_GIT_DESCRIBE})")

# ---- Build Options ----
if(EMSCRIPTEN)
    option(BUILD_SHARED_LIBS "Build libtypr as a shared library" OFF)
    option(TYPR_ENABLE_SQLITE "Build stripped SQLite3 content and repository backends" OFF)
    option(TYPR_BUILD_TUI "Build typr TUI executable" OFF)
    option(TYPR_BUILD_WASM "Build Emscripten WebAssembly bindings (typr.mjs + typr.wasm)" ON)
    option(TYPR_BUILD_TESTS "Build C++23 and C ABI unit tests" OFF)
else()
    option(BUILD_SHARED_LIBS "Build libtypr as a shared library" ON)
    option(TYPR_ENABLE_SQLITE "Build stripped SQLite3 content and repository backends" ON)
    option(TYPR_BUILD_TUI "Build typr TUI executable" ON)
    option(TYPR_BUILD_WASM "Build Emscripten WebAssembly bindings (typr.mjs + typr.wasm)" OFF)
    option(TYPR_BUILD_TESTS "Build C++23 and C ABI unit tests" ${PROJECT_IS_TOP_LEVEL})
endif()
option(TYPR_NO_EXCEPTIONS "Build libtypr with -fno-exceptions -fno-rtti" OFF)
option(TYPR_BUILD_EXAMPLES "Build example programs" OFF)
option(TYPR_DOWNLOAD_CONTENT_DB "Download content databases for TUI" ON)

if(TYPR_BUILD_TUI AND NOT TYPR_ENABLE_SQLITE)
    message(STATUS "TYPR_BUILD_TUI requires TYPR_ENABLE_SQLITE; enabling TYPR_ENABLE_SQLITE")
    set(TYPR_ENABLE_SQLITE ON CACHE BOOL "Build stripped SQLite3 content and repository backends" FORCE)
endif()

# ---- Unified Output Directories & RPATH ----
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

if(APPLE)
    set(CMAKE_INSTALL_RPATH "@loader_path/../${CMAKE_INSTALL_LIBDIR}")
elseif(UNIX)
    set(CMAKE_INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
endif()

# ---- External Dependencies ----
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Dependencies)

# ---- Components ----
add_subdirectory(src/typr)

if(TYPR_BUILD_TUI)
    add_subdirectory(src/tui)
endif()

if(TYPR_BUILD_WASM)
    add_subdirectory(src/wasm)
endif()

# ---- Tests ----
if(TYPR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ---- Examples ----
if(TYPR_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# ---- Documentation ----
if(TYPR_BUILD_DOCS)
    find_package(Doxygen REQUIRED)
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in
        ${CMAKE_CURRENT_BINARY_DIR}/docs/Doxyfile
        @ONLY
    )
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/docs)
    add_custom_target(docs ALL
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/docs/Doxyfile
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generate HTML API documentation"
    )
endif()

# ---- Installation & CMake Package Config ----
if(TYPR_ENABLE_SQLITE AND NOT BUILD_SHARED_LIBS)
    install(TARGETS sqlite3
        EXPORT typrTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )
endif()

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tools/content-db/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/typr/content-db
)

install(EXPORT typrTargets
    FILE typrTargets.cmake
    NAMESPACE typr::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/typr
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/typrConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/typrConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/typr
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/typrConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/typrConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/typrConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/typr
)

# ---- Packaging (CPack) ----
set(CPACK_PACKAGE_NAME "typr")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "C++23 typing engine with C ABI and terminal UI")
set(CPACK_PACKAGE_VENDOR "typr")
string(TOLOWER "${CMAKE_SYSTEM_NAME}" CPACK_SYSTEM_NAME)
set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-${CPACK_SYSTEM_NAME}")
set(CPACK_SOURCE_GENERATOR "TGZ;ZIP")
set(CPACK_GENERATOR "TGZ;ZIP")

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
endif()

include(CPack)

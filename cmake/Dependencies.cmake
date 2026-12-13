include(FetchContent)

# ---- SQLite3 (amalgamation, compiled statically with PIC for private embedding in libtypr) ----
set(TYPR_SQLITE_VERSION "v3.53.3" CACHE STRING "SQLite version string for display")

if(NOT TARGET sqlite3)
    FetchContent_Declare(
        sqlite3
        URL https://sqlite.org/2026/sqlite-amalgamation-3530300.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(sqlite3)

    add_library(sqlite3 STATIC "${sqlite3_SOURCE_DIR}/sqlite3.c")
    set_target_properties(sqlite3 PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        C_VISIBILITY_PRESET hidden
    )
    target_include_directories(sqlite3 PUBLIC
        $<BUILD_INTERFACE:${sqlite3_SOURCE_DIR}>
    )
    find_package(Threads REQUIRED)
    target_link_libraries(sqlite3 PRIVATE Threads::Threads)
    if(UNIX AND NOT APPLE)
        target_link_libraries(sqlite3 PRIVATE dl m)
    endif()
endif()

# ---- FTXUI (always built statically; only fetched when building the TUI) ----
set(TYPR_FTXUI_VERSION "v7.0.1" CACHE STRING "FTXUI version string for display")

if(TYPR_BUILD_TUI)
    FetchContent_Declare(
        FTXUI
        GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
        GIT_TAG        ${TYPR_FTXUI_VERSION}
        GIT_SHALLOW    TRUE
    )
    set(_saved_build_shared_libs "${BUILD_SHARED_LIBS}")
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(FTXUI_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(FTXUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(FTXUI_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(FTXUI)
    set(BUILD_SHARED_LIBS "${_saved_build_shared_libs}" CACHE BOOL "Build libtypr as a shared library" FORCE)
endif()

include(FetchContent)

# ---- SQLite3 (optional, stripped & hardened, compiled statically with PIC for libtypr) ----
set(TYPR_SQLITE_VERSION "v3.53.3" CACHE STRING "SQLite version string for display")

if(TYPR_ENABLE_SQLITE AND NOT TARGET sqlite3)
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
    target_compile_definitions(sqlite3 PRIVATE
        SQLITE_DQS=0
        SQLITE_DEFAULT_MEMSTATUS=0
        SQLITE_OMIT_AUTHORIZATION
        SQLITE_OMIT_BLOB_LITERAL
        SQLITE_OMIT_CAST
        SQLITE_OMIT_COMPLETE
        SQLITE_OMIT_DECLTYPE
        SQLITE_OMIT_DEPRECATED
        SQLITE_OMIT_EXPLAIN
        SQLITE_OMIT_FTS3
        SQLITE_OMIT_FTS5
        SQLITE_OMIT_GET_TABLE
        SQLITE_OMIT_INCRBLOB
        SQLITE_OMIT_INTROSPECTION_PRAGMAS
        SQLITE_OMIT_JSON
        SQLITE_OMIT_LIKE_OPTIMIZATION
        SQLITE_OMIT_LOAD_EXTENSION
        SQLITE_OMIT_LOCALTIME
        SQLITE_OMIT_POPEN
        SQLITE_OMIT_PROGRESS_CALLBACK
        SQLITE_OMIT_QUICKBALANCE
        SQLITE_OMIT_RTREE
        SQLITE_OMIT_SHARED_CACHE
        SQLITE_OMIT_TCL_VARIABLE
        SQLITE_OMIT_TRACE
        SQLITE_OMIT_TRUNCATE_OPTIMIZATION
        SQLITE_OMIT_UTF16
        SQLITE_OMIT_XFER_OPT
    )
    if(EMSCRIPTEN)
        target_compile_definitions(sqlite3 PRIVATE SQLITE_THREADSAFE=0)
    endif()
    if(MSVC)
        target_compile_options(sqlite3 PRIVATE $<$<CONFIG:Release>:/O1 /Gw /Gy>)
    else()
        target_compile_options(sqlite3 PRIVATE $<$<CONFIG:Release>:-Os -ffunction-sections -fdata-sections>)
    endif()
    target_include_directories(sqlite3 PUBLIC
        $<BUILD_INTERFACE:${sqlite3_SOURCE_DIR}>
    )
    find_package(Threads REQUIRED)
    target_link_libraries(sqlite3 PRIVATE Threads::Threads)
    if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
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

    # Enable function/data sections on FTXUI so unused widgets/components are stripped at link time
    foreach(_ftxui_tgt screen dom component)
        if(TARGET ${_ftxui_tgt})
            if(MSVC)
                target_compile_options(${_ftxui_tgt} PRIVATE $<$<CONFIG:Release>:/Gy /Gw>)
            else()
                target_compile_options(${_ftxui_tgt} PRIVATE $<$<CONFIG:Release>:-ffunction-sections -fdata-sections>)
            endif()
        endif()
    endforeach()
endif()

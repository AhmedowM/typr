include(FetchContent)

# ---- Glaze (header-only C++23 JSON, zero exceptions required) ----
set(TYPR_GLAZE_VERSION "v5.0.2" CACHE STRING "Glaze version tag")

if(NOT TARGET glaze::glaze)
    FetchContent_Declare(
        glaze
        GIT_REPOSITORY https://github.com/stephenberry/glaze.git
        GIT_TAG        ${TYPR_GLAZE_VERSION}
        GIT_SHALLOW    TRUE
    )
    set(glaze_ENABLE_SSL OFF CACHE BOOL "" FORCE)
    set(BUILD_TESTING_SAVED "${BUILD_TESTING}")
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(glaze)
    set(BUILD_TESTING "${BUILD_TESTING_SAVED}" CACHE BOOL "" FORCE)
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

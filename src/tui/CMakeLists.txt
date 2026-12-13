# ---- typr_tui (Terminal UI executable -> typr / typr.exe) ----

set(TYPR_VERSION "${TYPR_GIT_DESCRIBE}")
set(FTXUI_VERSION "${TYPR_FTXUI_VERSION}")
set(SQLITE_VERSION "${TYPR_SQLITE_VERSION}")

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp
    @ONLY
)

# ---- Content DB Download ----
file(STRINGS "${PROJECT_SOURCE_DIR}/content_version.txt" CONTENT_DB_VERSION)
set(TYPR_CONTENT_DB_REPO "AhmedowM/ctypr" CACHE STRING "GitHub repo hosting content DB releases")
set(CONTENT_DB_BASE_URL "https://github.com/${TYPR_CONTENT_DB_REPO}/releases/download/${CONTENT_DB_VERSION}")
set(CONTENT_DB_DIR "${PROJECT_BINARY_DIR}/content")

if(TYPR_DOWNLOAD_CONTENT_DB)
    file(MAKE_DIRECTORY "${CONTENT_DB_DIR}")

    if(NOT EXISTS "${CONTENT_DB_DIR}/sentences.db")
        message(STATUS "Downloading sentences.db...")
        file(DOWNLOAD "${CONTENT_DB_BASE_URL}/sentences.db" "${CONTENT_DB_DIR}/sentences.db"
            SHOW_PROGRESS STATUS sdb_status)
        list(GET sdb_status 0 sdb_code)
        if(NOT sdb_code EQUAL 0)
            message(FATAL_ERROR "Failed to download sentences.db: ${sdb_status}")
        endif()
    endif()

    if(NOT EXISTS "${CONTENT_DB_DIR}/words.db")
        message(STATUS "Downloading words.db...")
        file(DOWNLOAD "${CONTENT_DB_BASE_URL}/words.db" "${CONTENT_DB_DIR}/words.db"
            SHOW_PROGRESS STATUS wdb_status)
        list(GET wdb_status 0 wdb_code)
        if(NOT wdb_code EQUAL 0)
            message(FATAL_ERROR "Failed to download words.db: ${wdb_status}")
        endif()
    endif()

    message(STATUS "Content databases ready in ${CONTENT_DB_DIR}")
endif()

add_executable(typr_tui
    main.cpp
    app/ContentLocator.cpp
    app/Settings.cpp
    app/AppController.cpp
    ui/Theme.cpp
    ui/BigText.cpp
    ui/components/SettingsBar.cpp
    ui/components/WpmGraph.cpp
    ui/screens/TypingScreen.cpp
    ui/screens/ResultsScreen.cpp
    ui/screens/HistoryScreen.cpp
    ui/screens/StatsScreen.cpp
    ui/screens/SettingsScreen.cpp
    ui/screens/InfoScreen.cpp
    engine/EngineBridge.cpp
    engine/ContentSource.cpp
    storage/Storage.cpp
)

set_target_properties(typr_tui PROPERTIES
    OUTPUT_NAME typr
)

target_include_directories(typr_tui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(typr_tui PRIVATE
    ftxui::component
    typr::typr
)

if(WIN32)
    target_link_libraries(typr_tui PRIVATE urlmon)
endif()

target_compile_definitions(typr_tui PRIVATE
    TYPR_CONTENT_VERSION="${CONTENT_DB_VERSION}"
    TYPR_CONTENT_DB_REPO="${TYPR_CONTENT_DB_REPO}"
)

if(MSVC)
    target_compile_options(typr_tui PRIVATE $<$<CONFIG:Release>:/Gy /Gw>)
    target_link_options(typr_tui PRIVATE $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)
else()
    target_compile_options(typr_tui PRIVATE $<$<CONFIG:Release>:-ffunction-sections -fdata-sections>)
    if(APPLE)
        target_link_options(typr_tui PRIVATE $<$<CONFIG:Release>:-Wl,-dead_strip>)
    elseif(MINGW OR (UNIX AND NOT EMSCRIPTEN))
        target_link_options(typr_tui PRIVATE $<$<CONFIG:Release>:-Wl,--gc-sections -s>)
    elseif(WIN32)
        target_link_options(typr_tui PRIVATE $<$<CONFIG:Release>:-Wl,/OPT:REF,/OPT:ICF>)
    endif()
endif()

# ---- Install ----
install(TARGETS typr_tui
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(TYPR_DOWNLOAD_CONTENT_DB)
    install(FILES
        ${CONTENT_DB_DIR}/sentences.db
        ${CONTENT_DB_DIR}/words.db
        DESTINATION ${CMAKE_INSTALL_DATADIR}/typr/content
    )
endif()

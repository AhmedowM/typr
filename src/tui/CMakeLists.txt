# ---- typr_tui (Terminal UI executable -> typr / typr.exe) ----

set(TYPR_VERSION "${TYPR_GIT_DESCRIBE}")
set(FTXUI_VERSION "${TYPR_FTXUI_VERSION}")
set(GLAZE_VERSION "${TYPR_GLAZE_VERSION}")

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp
    @ONLY
)

set(TYPR_CONTENT_SRC_DIR "${PROJECT_SOURCE_DIR}/assets/content")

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

add_custom_command(TARGET typr_tui POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${TYPR_CONTENT_SRC_DIR}"
        "$<TARGET_FILE_DIR:typr_tui>/content"
    COMMENT "Copying JSON content packs to runtime content directory"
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

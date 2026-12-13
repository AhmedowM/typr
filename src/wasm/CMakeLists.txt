# ---- typr_wasm (Emscripten embind WebAssembly module -> typr.mjs + typr.wasm) ----

add_executable(typr_wasm bindings.cpp)
target_link_libraries(typr_wasm PRIVATE typr::typr)

set_target_properties(typr_wasm PROPERTIES
    OUTPUT_NAME typr
    SUFFIX ".mjs"
)

target_link_options(typr_wasm PRIVATE
    "-lembind"
    "-sMODULARIZE=1"
    "-sEXPORT_ES6=1"
    "-sEXPORT_NAME=createTyprModule"
    "-sENVIRONMENT=web,worker,node"
    "-sALLOW_MEMORY_GROWTH=1"
    "-Wl,--gc-sections"
)

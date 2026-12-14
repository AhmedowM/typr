# Docs.cmake -- Doxygen documentation target (enabled via TYPR_BUILD_DOCS=ON).
# Usage:
#   cmake -B build/docs -G Ninja -DTYPR_BUILD_DOCS=ON -DTYPR_BUILD_LIBRARIES=OFF -DTYPR_BUILD_TUI=OFF -DTYPR_BUILD_TESTS=OFF
#   cmake --build build/docs --target doc-check

function(typr_add_docs)
  find_package(Doxygen REQUIRED OPTIONAL_COMPONENTS dot)
  if(DOXYGEN_DOT_FOUND)
    set(DOXYGEN_HAVE_DOT YES)
  else()
    set(DOXYGEN_HAVE_DOT NO)
  endif()
  set(DOXYGEN_WARNING_LOG "${CMAKE_CURRENT_BINARY_DIR}/docs/doxygen-warnings.log")

  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in"
    "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
    @ONLY
  )

  doxygen_add_docs(doc CONFIG_FILE "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile" COMMENT "Generating Doxygen docs")
  if(TARGET doc)
    add_custom_target(doc_mkdir
      COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/docs/html"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/docs/xml"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/docs"
      COMMENT "Preparing docs output directory"
      VERBATIM
    )
    add_dependencies(doc doc_mkdir)

    add_custom_target(doc-check
      COMMAND ${CMAKE_COMMAND}
        -DHTML_INDEX="${CMAKE_CURRENT_BINARY_DIR}/docs/html/index.html"
        -DXML_INDEX="${CMAKE_CURRENT_BINARY_DIR}/docs/xml/index.xml"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckDocs.cmake"
      DEPENDS doc
      COMMENT "Checking generated documentation outputs"
      VERBATIM
    )
  endif()
endfunction()

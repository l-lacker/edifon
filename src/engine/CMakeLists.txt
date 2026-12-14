# The engine library: the DLL driver and what it needs.
file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
list(FILTER sources EXCLUDE REGEX "/host/|client|ipc|locate|protocol|ring")
add_library(edifon_engine STATIC ${sources})
target_include_directories(edifon_engine PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_compile_options(edifon_engine PRIVATE ${EDIFON_WARNINGS})
# version: GetFileVersionInfo for the DLLs' versions (Windows 2000 and later)
target_link_libraries(edifon_engine PUBLIC edifon_platform edifon_core version)

# tools/engines.manifest is compiled in, so that a program checks DLLs against the list it was built with.
set(_manifest "${CMAKE_SOURCE_DIR}/tools/engines.manifest")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_manifest}")
file(READ "${_manifest}" EDIFON_MANIFEST_TEXT)
set(_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(WRITE "${_generated}/engines_manifest.inc.tmp" "const char kManifestText[] = R\"edifon(${EDIFON_MANIFEST_TEXT})edifon\";\n")
file(COPY_FILE "${_generated}/engines_manifest.inc.tmp" "${_generated}/engines_manifest.inc" ONLY_IF_DIFFERENT)
target_include_directories(edifon_engine PRIVATE "${_generated}")


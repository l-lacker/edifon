# The engine library (core, protocol, client) and the engine host program edifon-engine.exe, which lives in host/.
file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")
list(FILTER sources EXCLUDE REGEX "/host/")
edifon_system_sources(sources)
add_library(edifon_engine STATIC ${sources})
target_include_directories(edifon_engine PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_compile_options(edifon_engine PRIVATE ${EDIFON_WARNINGS})
# version.dll and msi.dll are loaded at run time from the system folder (consent.h), not linked: a DLL of that name
# beside the program would otherwise be loaded at its start
target_link_libraries(edifon_engine PUBLIC edifon_platform edifon_core PRIVATE fluidsynth)

# tools/engines.manifest is compiled in, so that a program checks DLLs against the list it was built with.
set(_manifest "${CMAKE_SOURCE_DIR}/tools/engines.manifest")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_manifest}")
file(READ "${_manifest}" EDIFON_MANIFEST_TEXT)
set(_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(WRITE "${_generated}/engines_manifest.inc.tmp" "const char kManifestText[] = R\"edifon(${EDIFON_MANIFEST_TEXT})edifon\";\n")
file(COPY_FILE "${_generated}/engines_manifest.inc.tmp" "${_generated}/engines_manifest.inc" ONLY_IF_DIFFERENT)
target_include_directories(edifon_engine PRIVATE "${_generated}")

# The sound bank of plain MIDI tunes goes beside the programs (findSoundBank in synth_core.h).
file(GLOB _banks CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/soundfonts/*")
foreach(_bank IN LISTS _banks)
  get_filename_component(_name "${_bank}" NAME)
  configure_file("${_bank}" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/soundfonts/${_name}" COPYONLY)
endforeach()

# The host loads Windows DLLs: it is a Windows program everywhere. On Linux and macOS EDIFON_ENGINE_HOST names one that
# was built with MinGW (the mingw-i686-release preset), and it is put beside the programs.
if(NOT WIN32)
  set(EDIFON_ENGINE_HOST "" CACHE FILEPATH "edifon-engine.exe to put beside the programs")
  if(EDIFON_ENGINE_HOST)
    configure_file("${EDIFON_ENGINE_HOST}" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/edifon-engine.exe" COPYONLY)
  endif()
  return()
endif()

file(GLOB host_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/host/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/host/*.h")
enable_language(RC)
add_executable(edifon-engine ${host_sources} host/edifon-engine.rc)
# The resource compiler's own includes and the files a resource script names (manifest, icon) are not tracked as
# dependencies, so a new version number or manifest would leave the old one in the program: name them here.
set_source_files_properties(host/edifon-engine.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/core/version.h;${CMAKE_SOURCE_DIR}/src/core/version.rc;${CMAKE_CURRENT_SOURCE_DIR}/host/edifon-engine.exe.manifest;${CMAKE_SOURCE_DIR}/src/app/edifon.ico")
if(MSVC)
  # the manifest comes from the resource script, the same way for every compiler
  target_link_options(edifon-engine PRIVATE /MANIFEST:NO)
endif()
target_include_directories(edifon-engine PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_compile_options(edifon-engine PRIVATE ${EDIFON_WARNINGS})
target_link_libraries(edifon-engine PRIVATE edifon_engine edifon_core edifon_platform)
if(COMMAND edifon_compat_audit)
  edifon_compat_audit(edifon-engine)
endif()

# The programs that start hosts need the host program beside them when they run.
function(edifon_engine_dependants)
  foreach(t edifon_tests edifon-cli edifon)
    if(TARGET ${t})
      add_dependencies(${t} edifon-engine)
    endif()
  endforeach()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL edifon_engine_dependants)

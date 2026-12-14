# The programs of the build, and the compatibility audit as a test: ctest runs tools/compat/audit.py against the Windows XP SP3 and Windows 7 SP1
# export baselines on every program this build produces, and fails on any import those systems do not have.
#
# The list of programs comes from the build itself (every executable target), so a new program such as
# edifon-engine.exe is audited without a change here. When no Python is found, or the Python found has no pefile, the
# test is reported as skipped with the reason, never as passed.
#
# Python: the cache variable EDIFON_PYTHON if set (a path that does not exist means "none"), else the edifon-ref venv
# if it exists, else Python 3 on PATH.

function(_edifon_collect_executables dir out)
  set(found "")
  get_property(targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
  foreach(t IN LISTS targets)
    get_target_property(type "${t}" TYPE)
    get_target_property(imported "${t}" IMPORTED)
    if(type STREQUAL "EXECUTABLE" AND NOT imported)
      list(APPEND found "${t}")
    endif()
  endforeach()
  get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
  foreach(sub IN LISTS subdirs)
    _edifon_collect_executables("${sub}" below)
    list(APPEND found ${below})
  endforeach()
  set(${out} "${found}" PARENT_SCOPE)
endfunction()

# build/<preset>/programs.txt: one line per executable target, "name<TAB>path", for tools/dev/package.py.
function(edifon_write_program_list)
  _edifon_collect_executables("${CMAKE_SOURCE_DIR}" programs)
  set(content "")
  foreach(t IN LISTS programs)
    string(APPEND content "${t}\t$<TARGET_FILE:${t}>\n")
  endforeach()
  file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/programs.txt" CONTENT "${content}")
endfunction()

function(edifon_add_compat_audit_test)
  set(EDIFON_PYTHON "${EDIFON_PYTHON}" CACHE FILEPATH "Python 3 with pefile, for the compatibility audit test")
  set(python "")
  if(EDIFON_PYTHON)
    if(EXISTS "${EDIFON_PYTHON}")
      set(python "${EDIFON_PYTHON}")
    else()
      message(WARNING "EDIFON_PYTHON='${EDIFON_PYTHON}' does not exist; the compatibility audit test will be skipped")
    endif()
  else()
    set(venv "D:/GitHub/edifon-ref/tools/venv/Scripts/python.exe")
    if(EXISTS "${venv}")
      set(python "${venv}")
    else()
      find_package(Python3 COMPONENTS Interpreter QUIET)
      if(Python3_Interpreter_FOUND)
        set(python "${Python3_EXECUTABLE}")
      endif()
    endif()
  endif()

  _edifon_collect_executables("${CMAKE_SOURCE_DIR}" programs)
  set(files "")
  foreach(t IN LISTS programs)
    list(APPEND files "$<TARGET_FILE:${t}>")
  endforeach()
  list(JOIN programs ", " names)

  if(python)
    add_test(NAME compat-audit
      COMMAND "${python}" -I "${CMAKE_SOURCE_DIR}/tools/compat/audit.py" --baseline xp-sp3 --baseline win7-sp1 ${files}
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    message(STATUS "Compatibility audit test: ${names} with ${python}")
  else()
    add_test(NAME compat-audit
      COMMAND "${CMAKE_COMMAND}" -E echo "SKIPPED: no Python 3 found (set EDIFON_PYTHON to a python.exe with pefile); the compatibility audit did not run")
    message(STATUS "Compatibility audit test: no Python 3 found, the test will report itself as skipped")
  endif()
  # exit code 77 and the SKIPPED: line both come from audit.py when pefile is missing
  set_tests_properties(compat-audit PROPERTIES SKIP_RETURN_CODE 77 SKIP_REGULAR_EXPRESSION "SKIPPED:" LABELS compat)
endfunction()

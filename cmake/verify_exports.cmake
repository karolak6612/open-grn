# Verifies that the built export table (names + ordinals)
# matches the reference export table in cmake/original_exports.csv.
#
# Usage (script mode):
#   cmake -DGRANNY_CSV=<csv> -DGRANNY_DLL=<dll> -DGRANNY_READOBJ=<exe> -P verify_exports.cmake


if(NOT EXISTS "${GRANNY_CSV}")
  message(FATAL_ERROR "missing CSV: ${GRANNY_CSV}")
endif()
if(NOT EXISTS "${GRANNY_DLL}")
  message(FATAL_ERROR "missing DLL: ${GRANNY_DLL}")
endif()

execute_process(
  COMMAND "${GRANNY_READOBJ}" --coff-exports "${GRANNY_DLL}"
  OUTPUT_VARIABLE _readobj_out
  ERROR_VARIABLE _readobj_err
  RESULT_VARIABLE _readobj_rc)
if(NOT _readobj_rc EQUAL 0)
  message(FATAL_ERROR "llvm-readobj failed: ${_readobj_err}")
endif()

# Parse llvm-readobj output into expected {name -> ordinal} and actual maps.
file(READ "${GRANNY_CSV}" _csv)
string(REPLACE "\r\n" "\n" _csv "${_csv}")
string(REPLACE "\n" ";" _csv_lines "${_csv}")

set(_expected)
foreach(_line IN LISTS _csv_lines)
  if(NOT _line MATCHES "^_.*@[0-9]+,[0-9]+,[0-9]+$")
    continue()
  endif()
  string(REPLACE "," ";" _parts "${_line}")
  list(GET _parts 0 _name)
  list(GET _parts 1 _ord)
  set(_expected "${_name}" "${_ord}" ${_expected})
endforeach()

string(REPLACE "\r\n" "\n" _readobj_out "${_readobj_out}")
string(REPLACE "\n" ";" _ro_lines "${_readobj_out}")
set(_actual)
set(_cur_name "")
set(_cur_ord "")
foreach(_line IN LISTS _ro_lines)
  string(STRIP "${_line}" _line)
  if(_line MATCHES "^Ordinal: ([0-9]+)$")
    set(_cur_ord "${CMAKE_MATCH_1}")
  elseif(_line MATCHES "^Name: (.+)$")
    set(_cur_name "${CMAKE_MATCH_1}")
  elseif(_line MATCHES "^RVA:")
    if(_cur_name AND _cur_ord)
      set(_actual "${_cur_name}" "${_cur_ord}" ${_actual})
    endif()
    set(_cur_name "")
    set(_cur_ord "")
  endif()
endforeach()

if(NOT _actual STREQUAL _expected)
  message(FATAL_ERROR "Export table mismatch!\n"
    "expected ${_expected}\nactual   ${_actual}")
endif()

message(STATUS "granny: export table verified (${GRANNY_DLL})")

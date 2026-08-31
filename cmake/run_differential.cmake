# Differential test driver: executes probe against target library and verifies output.
#
# Usage (script mode):
#   cmake -DGRANNY_PROBE=<exe> -DGRANNY_ORIGINAL=<dll> -DGRANNY_REPLACEMENT=<dll>
#         -DGRANNY_OUTDIR=<dir> -P run_differential.cmake

if(NOT EXISTS "${GRANNY_PROBE}")
  message(FATAL_ERROR "missing probe: ${GRANNY_PROBE}")
endif()
if(NOT EXISTS "${GRANNY_ORIGINAL}")
  message(STATUS "reference library not present; differential test skipped")
  return()
endif()
if(NOT EXISTS "${GRANNY_REPLACEMENT}")
  message(FATAL_ERROR "missing replacement: ${GRANNY_REPLACEMENT}")
endif()

if(NOT DEFINED GRANNY_WORKDIR)
  get_filename_component(GRANNY_WORKDIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()

execute_process(
  COMMAND "${GRANNY_PROBE}" "${GRANNY_ORIGINAL}" ${GRANNY_ARGS}
  WORKING_DIRECTORY "${GRANNY_WORKDIR}"
  OUTPUT_VARIABLE _orig_out
  RESULT_VARIABLE _orig_rc)
execute_process(
  COMMAND "${GRANNY_PROBE}" "${GRANNY_REPLACEMENT}" ${GRANNY_ARGS}
  WORKING_DIRECTORY "${GRANNY_WORKDIR}"
  OUTPUT_VARIABLE _repl_out
  RESULT_VARIABLE _repl_rc)

if(NOT _orig_rc EQUAL 0)
  message(FATAL_ERROR "probe failed against reference library (rc=${_orig_rc})")
endif()
if(NOT _repl_rc EQUAL 0)
  message(FATAL_ERROR "probe failed against replacement library (rc=${_repl_rc})")
endif()

file(MAKE_DIRECTORY "${GRANNY_OUTDIR}")
file(WRITE "${GRANNY_OUTDIR}/original_output.txt" "${_orig_out}")
file(WRITE "${GRANNY_OUTDIR}/replacement_output.txt" "${_repl_out}")

# Normalize transient state flags
string(REGEX REPLACE
  "\\[2F\\]=[0-9]+ \\[30\\]=[0-9]+"
  "[2F]=X [30]=X"
  _orig_out "${_orig_out}")
string(REGEX REPLACE
  "\\[2F\\]=[0-9]+ \\[30\\]=[0-9]+"
  "[2F]=X [30]=X"
  _repl_out "${_repl_out}")

if(NOT _orig_out STREQUAL _repl_out)
  message(FATAL_ERROR "Differential mismatch between original and replacement!\n"
    "--- original ---\n${_orig_out}\n--- replacement ---\n${_repl_out}")
endif()

message(STATUS "differential: outputs match")

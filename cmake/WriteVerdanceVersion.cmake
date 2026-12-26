# Regenerate VerdanceVersion.hpp during builds. Run via cmake -P from VerdanceVersionHeader.
if (NOT DEFINED VERDANCE_SOURCE_DIR OR NOT DEFINED VERDANCE_VERSION_OVERRIDE_FILE OR NOT DEFINED VERDANCE_OUTPUT)
    message(FATAL_ERROR "WriteVerdanceVersion.cmake requires VERDANCE_SOURCE_DIR, VERDANCE_VERSION_OVERRIDE_FILE, and VERDANCE_OUTPUT")
endif ()

set(version "")
if (EXISTS "${VERDANCE_VERSION_OVERRIDE_FILE}")
    file(READ "${VERDANCE_VERSION_OVERRIDE_FILE}" version)
endif ()

if (version STREQUAL "")
    if (VERDANCE_GIT_EXECUTABLE AND EXISTS "${VERDANCE_GIT_EXECUTABLE}")
        # Only use git when the discovered worktree is this source tree, not a parent repository.
        execute_process(
                COMMAND "${VERDANCE_GIT_EXECUTABLE}" rev-parse --show-toplevel
                WORKING_DIRECTORY "${VERDANCE_SOURCE_DIR}"
                OUTPUT_VARIABLE git_toplevel
                OUTPUT_STRIP_TRAILING_WHITESPACE
                RESULT_VARIABLE toplevel_result
                ERROR_QUIET
        )
        if (toplevel_result EQUAL 0 AND NOT "${git_toplevel}" STREQUAL "")
            file(REAL_PATH "${VERDANCE_SOURCE_DIR}" source_real)
            file(REAL_PATH "${git_toplevel}" toplevel_real)
            if (source_real STREQUAL toplevel_real)
                execute_process(
                        COMMAND "${VERDANCE_GIT_EXECUTABLE}" describe --tags --always --dirty
                        WORKING_DIRECTORY "${VERDANCE_SOURCE_DIR}"
                        OUTPUT_VARIABLE describe_result_text
                        OUTPUT_STRIP_TRAILING_WHITESPACE
                        RESULT_VARIABLE describe_result
                        ERROR_QUIET
                )
                if (describe_result EQUAL 0 AND NOT "${describe_result_text}" STREQUAL "")
                    set(version "${describe_result_text}")
                endif ()
            endif ()
        endif ()
    endif ()
    if (version STREQUAL "")
        set(version "0.0.0-dev")
    endif ()
endif ()

string(REPLACE "\\" "\\\\" VERDANCE_VERSION_ESCAPED "${version}")
string(REPLACE "\"" "\\\"" VERDANCE_VERSION_ESCAPED "${VERDANCE_VERSION_ESCAPED}")
get_filename_component(output_dir "${VERDANCE_OUTPUT}" DIRECTORY)
file(MAKE_DIRECTORY "${output_dir}")
set(temporary "${VERDANCE_OUTPUT}.tmp")
configure_file("${VERDANCE_SOURCE_DIR}/cmake/VerdanceVersion.hpp.in" "${temporary}" @ONLY)
execute_process(
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${temporary}" "${VERDANCE_OUTPUT}"
        RESULT_VARIABLE copy_result
)
file(REMOVE "${temporary}")
if (NOT copy_result EQUAL 0)
    message(FATAL_ERROR "Failed to update ${VERDANCE_OUTPUT}")
endif ()

# Each invocation uses its own files, including when CTest runs in parallel.
string(RANDOM LENGTH 16 ALPHABET 0123456789abcdef run_id)
set(run_directory "${TEST_DIRECTORY}/${run_id}")
file(MAKE_DIRECTORY "${run_directory}")
set(database "${run_directory}/demo.db")

function(expect_success)
    execute_process(COMMAND ${ARGV} RESULT_VARIABLE result
        OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 15)
    if(NOT "${result}" STREQUAL "0")
        message(FATAL_ERROR "Command failed (${result}): ${output}${error}")
    endif()
    message(STATUS "${output}")
endfunction()

function(expect_failure)
    execute_process(COMMAND ${ARGV} RESULT_VARIABLE result
        OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 15)
    if(NOT "${result}" MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "Expected a controlled nonzero exit, got ${result}: ${output}${error}")
    endif()
endfunction()

expect_failure("${DEMO}" read "${database}")
if(EXISTS "${database}")
    message(FATAL_ERROR "Read created a missing database")
endif()
expect_success("${INITIALIZER}" "${database}" "${SQL_DIRECTORY}")
expect_success("${DEMO}" write "${database}")
expect_success("${DEMO}" read "${database}")
# Re-initialization must preserve actual records, not merely return success.
expect_success("${INITIALIZER}" "${database}" "${SQL_DIRECTORY}")
expect_success("${DEMO}" read "${database}")
expect_failure("${DEMO}" write "${database}")
expect_success("${DEMO}" read "${database}")
expect_failure("${DEMO}" invalid "${database}")
expect_failure("${INITIALIZER}" "${run_directory}/missing/demo.db" "${SQL_DIRECTORY}")
expect_failure("${INITIALIZER}" "${database}" "${run_directory}/missing-sql")
expect_success("${DEMO}" read "${database}")

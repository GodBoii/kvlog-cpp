cmake_minimum_required(VERSION 3.16)
# Every invocation reopens the log, just as it would in a shell.
set(db "${CMAKE_CURRENT_BINARY_DIR}/cli_scan_test.kvlog")
file(REMOVE "${db}")

function(check_cli expected_code expected_stdout command first_arg)
    # Quote the first argument so an intentionally empty prefix reaches the CLI.
    execute_process(COMMAND "${CLI}" "${db}" "${command}" "${first_arg}" ${ARGN}
                    RESULT_VARIABLE rc OUTPUT_VARIABLE output ERROR_VARIABLE error)
    string(REPLACE "\r\n" "\n" output "${output}")
    if(NOT "${rc}" STREQUAL "${expected_code}" OR NOT "${output}" STREQUAL "${expected_stdout}")
        message(FATAL_ERROR "${command} ${first_arg} ${ARGN}: exit=${rc}, output=[${output}], error=[${error}]")
    endif()
endfunction()

check_cli(0 "OK\n" put blue b)
check_cli(0 "OK\n" put apple old)
check_cli(0 "OK\n" put apricot a)
check_cli(0 "OK\n" put ap exact)
check_cli(0 "OK\n" put app z)
check_cli(0 "OK\n" put apple fresh)
check_cli(0 "DELETED\n" del app)

check_cli(0 "ap\texact\napple\tfresh\napricot\ta\n" prefix ap)
check_cli(0 "" prefix missing)
check_cli(0 "ap\texact\napple\tfresh\napricot\ta\nblue\tb\n" prefix "")
check_cli(0 "apple\tfresh\napricot\ta\n" scan apple apricot)
check_cli(0 "apple\tfresh\n" scan apple apple)
check_cli(0 "" scan aq ar)
check_cli(1 "" scan blue ap)
file(REMOVE "${db}")

include(Catch)

add_executable(clipclean_core_tests
    core/test_smoke.cpp)
target_link_libraries(clipclean_core_tests PRIVATE
    clipclean::core
    clipclean::pocketfft
    clipclean::ebur128
    Catch2::Catch2WithMain)
clipclean_set_warnings(clipclean_core_tests OFF)
catch_discover_tests(clipclean_core_tests)

add_test(NAME core_has_no_juce
    COMMAND ${CMAKE_COMMAND} -DCORE_DIR=${PROJECT_SOURCE_DIR}/core
            -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckCoreNoJuce.cmake)

add_test(NAME cli_version COMMAND clipclean-cli --version)
set_tests_properties(cli_version PROPERTIES
    PASS_REGULAR_EXPRESSION "^clipclean-cli ${PROJECT_VERSION} ")

add_test(NAME cli_no_args_is_usage_error COMMAND clipclean-cli)
set_tests_properties(cli_no_args_is_usage_error PROPERTIES WILL_FAIL ON)

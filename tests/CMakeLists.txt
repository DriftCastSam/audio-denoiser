include(Catch)

add_executable(clipclean_core_tests
    core/test_chain.cpp
    core/test_denoise.cpp
    core/test_eq.cpp
    core/test_normalize.cpp
    core/test_simple_ops.cpp
    core/test_smoke.cpp
    core/test_spotfix.cpp
    core/test_stft.cpp)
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

add_executable(make_fixture cli/make_fixture.cpp)
target_link_libraries(make_fixture PRIVATE clipclean_cli_io)

foreach(case analyze_json render render_without_noise_warns exit_codes batch layers noise_profile)
    add_test(NAME cli_${case}
        COMMAND ${CMAKE_COMMAND}
            -DCLI=$<TARGET_FILE:clipclean-cli>
            -DFIXTURE=$<TARGET_FILE:make_fixture>
            -DCHAIN=${CMAKE_CURRENT_SOURCE_DIR}/cli/denoise_chain.json
            -DLAYERS=${CMAKE_CURRENT_SOURCE_DIR}/cli/layers_chain.json
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli_work/${case}
            -DCASE=${case}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cli/CliTests.cmake)
endforeach()

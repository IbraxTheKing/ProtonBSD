find_path(DOCTEST_INCLUDE_DIR doctest/doctest.h)
if(NOT DOCTEST_INCLUDE_DIR)
    message(FATAL_ERROR "doctest was not found. Install it, or configure with -DBUILD_TESTING=OFF.")
endif()

add_executable(protonbsd_tests
    main.cpp
    Integration/CliTest.cpp
    Integration/FilesystemTest.cpp
    Integration/HardwareProbeTest.cpp
    Integration/LaunchTest.cpp
    Unit/ConfigurationTest.cpp
    Unit/DiagnosticsTest.cpp
    Unit/EventBusTest.cpp
    Unit/HardwareParsersTest.cpp
    Unit/ModulesTest.cpp
    Unit/VersionTest.cpp)
target_include_directories(protonbsd_tests SYSTEM PRIVATE "${DOCTEST_INCLUDE_DIR}")
target_link_libraries(protonbsd_tests PRIVATE protonbsd_cli)

foreach(suite version configuration events modules hardware-parsers diagnostics
              filesystem launch cli hardware-probe)
    add_test(NAME ${suite} COMMAND protonbsd_tests --test-suite=${suite} --no-skip)
    # An empty suite would otherwise pass, for example after a rename.
    set_tests_properties(${suite} PROPERTIES FAIL_REGULAR_EXPRESSION "test cases: +0 ")
endforeach()

add_test(NAME executable COMMAND protonbsd version)
set_tests_properties(executable PROPERTIES
    PASS_REGULAR_EXPRESSION "protonbsd ${PROTONBSD_VERSION}")

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME architecture COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/Architecture/check_layers.py" "${CMAKE_SOURCE_DIR}")
endif()

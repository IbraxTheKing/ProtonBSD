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
    Integration/ProcessTest.cpp
    Integration/WineBackendTest.cpp
    Unit/ConfigurationTest.cpp
    Unit/DiagnosticsTest.cpp
    Unit/EventBusTest.cpp
    Unit/HardwareParsersTest.cpp
    Unit/ModulesTest.cpp
    Unit/VersionTest.cpp)
target_include_directories(protonbsd_tests SYSTEM PRIVATE "${DOCTEST_INCLUDE_DIR}")
target_link_libraries(protonbsd_tests PRIVATE protonbsd_cli protonbsd_winebsd)

foreach(suite version configuration events modules hardware-parsers diagnostics
              filesystem launch cli hardware-probe process winebsd)
    add_test(NAME ${suite} COMMAND protonbsd_tests --test-suite=${suite} --no-skip)
    # An empty suite would otherwise pass, for example after a rename.
    set_tests_properties(${suite} PROPERTIES FAIL_REGULAR_EXPRESSION "test cases: +0 ")
endforeach()

# Tests with a real Wine. They need the programs built from Windows/probe.c with
# MinGW: probe64.exe, and probe32.exe for PROTONBSD_TEST_WINE_32.
set(PROTONBSD_TEST_WINE "" CACHE PATH "Wine to test with, such as /usr/local/wine-proton")
set(PROTONBSD_TEST_PROGRAMS "" CACHE PATH "Directory of probe64.exe and probe32.exe")
option(PROTONBSD_TEST_WINE_32 "Also test 32-bit programs" OFF)
option(PROTONBSD_TEST_WINE_DESKTOP "Also test windows (needs DISPLAY, xdotool) and sound" OFF)
if(PROTONBSD_TEST_WINE)
    add_executable(protonbsd_wine_tests main.cpp Compatibility/RealWineTest.cpp)
    target_include_directories(protonbsd_wine_tests SYSTEM PRIVATE "${DOCTEST_INCLUDE_DIR}")
    target_compile_definitions(protonbsd_wine_tests PRIVATE
        PROTONBSD_TEST_WINE="${PROTONBSD_TEST_WINE}"
        PROTONBSD_TEST_PROGRAMS="${PROTONBSD_TEST_PROGRAMS}")
    target_link_libraries(protonbsd_wine_tests PRIVATE protonbsd_application protonbsd_winebsd)
    set(suites real-wine)
    if(PROTONBSD_TEST_WINE_32)
        list(APPEND suites real-wine-32)
    endif()
    if(PROTONBSD_TEST_WINE_DESKTOP)
        list(APPEND suites real-wine-window real-wine-sound)
    endif()
    foreach(suite IN LISTS suites)
        add_test(NAME ${suite} COMMAND protonbsd_wine_tests --test-suite=${suite})
        set_tests_properties(${suite} PROPERTIES
            FAIL_REGULAR_EXPRESSION "test cases: +0 " TIMEOUT 600)
    endforeach()
endif()

add_test(NAME executable COMMAND protonbsd version)
set_tests_properties(executable PROPERTIES
    PASS_REGULAR_EXPRESSION "protonbsd ${PROTONBSD_VERSION}")

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME architecture COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/Architecture/check_layers.py" "${CMAKE_SOURCE_DIR}")
endif()

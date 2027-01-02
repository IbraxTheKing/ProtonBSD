cmake_minimum_required(VERSION 3.22)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Build/components.json" project_json)
string(JSON project_version GET "${project_json}" version)
project(ProtonBSD VERSION ${project_version} LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

option(PROTONBSD_WERROR "Treat compiler warnings as errors" OFF)
option(PROTONBSD_SANITIZE "Build with the address and undefined behaviour sanitizers" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

include(GNUInstallDirs)
include(CTest)
include(Build/cmake/Components.cmake)

find_package(Threads REQUIRED)

# Header-only dependencies, from the system packages.
find_path(TOMLPLUSPLUS_INCLUDE_DIR toml++/toml.hpp)
find_path(NLOHMANN_JSON_INCLUDE_DIR nlohmann/json.hpp)
foreach(dependency TOMLPLUSPLUS NLOHMANN_JSON)
    if(NOT ${dependency}_INCLUDE_DIR)
        message(FATAL_ERROR "${dependency} was not found. See README.md for the packages to install.")
    endif()
endforeach()

add_library(protonbsd_options INTERFACE)
target_include_directories(protonbsd_options INTERFACE "${CMAKE_SOURCE_DIR}")
target_include_directories(protonbsd_options SYSTEM INTERFACE
    "${TOMLPLUSPLUS_INCLUDE_DIR}" "${NLOHMANN_JSON_INCLUDE_DIR}")
target_compile_options(protonbsd_options INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wnon-virtual-dtor
    $<$<BOOL:${PROTONBSD_WERROR}>:-Werror>)
if(PROTONBSD_SANITIZE)
    target_compile_options(protonbsd_options INTERFACE
        -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_link_options(protonbsd_options INTERFACE -fsanitize=address,undefined)
endif()

# One library per tier. Each can be built alone: cmake --build <dir> --target <name>
add_library(protonbsd_core STATIC
    Core/Configuration/ConfigurationCodec.cpp
    Core/Configuration/Settings.cpp
    Core/Domain/Game.cpp
    Core/Domain/Identifier.cpp
    Core/Domain/Version.cpp
    Core/Events/EventBus.cpp
    Core/Modules/ModuleManifest.cpp
    Core/Modules/ModuleResolver.cpp)
target_link_libraries(protonbsd_core PUBLIC protonbsd_options)

add_library(protonbsd_application STATIC
    Application/GameManager/GameManager.cpp
    Application/LaunchManager/LaunchManager.cpp
    Application/RuntimeManager/RuntimeManager.cpp)
target_link_libraries(protonbsd_application PUBLIC protonbsd_core)

add_library(protonbsd_platform STATIC
    Platform/Filesystem/FileGameRepository.cpp
    Platform/Filesystem/FileLock.cpp
    Platform/Filesystem/Files.cpp
    Platform/Filesystem/ModuleDirectory.cpp
    Platform/Filesystem/Paths.cpp
    Platform/Filesystem/SessionLog.cpp
    Platform/Hardware/Parsers.cpp
    Platform/Process/ProcessSupervisor.cpp
    Platform/Process/TerminationWatcher.cpp)
if(CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")
    target_sources(protonbsd_platform PRIVATE Platform/FreeBSD/Hardware/FreeBsdHardwareProbe.cpp)
else()
    target_sources(protonbsd_platform PRIVATE Platform/Hardware/UnsupportedHardwareProbe.cpp)
endif()
target_compile_definitions(protonbsd_platform PRIVATE
    PROTONBSD_SYSCONFDIR="${CMAKE_INSTALL_FULL_SYSCONFDIR}"
    PROTONBSD_DATADIR="${CMAKE_INSTALL_FULL_DATADIR}")
target_link_libraries(protonbsd_platform PUBLIC protonbsd_core Threads::Threads)

add_library(protonbsd_winebsd STATIC
    Backends/WineBSD/WineBackend.cpp
    Backends/WineBSD/WineInstallation.cpp
    Backends/WineBSD/WinePrefix.cpp)
target_link_libraries(protonbsd_winebsd PUBLIC protonbsd_platform)

add_library(protonbsd_cli STATIC
    Tools/CLI/Arguments.cpp
    Tools/CLI/Cli.cpp
    Tools/Diagnostics/DiagnosticReport.cpp)
target_include_directories(protonbsd_cli PUBLIC "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(protonbsd_cli PUBLIC protonbsd_application protonbsd_platform)

add_executable(protonbsd Tools/CLI/main.cpp)
target_link_libraries(protonbsd PRIVATE protonbsd_cli protonbsd_winebsd)

install(TARGETS protonbsd RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES Build/components.json DESTINATION "${CMAKE_INSTALL_DATADIR}/protonbsd")

if(BUILD_TESTING)
    add_subdirectory(Tests)
endif()

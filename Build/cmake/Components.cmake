# Reads Build/components.json, the single source of every version number, and
# generates BuildInfo.hpp.
set(components_file "${CMAKE_SOURCE_DIR}/Build/components.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${components_file}")
file(READ "${components_file}" components_json)

string(JSON PROTONBSD_VERSION GET "${components_json}" version)
string(JSON PROTONBSD_COMPONENT_COUNT LENGTH "${components_json}" components)
set(PROTONBSD_COMPONENT_ROWS "")
math(EXPR last "${PROTONBSD_COMPONENT_COUNT} - 1")
foreach(index RANGE ${last})
    string(JSON id MEMBER "${components_json}" components ${index})
    string(JSON component_version GET "${components_json}" components "${id}")
    set("version_${id}" "${component_version}")
    string(APPEND PROTONBSD_COMPONENT_ROWS "    {\"${id}\", \"${component_version}\"},\n")
endforeach()

string(TOLOWER "${CMAKE_SYSTEM_NAME}" host_system)
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" host_processor)
if(host_processor STREQUAL "x86_64")
    set(host_processor "amd64")
endif()
set(PROTONBSD_HOST_PLATFORM "${host_system}-${host_processor}")

configure_file("${CMAKE_SOURCE_DIR}/Backends/WineBSD/module.json.in"
               "${CMAKE_BINARY_DIR}/generated/winebsd.json" @ONLY)
file(READ "${CMAKE_BINARY_DIR}/generated/winebsd.json" PROTONBSD_WINEBSD_MANIFEST)
configure_file("${CMAKE_SOURCE_DIR}/Build/cmake/BuildInfo.hpp.in"
               "${CMAKE_BINARY_DIR}/generated/BuildInfo.hpp" @ONLY)

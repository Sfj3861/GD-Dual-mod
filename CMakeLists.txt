cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(GDDual VERSION 0.2.0)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_library(${PROJECT_NAME} SHARED ${SOURCES})

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK. Set GEODE_SDK to your Geode SDK directory.")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# Keep the SDK version string aligned with the Geode v6.1.0 target in mod.json.
if (DEFINED GEODE_VERSION_FULL AND NOT GEODE_VERSION_FULL MATCHES "^v")
    set(GEODE_VERSION_FULL "v${GEODE_VERSION_FULL}")
endif()

setup_geode_mod(${PROJECT_NAME})

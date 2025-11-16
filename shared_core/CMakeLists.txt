cmake_minimum_required(VERSION 3.15)

# Use the project name from parent CMakeLists.txt
if(NOT DEFINED PROJECT_NAME_BASE)
    message(FATAL_ERROR "PROJECT_NAME_BASE must be defined by parent CMakeLists.txt")
endif()

project(${PROJECT_NAME_BASE}Core LANGUAGES CXX C)

# --- Standard Settings ---
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# For shared libraries, control symbol visibility
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# --- Output Directories ---
# Use project-wide directories defined in the root CMakeLists.txt
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BIN_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_LIB_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_LIB_DIR}")

# --- macOS Specific Settings ---
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum OS X deployment version")
    message(STATUS "Configuring SharedCore for macOS. Deployment Target: ${CMAKE_OSX_DEPLOYMENT_TARGET}")
endif()

# --- Source Files ---
# Automatically include all .cpp files in src/ that don't start with _
file(GLOB_RECURSE SHARED_CORE_SOURCES "src/*.cpp")
list(FILTER SHARED_CORE_SOURCES EXCLUDE REGEX "src/_.*\\.cpp$")

# --- Header Files ---
# Automatically include all .h files in include/ that don't start with _
file(GLOB_RECURSE SHARED_CORE_HEADERS "include/*.h")
list(FILTER SHARED_CORE_HEADERS EXCLUDE REGEX "include/_.*\\.h$")

# --- Library Definition ---
add_library(${PROJECT_NAME_BASE}Core SHARED ${SHARED_CORE_SOURCES})

# --- Symbol Export ---
include(GenerateExportHeader)

# Creates a header with macros for symbol visibility
generate_export_header(${PROJECT_NAME_BASE}Core
    BASE_NAME SHARED_CORE
    EXPORT_MACRO_NAME SHARED_CORE_EXPORT
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/shared_core/shared_core_export.h"
)

# Add the directory containing the generated export header
target_include_directories(${PROJECT_NAME_BASE}Core PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/include"
)

# And for consumers (PUBLIC)
target_include_directories(${PROJECT_NAME_BASE}Core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# --- RPATH Settings ---
if(APPLE)
    set(_rpath "@loader_path")
elseif(UNIX)
    set(_rpath "$ORIGIN")
else()
    set(_rpath "")
endif()

# --- Target Properties ---
set(SHARED_CORE_VERSION "1.0.0")

# Convert absolute paths to relative paths for PUBLIC_HEADER
set(PUBLIC_HEADER_LIST "")
foreach(HEADER ${SHARED_CORE_HEADERS})
    file(RELATIVE_PATH REL_HEADER ${CMAKE_CURRENT_SOURCE_DIR} ${HEADER})
    list(APPEND PUBLIC_HEADER_LIST ${REL_HEADER})
endforeach()

set_target_properties(${PROJECT_NAME_BASE}Core PROPERTIES
    PUBLIC_HEADER "${PUBLIC_HEADER_LIST}"
    INSTALL_RPATH "${_rpath}"
    MACOSX_RPATH TRUE
    BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_NAME_DIR "@loader_path"
    OUTPUT_NAME "${PROJECT_NAME_BASE_LOWER}_core"
)

# --- Include Directories ---
target_include_directories(${PROJECT_NAME_BASE}Core
    PUBLIC
    $<INSTALL_INTERFACE:include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# --- Default Build Type ---
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Default build type" FORCE)
    message(STATUS "Setting default CMAKE_BUILD_TYPE to Release.")
endif()

# --- Installation ---
include(GNUInstallDirs)
install(TARGETS ${PROJECT_NAME_BASE}Core
    EXPORT ${PROJECT_NAME_BASE}CoreTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT ${PROJECT_NAME_BASE}Core_Runtime
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT ${PROJECT_NAME_BASE}Core_Libraries
    PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/shared_core COMPONENT ${PROJECT_NAME_BASE}Core_Headers
)

# Install the generated export header
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/include/shared_core/shared_core_export.h"
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/shared_core COMPONENT ${PROJECT_NAME_BASE}Core_Headers
)

install(EXPORT ${PROJECT_NAME_BASE}CoreTargets
    FILE ${PROJECT_NAME_BASE}CoreTargets.cmake
    NAMESPACE ${PROJECT_NAME_LOWER}::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME_BASE}Core
    COMPONENT ${PROJECT_NAME_BASE}Core_Development
)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME_BASE}CoreConfigVersion.cmake"
    VERSION ${SHARED_CORE_VERSION}
    COMPATIBILITY AnyNewerVersion
)

# Create the Config.cmake file
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME_BASE}CoreConfig.cmake"
    "if(NOT TARGET ${PROJECT_NAME_LOWER}::${PROJECT_NAME_BASE}Core)
    include(\"\${CMAKE_CURRENT_LIST_DIR}/${PROJECT_NAME_BASE}CoreTargets.cmake\")
endif()
"
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME_BASE}CoreConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME_BASE}CoreConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME_BASE}Core
    COMPONENT ${PROJECT_NAME_BASE}Core_Development
)

message(STATUS "${PROJECT_NAME_BASE}Core configuration complete. Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "${PROJECT_NAME_BASE}Core shared library will be built in: ${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")

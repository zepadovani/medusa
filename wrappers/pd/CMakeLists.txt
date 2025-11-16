cmake_minimum_required(VERSION 3.18)
project(${PROJECT_NAME_BASE}_pd CXX)

# --- pd.cmake Integration ---
include(FetchContent)

# --- Try to find Pure Data locally first ---
if(NOT DEFINED PD_SOURCES_PATH)
    find_path(PD_HEADER_PATH m_pd.h
        HINTS
        "/usr/include/pd"
        "/usr/local/include/pd"
        "$ENV{HOME}/pd-src/src"
        "C:/Program Files/Pd/src"
        "C:/Program Files/Pd64/src"
        "/Applications/Pd.app/Contents/Resources/src"
    )

    if(PD_HEADER_PATH)
        get_filename_component(PD_SOURCES_PATH ${PD_HEADER_PATH} DIRECTORY)
        message(STATUS "Found local Pure Data source: ${PD_SOURCES_PATH}")
    else()
        message(STATUS "Pure Data source not found locally. Fetching from remote...")
        FetchContent_Declare(
            pd_source
            GIT_REPOSITORY https://github.com/pure-data/pure-data.git
            GIT_TAG 0.55-2
        )
        FetchContent_MakeAvailable(pd_source)
        set(PD_SOURCES_PATH "${pd_source_SOURCE_DIR}/src" CACHE PATH "Path to fetched Pure Data source" FORCE)
    endif()
endif()

# Set the path to the pd.cmake directory
set(PDCMAKE_DIR ${CMAKE_SOURCE_DIR}/thirdparty/pd.cmake CACHE PATH "Path to pd.cmake directory")
include(${PDCMAKE_DIR}/pd.cmake)

message(STATUS "Pure Data Wrapper CMakeLists.txt (${PROJECT_NAME_BASE} project):")
message(STATUS "  PD_LIBRARY: ${PD_LIBRARY}")
message(STATUS "  PD_INCLUDE_DIR: ${PD_INCLUDE_DIR}")
message(STATUS "  PD_EXTERNAL_SUFFIX: ${PD_EXTERNAL_SUFFIX}")

# --- Common Setup & Utility Definitions ---

# Define a single output directory for all externals
set(PD_EXTERNAL_OUTPUT_DIR "${PD_DIST_DIR}")
file(MAKE_DIRECTORY ${PD_EXTERNAL_OUTPUT_DIR})

# Define RPATH logic once
if(APPLE)
    set(_rpath "@loader_path")
elseif(UNIX)
    set(_rpath "$ORIGIN")
else()
    set(_rpath "")
endif()

# Check for utility sources once
set(PD_ARG_PARSER_SRC "${CMAKE_CURRENT_SOURCE_DIR}/utils/src/pd_arg_parser.cpp")
set(PD_ARG_PARSER_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/utils/include")
set(USE_PD_ARG_PARSER FALSE)

if(EXISTS "${PD_ARG_PARSER_SRC}" AND IS_DIRECTORY "${PD_ARG_PARSER_INCLUDE_DIR}")
    set(USE_PD_ARG_PARSER TRUE)
    message(STATUS "Found pd_arg_parser utility, will be linked where needed.")
endif()

# --- Reusable Function to Create a Pure Data External ---
#
# This function automates the creation of a PD external from a source file.
# It handles name conversion, target creation, linking, and property setting.
#
function(add_puredata_external SOURCE_FILE PD_EXT_NAME)
    # 1. The external name is passed directly into the function.

    # 2. Create a valid CMake target name from the correct external name
    string(REPLACE "~" "_tilde" CMAKE_TARGET_NAME_TEMP "${PD_EXT_NAME}")
    string(REPLACE "." "_" CMAKE_TARGET_NAME_BASE "${CMAKE_TARGET_NAME_TEMP}")
    set(CMAKE_TARGET_NAME "pd_${CMAKE_TARGET_NAME_BASE}")

    message(STATUS "--- Configuring PD External: ${PD_EXT_NAME} ---")
    message(STATUS "  Source: ${SOURCE_FILE}")
    message(STATUS "  CMake Target: ${CMAKE_TARGET_NAME}")

    # 3. Create the external target using the pd.cmake function
    pd_add_external(${PD_EXT_NAME} ${SOURCE_FILE} TARGET ${CMAKE_TARGET_NAME})

    # 4. Add common utility sources if they exist
    if(USE_PD_ARG_PARSER)
        target_sources(${CMAKE_TARGET_NAME} PRIVATE ${PD_ARG_PARSER_SRC})
        target_include_directories(${CMAKE_TARGET_NAME} PRIVATE ${PD_ARG_PARSER_INCLUDE_DIR})
    endif()

    # 5. Add common include directories
    target_include_directories(${CMAKE_TARGET_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/shared_core/include
    )

    # 6. Link against the core library
    if(TARGET ${PROJECT_NAME_BASE}Core)
        target_link_libraries(${CMAKE_TARGET_NAME} PRIVATE ${PROJECT_NAME_BASE}Core)
    else()
        message(WARNING "Target '${PROJECT_NAME_BASE}Core' not found. Cannot link ${CMAKE_TARGET_NAME}.")
    endif()

    # 7. Set output properties
    set_target_properties(${CMAKE_TARGET_NAME} PROPERTIES
        OUTPUT_NAME ${PD_EXT_NAME}
        INSTALL_RPATH "${_rpath}"
        BUILD_WITH_INSTALL_RPATH TRUE
        LIBRARY_OUTPUT_DIRECTORY "${PD_EXTERNAL_OUTPUT_DIR}"
    )

    # 8. Copy core libraries to wrapper distribution directory
    copy_core_libs_to_wrapper_dist(
        TARGET_NAME ${CMAKE_TARGET_NAME}
        DIST_DIR ${PD_EXTERNAL_OUTPUT_DIR}
    )

    message(STATUS "--- Finished configuring ${PD_EXT_NAME} ---")
endfunction()

# --- Automatic Discovery and Creation of PD Externals ---
# Find all potential source files in the src directory
file(GLOB PD_SOURCE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

# Loop through each found source file and create a target for it
foreach(SOURCE_FILE ${PD_SOURCE_FILES})
    get_filename_component(FILENAME ${SOURCE_FILE} NAME)

    # RULE: Ignore files starting with an underscore "_"
    if(NOT FILENAME MATCHES "^_.*")
        # Robustly extract the external name by removing the .cpp extension
        string(REGEX REPLACE "\\.cpp$" "" PD_EXT_NAME_FOR_TARGET ${FILENAME})

        # Call our helper function with the source file AND the correct external name
        add_puredata_external(${SOURCE_FILE} ${PD_EXT_NAME_FOR_TARGET})
    else()
        message(STATUS "Skipping test/dev file: ${FILENAME}")
    endif()
endforeach()

# --- Global Help Directory Copy ---
set(HELP_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/help")

if(IS_DIRECTORY "${HELP_SOURCE_DIR}" AND NOT TARGET pd_copy_all_help_files)
    add_custom_target(pd_copy_all_help_files ALL
        COMMENT "Preparing to copy entire help directory to ${PD_EXTERNAL_OUTPUT_DIR}"
    )

    # Copy the entire help directory structure to the output directory
    add_custom_command(
        TARGET pd_copy_all_help_files POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${HELP_SOURCE_DIR}" "${PD_EXTERNAL_OUTPUT_DIR}"
        COMMENT "Copying entire help directory structure from ${HELP_SOURCE_DIR} to ${PD_EXTERNAL_OUTPUT_DIR}"
        VERBATIM
    )

    message(STATUS "Configured global copy of entire help directory structure from ${HELP_SOURCE_DIR} to ${PD_EXTERNAL_OUTPUT_DIR}")
else()
    if(NOT IS_DIRECTORY "${HELP_SOURCE_DIR}")
        message(WARNING "Help directory not found: ${HELP_SOURCE_DIR}")
    endif()
endif()

message(STATUS "======== Finished Configuring PureData Wrappers ========")

cmake_minimum_required(VERSION 3.18)
project(rmsoverlap_pd_wrapper CXX)


set(PD_DIST_DIR "pd-objects" CACHE STRING "Directory for PD external distribution")

# --- pd.cmake Configuration ---

# Specify PD version, particularly for Windows, to guide pd.cmake's download logic.
# pd.cmake uses this to construct download URLs (e.g., for http://msp.ucsd.edu/Software/pd-${PD_VERSION}.msw.zip).
if(WIN32)
    set(PD_VERSION "0.55-2" CACHE STRING "Pure Data version for Windows")
    message(STATUS "PD_VERSION set to ${PD_VERSION} for Windows.")

    # --- Manual PD Download and Extraction for Windows ---
    set(PD_MSW_URL "http://msp.ucsd.edu/Software/pd-${PD_VERSION}.msw.zip")
    # Using CMAKE_BINARY_DIR for paths like build/tmp and build/pd_sdk
    set(PD_DOWNLOAD_TARGET_DIR "${CMAKE_BINARY_DIR}/tmp")
    set(PD_ZIP_FILE "${PD_DOWNLOAD_TARGET_DIR}/pd-${PD_VERSION}.msw.zip")
    set(PD_EXTRACT_TARGET_DIR "${CMAKE_BINARY_DIR}/pd_windows_binary")

    # Ensure target directories exist
    file(MAKE_DIRECTORY ${PD_DOWNLOAD_TARGET_DIR})
    file(MAKE_DIRECTORY ${PD_EXTRACT_TARGET_DIR})

    # Download PD only if the ZIP file doesn't exist
    if(NOT EXISTS "${PD_ZIP_FILE}")
        message(STATUS "Downloading Pure Data from ${PD_MSW_URL} to ${PD_ZIP_FILE}")
        file(DOWNLOAD ${PD_MSW_URL} ${PD_ZIP_FILE}
             SHOW_PROGRESS
             STATUS download_status
             TIMEOUT 300 # 5 minutes timeout
        )
        list(GET download_status 0 download_error_code)
        if(NOT download_error_code EQUAL 0)
            message(FATAL_ERROR "Failed to download Pure Data: ${download_status}")
        endif()
    else()
        message(STATUS "Pure Data ZIP already downloaded: ${PD_ZIP_FILE}")
    endif()

    # Extract PD only if not already extracted (check for a key directory)
    # The zip typically contains a top-level folder like "pd-0.55-2"
    set(PD_EXPECTED_EXTRACTED_FOLDER "${PD_EXTRACT_TARGET_DIR}/pd-${PD_VERSION}")
    set(PD_EXTRACT_CHECK_DIR "${PD_EXPECTED_EXTRACTED_FOLDER}/src") # Check for the 'src' dir

    if(NOT EXISTS "${PD_EXTRACT_CHECK_DIR}")
        message(STATUS "Extracting ${PD_ZIP_FILE} to ${PD_EXTRACT_TARGET_DIR}")
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E tar xf "${PD_ZIP_FILE}"
            WORKING_DIRECTORY ${PD_EXTRACT_TARGET_DIR} # Extracts into this directory
            RESULT_VARIABLE extract_result
            OUTPUT_VARIABLE extract_output # Capture output for debugging
            ERROR_VARIABLE extract_error   # Capture error for debugging
        )
        if(NOT extract_result EQUAL 0)
            message(FATAL_ERROR "Failed to extract Pure Data ZIP. Result: ${extract_result}\nOutput: ${extract_output}\nError: ${extract_error}")
        else()
            message(STATUS "Pure Data extracted successfully to ${PD_EXTRACT_TARGET_DIR}")
        endif()
    else()
        message(STATUS "Pure Data already extracted in ${PD_EXPECTED_EXTRACTED_FOLDER}")
    endif()

    # Set PD_INCLUDE_DIR and PDBINDIR for pd.cmake to use this version
    # These paths point into the extracted "pd-${PD_VERSION}" folder
    if(EXISTS "${PD_EXPECTED_EXTRACTED_FOLDER}/src" AND EXISTS "${PD_EXPECTED_EXTRACTED_FOLDER}/bin")
        set(PD_ROOT_DIR "${PD_EXPECTED_EXTRACTED_FOLDER}" CACHE PATH "Root directory of manually provided PD SDK" FORCE)
        set(PD_SOURCES_PATH "${PD_EXPECTED_EXTRACTED_FOLDER}/src" CACHE PATH "Path to PD sources (used by pd.cmake)" FORCE)
        set(PD_INCLUDE_DIR "${PD_EXPECTED_EXTRACTED_FOLDER}/src" CACHE PATH "Path to PD include directory" FORCE)
        set(PDBINDIR "${PD_EXPECTED_EXTRACTED_FOLDER}/bin" CACHE PATH "Path to PD bin directory (used by pd.cmake)" FORCE)
        set(PD_LIBRARY "${PDBINDIR}/pd.lib" CACHE FILEPATH "Path to pd.lib" FORCE)

        # Explicitly tell pd.cmake not to search system or download again
        set(PD_USE_SYSTEM OFF CACHE BOOL "Do not use system-installed Pd" FORCE)
        set(PD_DOWNLOAD OFF CACHE BOOL "Do not download Pd" FORCE)

        message(STATUS "Using manually downloaded/extracted PD:")
        message(STATUS "  PD_ROOT_DIR: ${PD_ROOT_DIR}")
        message(STATUS "  PD_SOURCES_PATH: ${PD_SOURCES_PATH}")
        message(STATUS "  PD_INCLUDE_DIR: ${PD_INCLUDE_DIR}")
        message(STATUS "  PDBINDIR: ${PDBINDIR}")
        message(STATUS "  PD_LIBRARY: ${PD_LIBRARY}")
        message(STATUS "  PD_USE_SYSTEM: ${PD_USE_SYSTEM}")
        message(STATUS "  PD_DOWNLOAD: ${PD_DOWNLOAD}")
    else()
        message(WARNING "Manually downloaded PD SDK not found at expected location: ${PD_EXPECTED_EXTRACTED_FOLDER}. pd.cmake might try to download it again or fail.")
    endif()
    # --- End of Manual PD Download and Extraction ---
endif()

# Set custom external suffixes for different platforms.
# These will be used by pd_add_external if set before including pd.cmake.
# This overrides pd.cmake's default suffixes if needed.
if(WIN32)
    set(PD_EXTERNAL_SUFFIX ".m_amd64" CACHE STRING "PD external suffix for Windows")
elseif(APPLE)
    # Using suffix from your previous configuration
    set(PD_EXTERNAL_SUFFIX ".darwin-fat-32.so" CACHE STRING "PD external suffix for macOS")
elseif(UNIX AND NOT APPLE) # Linux
    if (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64")
        set(PD_EXTERNAL_SUFFIX ".l_amd64" CACHE STRING "PD external suffix for Linux x86_64")
    else() # Assuming arm64 or other Linux architecture
        set(PD_EXTERNAL_SUFFIX ".l_arm64" CACHE STRING "PD external suffix for Linux arm64")
    endif()
endif()

if(DEFINED PD_EXTERNAL_SUFFIX)
    message(STATUS "Using custom PD_EXTERNAL_SUFFIX: ${PD_EXTERNAL_SUFFIX}")
else()
    message(STATUS "Using pd.cmake default PD_EXTERNAL_SUFFIX for this platform.")
endif()

# Set the path to the pd.cmake directory.
# Assumes pd.cmake submodule is at medusa/thirdparty/pd.cmake,
# and this CMakeLists.txt is in medusa/wrappers/pd/

# Ensure PD_USE_SYSTEM and PD_DOWNLOAD are set to OFF if not on Windows,
# to prevent pd.cmake from downloading if not desired (though our manual download is Windows-specific)
if(NOT WIN32)
    # For non-Windows, you might want to control this differently,
    # but if manual setup is preferred everywhere, these would be OFF.
    # For now, let's assume system PD is fine or handled by pd.cmake's defaults on other platforms.
    # If you had manual setup for other platforms, you'd set these to OFF there too.
endif()

set(PDCMAKE_DIR ../../thirdparty/pd.cmake CACHE PATH "Path to pd.cmake directory")
include(${PDCMAKE_DIR}/pd.cmake) # This was line 121 in your error log

message(STATUS "DEBUG: PD_LIBRARY after include(pd.cmake) = '${PD_LIBRARY}'")
message(STATUS "DEBUG: PD_INCLUDE_DIR after include(pd.cmake) = '${PD_INCLUDE_DIR}'")

# --- Build External ---

# Add the PD external source file.
# pd_add_external handles PD includes, linking, and uses PD_EXTERNAL_SUFFIX for naming.
# The first argument is the external's name as it should appear in PD (e.g., "rmsoverlap~").
# TARGET specifies the CMake target name.
pd_add_external(rmsoverlap~ src/rmsoverlap_pd.cpp
    TARGET rmsoverlap_tilde_pd # Explicit CMake target name
)

# --- Configure Output and Dependencies ---

# Set the output directory and suffix for the compiled external.
if(TARGET rmsoverlap_tilde_pd)
    if(DEFINED PD_EXTERNAL_SUFFIX)
        message(STATUS "Asserting SUFFIX for rmsoverlap_tilde_pd to ${PD_EXTERNAL_SUFFIX}")
        set_target_properties(rmsoverlap_tilde_pd PROPERTIES
            SUFFIX "${PD_EXTERNAL_SUFFIX}"
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../../dist/${PD_DIST_DIR}"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../../dist/${PD_DIST_DIR}"
        )
    else()
        # Fallback if PD_EXTERNAL_SUFFIX is not defined for some reason
        message(STATUS "PD_EXTERNAL_SUFFIX not defined. Setting default output directories for rmsoverlap_tilde_pd.")
        set_target_properties(rmsoverlap_tilde_pd PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../../dist/${PD_DIST_DIR}"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../../dist/${PD_DIST_DIR}"
        )
    endif()
else()
    message(WARNING "Target rmsoverlap_tilde_pd does not exist. Cannot set properties.")
endif()

# Link against the shared core library.
target_link_libraries(rmsoverlap_tilde_pd PRIVATE SharedCore)

# Add include directory for the shared_core library.
# pd.cmake handles PD's own include directories.
target_include_directories(rmsoverlap_tilde_pd PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../../../shared_core/include" # Path relative to this CMakeLists.txt
)

# --- Copy Help Files ---
set(HELP_FILES_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/help")

if(EXISTS "${HELP_FILES_SOURCE_DIR}" AND IS_DIRECTORY "${HELP_FILES_SOURCE_DIR}")
    add_custom_command(
        TARGET rmsoverlap_tilde_pd POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${HELP_FILES_SOURCE_DIR}"
        "$<TARGET_FILE_DIR:rmsoverlap_tilde_pd>" # Copies to the external's output directory
        COMMENT "Copying help files to output directory"
        VERBATIM
    )
else()
    message(WARNING "Help directory not found, not copying help files: ${HELP_FILES_SOURCE_DIR}")
endif()

# Note: pd.cmake typically handles installation rules if its variable PD_INSTALL_LIBS is ON (default).
# The LIBRARY_OUTPUT_DIRECTORY setting above customizes the build tree location for development.

cmake_minimum_required(VERSION 3.15)
project(RMSoverlapSCWrapper CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# --- SuperCollider SDK ---
# This list will store the include directories for SuperCollider
set(SC_INCLUDE_DIRS_FINAL "")
set(SuperCollider_FOUND FALSE) # Initialize SuperCollider_FOUND

# 1. Try find_package
find_package(SuperCollider QUIET)
if(SuperCollider_FOUND AND DEFINED SuperCollider_INCLUDE_DIRS)
    message(STATUS "Found SuperCollider SDK via find_package. Using SuperCollider_INCLUDE_DIRS: ${SuperCollider_INCLUDE_DIRS}")
    set(SC_INCLUDE_DIRS_FINAL ${SuperCollider_INCLUDE_DIRS})
    # Ensure SuperCollider_FOUND is TRUE if find_package set it but we might have reset it
    set(SuperCollider_FOUND TRUE)
else()
    # If find_package set SuperCollider_FOUND but not SuperCollider_INCLUDE_DIRS, warn and unset.
    if(SuperCollider_FOUND AND NOT DEFINED SuperCollider_INCLUDE_DIRS)
        message(WARNING "find_package(SuperCollider) reported success but SuperCollider_INCLUDE_DIRS is not set. Treating as not found.")
        set(SuperCollider_FOUND FALSE)
    endif()
    message(STATUS "SuperCollider SDK not found via find_package or SuperCollider_INCLUDE_DIRS was not set. Checking ENV{SC_PATH} and cached SC_PATH_CONFIG.")
    
    # 2. Try ENV{SC_PATH}
    set(SC_PATH_FROM_ENV "$ENV{SC_PATH}")
    if(DEFINED ENV{SC_PATH} AND NOT SC_PATH_FROM_ENV STREQUAL "")
        message(STATUS "SC_PATH environment variable found: ${SC_PATH_FROM_ENV}")
        set(TRY_SC_PLUGIN_DIR "${SC_PATH_FROM_ENV}/include/plugin_interface")
        set(TRY_SC_COMMON_DIR "${SC_PATH_FROM_ENV}/include/common")

        if(EXISTS "${TRY_SC_PLUGIN_DIR}/SC_PlugIn.h" AND EXISTS "${TRY_SC_COMMON_DIR}/SC_Types.h")
            message(STATUS "Found SuperCollider headers via SC_PATH env var: ${TRY_SC_PLUGIN_DIR} and ${TRY_SC_COMMON_DIR}")
            set(SC_INCLUDE_DIRS_FINAL "${TRY_SC_PLUGIN_DIR}" "${TRY_SC_COMMON_DIR}")
            set(SuperCollider_FOUND TRUE)
        else()
            message(WARNING "SC_PATH environment variable (${SC_PATH_FROM_ENV}) provided, but SC_PlugIn.h or SC_Types.h not found in expected subdirectories (include/plugin_interface, include/common).")
        endif()
    endif()

    # 3. Try CMake cache variable SC_PATH_CONFIG (if still not found)
    if(NOT SuperCollider_FOUND)
        set(SC_PATH_CONFIG "/usr/include/SuperCollider" CACHE PATH "Path to SuperCollider base include directory (e.g., /usr/include/SuperCollider, or a path that has 'plugin_interface' and 'common' subdirectories).")
        message(STATUS "Using cached SC_PATH_CONFIG: ${SC_PATH_CONFIG}")

        # Attempt 1: SC_PATH_CONFIG has 'plugin_interface' and 'common' as direct subdirs
        set(TRY_SC_PLUGIN_DIR_CACHE1 "${SC_PATH_CONFIG}/plugin_interface")
        set(TRY_SC_COMMON_DIR_CACHE1 "${SC_PATH_CONFIG}/common")

        # Attempt 2: SC_PATH_CONFIG has 'SuperCollider/plugin_interface' and 'SuperCollider/common' as subdirs (e.g. SC_PATH_CONFIG is /usr/include)
        set(TRY_SC_PLUGIN_DIR_CACHE2 "${SC_PATH_CONFIG}/SuperCollider/plugin_interface")
        set(TRY_SC_COMMON_DIR_CACHE2 "${SC_PATH_CONFIG}/SuperCollider/common")
        
        if(EXISTS "${TRY_SC_PLUGIN_DIR_CACHE1}/SC_PlugIn.h" AND EXISTS "${TRY_SC_COMMON_DIR_CACHE1}/SC_Types.h")
            message(STATUS "Found SuperCollider headers via cached SC_PATH_CONFIG: ${TRY_SC_PLUGIN_DIR_CACHE1} and ${TRY_SC_COMMON_DIR_CACHE1}")
            set(SC_INCLUDE_DIRS_FINAL "${TRY_SC_PLUGIN_DIR_CACHE1}" "${TRY_SC_COMMON_DIR_CACHE1}")
            set(SuperCollider_FOUND TRUE)
        elseif(EXISTS "${TRY_SC_PLUGIN_DIR_CACHE2}/SC_PlugIn.h" AND EXISTS "${TRY_SC_COMMON_DIR_CACHE2}/SC_Types.h")
            message(STATUS "Found SuperCollider headers via cached SC_PATH_CONFIG in SuperCollider subdir: ${TRY_SC_PLUGIN_DIR_CACHE2} and ${TRY_SC_COMMON_DIR_CACHE2}")
            set(SC_INCLUDE_DIRS_FINAL "${TRY_SC_PLUGIN_DIR_CACHE2}" "${TRY_SC_COMMON_DIR_CACHE2}")
            set(SuperCollider_FOUND TRUE)
        else()
            message(WARNING "SC_PATH_CONFIG (${SC_PATH_CONFIG}) provided, but SC_PlugIn.h or SC_Types.h not found in expected subdirectories (e.g., plugin_interface & common, or SuperCollider/plugin_interface & SuperCollider/common).")
        endif()
    endif()
endif()

if(NOT SuperCollider_FOUND OR SC_INCLUDE_DIRS_FINAL STREQUAL "")
    message(FATAL_ERROR "Could not determine SuperCollider include directories. "
                        "Please ensure SuperCollider SDK is installed and discoverable by find_package(SuperCollider), "
                        "or set the SC_PATH environment variable correctly (pointing to the SC source/install root, e.g., /path/to/supercollider, which should contain include/plugin_interface and include/common), "
                        "or configure the SC_PATH_CONFIG CMake cache variable (e.g. /usr/include/SuperCollider, which should contain plugin_interface and common subdirs, or /usr/include if headers are in /usr/include/SuperCollider/...).")
endif()

# --- Output Directory ---
set(SC_UGEN_DIST_DIR "sc-ugens" CACHE STRING "Directory for SuperCollider UGen distribution")
# Base output directory for all SC related files, matching the example structure
set(SC_PROJECT_OUTPUT_DIR "${CMAKE_BINARY_DIR}/dist/sc-plugins") # PROJECT_NAME will be MedusaSC or similar

set(SC_CLASSES_OUTPUT_DIR "${SC_PROJECT_OUTPUT_DIR}/Classes")
set(SC_HELP_OUTPUT_DIR "${SC_PROJECT_OUTPUT_DIR}/HelpSource/Classes")
set(SC_PLUGIN_OUTPUT_DIR "${SC_PROJECT_OUTPUT_DIR}") # Plugins go to the root of the project output dir

file(MAKE_DIRECTORY ${SC_CLASSES_OUTPUT_DIR})
file(MAKE_DIRECTORY ${SC_HELP_OUTPUT_DIR})
file(MAKE_DIRECTORY ${SC_PLUGIN_OUTPUT_DIR})

# Option for Supernova build
option(MEDUSA_BUILD_SUPERNOVA "Build plugins for supernova server" ON)

# --- Glob for Source Files ---
file(GLOB SC_UGEN_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
message(STATUS "Found SC UGen sources: ${SC_UGEN_SOURCES}")

# --- Loop Through Sources and Build Each UGen ---
foreach(SOURCE_FILE ${SC_UGEN_SOURCES})
    get_filename_component(UGEN_FILENAME ${SOURCE_FILE} NAME_WE) # e.g., RMSoverlap
    set(CMAKE_TARGET_NAME "sc_${UGEN_FILENAME}") # e.g., sc_RMSoverlap
    set(CMAKE_TARGET_NAME_SCSYNTH "sc_${UGEN_FILENAME}_scsynth")
    set(CMAKE_TARGET_NAME_SUPERNOVA "sc_${UGEN_FILENAME}_supernova")

    message(STATUS "Configuring SC UGen: ${UGEN_FILENAME} from source ${SOURCE_FILE}")

    # --- scsynth target ---
    add_library(${CMAKE_TARGET_NAME_SCSYNTH} MODULE ${SOURCE_FILE})
    target_compile_definitions(${CMAKE_TARGET_NAME_SCSYNTH} PRIVATE SCSYNTH)
    target_include_directories(${CMAKE_TARGET_NAME_SCSYNTH} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/../../../shared_core/include" # SharedCore
        ${SC_INCLUDE_DIRS_FINAL}
    )
    if(TARGET SharedCore)
        target_link_libraries(${CMAKE_TARGET_NAME_SCSYNTH} PRIVATE SharedCore)
    endif()
    set_target_properties(${CMAKE_TARGET_NAME_SCSYNTH} PROPERTIES
        OUTPUT_NAME "${UGEN_FILENAME}_scsynth" # e.g., RMSoverlap_scsynth
        LIBRARY_OUTPUT_DIRECTORY "${SC_PLUGIN_OUTPUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY "${SC_PLUGIN_OUTPUT_DIR}"
    )

    # --- supernova target (if option is ON) ---
    if(MEDUSA_BUILD_SUPERNOVA)
        add_library(${CMAKE_TARGET_NAME_SUPERNOVA} MODULE ${SOURCE_FILE})
        target_compile_definitions(${CMAKE_TARGET_NAME_SUPERNOVA} PRIVATE SUPERNOVA SCSYNTH)
        # SCSYNTH is also defined for supernova builds as supernova is mostly a superset
        target_include_directories(${CMAKE_TARGET_NAME_SUPERNOVA} PRIVATE
            "${CMAKE_CURRENT_LIST_DIR}/../../../shared_core/include" # SharedCore
            ${SC_INCLUDE_DIRS_FINAL}
        )
        if(TARGET SharedCore)
            target_link_libraries(${CMAKE_TARGET_NAME_SUPERNOVA} PRIVATE SharedCore)
        endif()
        set_target_properties(${CMAKE_TARGET_NAME_SUPERNOVA} PROPERTIES
            OUTPUT_NAME "${UGEN_FILENAME}_supernova" # e.g., RMSoverlap_supernova
            LIBRARY_OUTPUT_DIRECTORY "${SC_PLUGIN_OUTPUT_DIR}"
            RUNTIME_OUTPUT_DIRECTORY "${SC_PLUGIN_OUTPUT_DIR}"
        )
    endif()

    # --- Common post-build steps for copying .sc and .schelp files ---
    # These commands are associated with the scsynth target, but will effectively run once per UGen.
    # If supernova is also built, these files don't need to be copied again.

    set(SC_CLASS_FILE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/${UGEN_FILENAME}.sc")
    set(SC_HELP_FILE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/schelp/${UGEN_FILENAME}.schelp")

    if(EXISTS "${SC_CLASS_FILE_SOURCE}")
        add_custom_command(
            TARGET ${CMAKE_TARGET_NAME_SCSYNTH} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy
                "${SC_CLASS_FILE_SOURCE}"
                "${SC_CLASSES_OUTPUT_DIR}/${UGEN_FILENAME}.sc"
            COMMENT "Copying SC class definition ${UGEN_FILENAME}.sc to ${SC_CLASSES_OUTPUT_DIR}"
        )
    else()
        message(WARNING "SC class definition file not found: ${SC_CLASS_FILE_SOURCE}")
    endif()

    if(EXISTS "${SC_HELP_FILE_SOURCE}")
        add_custom_command(
            TARGET ${CMAKE_TARGET_NAME_SCSYNTH} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy
                "${SC_HELP_FILE_SOURCE}"
                "${SC_HELP_OUTPUT_DIR}/${UGEN_FILENAME}.schelp"
            COMMENT "Copying SC help file ${UGEN_FILENAME}.schelp to ${SC_HELP_OUTPUT_DIR}"
        )
    else()
        message(STATUS "SC help file not found (optional): ${SC_HELP_FILE_SOURCE}")
    endif()

endforeach()

message(STATUS "SuperCollider UGen wrapper build configuration complete.")

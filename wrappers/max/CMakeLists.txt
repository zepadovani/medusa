cmake_minimum_required(VERSION 3.15)

# =============================================================================
# Max/MSP Wrapper for ${PROJECT_NAME_BASE}
# Builds Max externals (.mxo bundles) from source files
# =============================================================================

if(NOT (WIN32 OR APPLE))
    message(WARNING "Max external building is only supported on Windows and macOS. Skipping Max wrapper.")
    return()
endif()

# =============================================================================
# Max SDK Path Detection
# =============================================================================

# Try multiple sources in order of priority:
# 1. CMake variable/cache (MAX_SDK_PATH)
# 2. Environment variable (MAX_SDK_PATH)
# 3. Local submodule (../../thirdparty/max-sdk-base)
# 4. System installation paths

if(MAX_SDK_PATH)
    # Already set via -D flag or cache
    file(TO_CMAKE_PATH "${MAX_SDK_PATH}" MAX_SDK_PATH)
    message(STATUS "Using MAX_SDK_PATH from CMake variable: ${MAX_SDK_PATH}")
elseif(DEFINED ENV{MAX_SDK_PATH})
    # Environment variable
    set(MAX_SDK_PATH $ENV{MAX_SDK_PATH})
    message(STATUS "Using MAX_SDK_PATH from environment: ${MAX_SDK_PATH}")
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/max-sdk-base")
    # Local submodule
    set(MAX_SDK_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/max-sdk-base")
    message(STATUS "Using MAX_SDK_PATH from submodule: ${MAX_SDK_PATH}")
else()
    # Try system installation paths
    message(STATUS "Searching for Max SDK in system locations...")
    
    if(WIN32)
        # Windows: Check Documents and Program Files
        foreach(max_version "9" "8")
            if(NOT MAX_SDK_PATH AND EXISTS "$ENV{USERPROFILE}/Documents/Max ${max_version}/Packages/max-sdk")
                set(MAX_SDK_PATH "$ENV{USERPROFILE}/Documents/Max ${max_version}/Packages/max-sdk")
            elseif(NOT MAX_SDK_PATH AND EXISTS "$ENV{ProgramW6432}/Cycling '74/Max ${max_version}/resources/C74/max-sdk")
                set(MAX_SDK_PATH "$ENV{ProgramW6432}/Cycling '74/Max ${max_version}/resources/C74/max-sdk")
            elseif(NOT MAX_SDK_PATH AND EXISTS "$ENV{ProgramFiles}/Cycling '74/Max ${max_version}/resources/C74/max-sdk")
                set(MAX_SDK_PATH "$ENV{ProgramFiles}/Cycling '74/Max ${max_version}/resources/C74/max-sdk")
            endif()
        endforeach()
    elseif(APPLE)
        # macOS: Check standard locations
        if(EXISTS "/Applications/Max.app/Contents/Resources/C74/max-sdk")
            set(MAX_SDK_PATH "/Applications/Max.app/Contents/Resources/C74/max-sdk")
        else()
            foreach(max_version "9" "8")
                if(NOT MAX_SDK_PATH AND EXISTS "$ENV{HOME}/Documents/Max ${max_version}/Packages/max-sdk")
                    set(MAX_SDK_PATH "$ENV{HOME}/Documents/Max ${max_version}/Packages/max-sdk")
                endif()
            endforeach()
        endif()
    endif()
    
    if(MAX_SDK_PATH)
        message(STATUS "Found Max SDK in system location: ${MAX_SDK_PATH}")
    else()
        message(FATAL_ERROR "Max SDK not found. Please:\n"
                           "  1. Initialize submodule: git submodule update --init --recursive\n"
                           "  2. Set MAX_SDK_PATH environment variable\n"
                           "  3. Install Max SDK in standard location")
    endif()
endif()

# Normalize path and cache it
file(TO_CMAKE_PATH "${MAX_SDK_PATH}" MAX_SDK_PATH)
set(MAX_SDK_PATH ${MAX_SDK_PATH} CACHE PATH "Path to Max SDK" FORCE)

# Validate SDK structure
if(NOT EXISTS "${MAX_SDK_PATH}/c74support/max-includes")
    message(FATAL_ERROR "Invalid Max SDK at ${MAX_SDK_PATH}: missing c74support/max-includes")
endif()

message(STATUS "Max SDK configured: ${MAX_SDK_PATH}")

# =============================================================================
# Platform-Specific Configuration
# =============================================================================

if(WIN32)
    set(MAX_EXTERN_EXTENSION "mxe64")
    
    # Find required libraries
    find_library(MAX_API_LIBRARY
        NAMES MaxAPI MaxAPI.lib
        HINTS "${MAX_SDK_PATH}/c74support/max-includes/x64"
              "${MAX_SDK_PATH}/c74support/lib/x64"
        REQUIRED)
    
    find_library(MAX_AUDIO_LIBRARY
        NAMES MaxAudio MaxAudio.lib
        HINTS "${MAX_SDK_PATH}/c74support/msp-includes/x64"
              "${MAX_SDK_PATH}/c74support/lib/x64")
    
    find_library(JIT_LIBRARY
        NAMES jitlib jitlib.lib
        HINTS "${MAX_SDK_PATH}/c74support/jit-includes/x64"
              "${MAX_SDK_PATH}/c74support/lib/x64")
    
    message(STATUS "Found MaxAPI: ${MAX_API_LIBRARY}")
    if(MAX_AUDIO_LIBRARY)
        message(STATUS "Found MaxAudio: ${MAX_AUDIO_LIBRARY}")
    endif()
    if(JIT_LIBRARY)
        message(STATUS "Found Jitter: ${JIT_LIBRARY}")
    endif()
    
elseif(APPLE)
    set(MAX_EXTERN_EXTENSION "mxo")
    
    # Find Max frameworks for macOS
    find_library(MAX_API_FRAMEWORK MaxAPI
        HINTS "${MAX_SDK_PATH}/c74support/max-includes"
    )
    find_library(MAX_AUDIO_FRAMEWORK MaxAudioAPI
        HINTS "${MAX_SDK_PATH}/c74support/msp-includes"
    )
    
    if(MAX_API_FRAMEWORK)
        message(STATUS "Found MaxAPI Framework: ${MAX_API_FRAMEWORK}")
    else()
        message(FATAL_ERROR "MaxAPI framework not found in ${MAX_SDK_PATH}/c74support/max-includes")
    endif()
    
    if(MAX_AUDIO_FRAMEWORK)
        message(STATUS "Found MaxAudioAPI Framework: ${MAX_AUDIO_FRAMEWORK}")
    endif()
    
    # Verify Info.plist template exists
    set(MAX_INFO_PLIST_TEMPLATE "${MAX_SDK_PATH}/script/Info.plist.in")
    if(NOT EXISTS "${MAX_INFO_PLIST_TEMPLATE}")
        message(FATAL_ERROR "Info.plist template not found at ${MAX_INFO_PLIST_TEMPLATE}")
    endif()
endif()

# =============================================================================
# Helper Function: add_max_external
# Creates a Max external from a source file
# =============================================================================

function(add_max_external SOURCE_FILE)
    # Extract base name (e.g., "rmsoverlap~" from "rmsoverlap~.cpp")
    get_filename_component(EXTERNAL_NAME ${SOURCE_FILE} NAME_WE)
    
    # Create CMake-safe target name (replace ~ with _tilde)
    string(REPLACE "~" "_tilde" TARGET_NAME "max_${EXTERNAL_NAME}")
    
    message(STATUS "  Configuring Max external: ${EXTERNAL_NAME}")
    
    # Create MODULE library (shared library without lib prefix)
    add_library(${TARGET_NAME} MODULE ${SOURCE_FILE})
    
    # Link core library (using parametrized name)
    target_link_libraries(${TARGET_NAME} PRIVATE ${PROJECT_NAME_BASE}Core)
    
    # Include directories
    target_include_directories(${TARGET_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/shared_core/include
        "${MAX_SDK_PATH}/c74support/max-includes"
        "${MAX_SDK_PATH}/c74support/msp-includes"
        "${MAX_SDK_PATH}/c74support/jit-includes"
    )
    
    # Platform-specific linking
    if(WIN32)
        target_link_libraries(${TARGET_NAME} PRIVATE ${MAX_API_LIBRARY})
        if(MAX_AUDIO_LIBRARY)
            target_link_libraries(${TARGET_NAME} PRIVATE ${MAX_AUDIO_LIBRARY})
        endif()
        if(JIT_LIBRARY)
            target_link_libraries(${TARGET_NAME} PRIVATE ${JIT_LIBRARY})
        endif()
        
    elseif(APPLE)
        # Link against MaxAPI framework (required)
        if(MAX_API_FRAMEWORK)
            target_link_libraries(${TARGET_NAME} PRIVATE ${MAX_API_FRAMEWORK})
        endif()
        
        # For MSP externals (~), link MaxAudioAPI framework
        if(MAX_AUDIO_FRAMEWORK)
            target_link_libraries(${TARGET_NAME} PRIVATE ${MAX_AUDIO_FRAMEWORK})
        endif()
        
        # Link required system frameworks
        target_link_libraries(${TARGET_NAME} PRIVATE
            "-framework CoreFoundation"
            "-framework CoreServices"
            "-framework CoreAudio"
            "-framework AudioUnit"
        )
        
        # Bundle properties
        set_target_properties(${TARGET_NAME} PROPERTIES
            FRAMEWORK TRUE
            BUNDLE TRUE
            BUNDLE_EXTENSION "${MAX_EXTERN_EXTENSION}"
            MACOSX_BUNDLE_INFO_PLIST "${MAX_INFO_PLIST_TEMPLATE}"
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.cycling74.max.${EXTERNAL_NAME}"
            MACOSX_BUNDLE_BUNDLE_NAME "${EXTERNAL_NAME}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0"
            MACOSX_BUNDLE_BUNDLE_VERSION "1.0"
        )
    endif()
    
    # Output configuration
    set_target_properties(${TARGET_NAME} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${EXTERNAL_NAME}"
        SUFFIX ".${MAX_EXTERN_EXTENSION}"
        RUNTIME_OUTPUT_DIRECTORY "${MAX_DIST_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${MAX_DIST_DIR}"
        BUNDLE_OUTPUT_DIRECTORY "${MAX_DIST_DIR}"
    )
    
    # Copy help file if it exists
    set(HELP_FILE "${CMAKE_CURRENT_SOURCE_DIR}/help/${EXTERNAL_NAME}.maxhelp")
    if(EXISTS "${HELP_FILE}")
        set(HELP_DEST_DIR "${MAX_DIST_DIR}/help")
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${HELP_DEST_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy "${HELP_FILE}" "${HELP_DEST_DIR}/"
            COMMENT "Copying help file for ${EXTERNAL_NAME}"
        )
    endif()
    
    # Copy JSON file if it exists
    set(JSON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/json/${EXTERNAL_NAME}.json")
    if(EXISTS "${JSON_FILE}")
        set(JSON_DEST_DIR "${MAX_DIST_DIR}/json")
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${JSON_DEST_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy "${JSON_FILE}" "${JSON_DEST_DIR}/"
            COMMENT "Copying JSON metadata for ${EXTERNAL_NAME}"
        )
    endif()
    
    # Copy core library to dist directory after build
    copy_core_libs_to_wrapper_dist(TARGET_NAME ${TARGET_NAME} DIST_DIR "${MAX_DIST_DIR}")
    
endfunction()

# =============================================================================
# Discover and Build All Externals
# =============================================================================

file(GLOB MAX_SOURCES "src/*.c" "src/*.cpp")

if(NOT MAX_SOURCES)
    message(WARNING "No source files found in wrappers/max/src/")
    return()
endif()

message(STATUS "Building Max externals:")
foreach(SOURCE_FILE ${MAX_SOURCES})
    add_max_external(${SOURCE_FILE})
endforeach()

message(STATUS "Max wrapper configured successfully")

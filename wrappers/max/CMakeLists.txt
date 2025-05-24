cmake_minimum_required(VERSION 3.10)

# Try to find MAX_SDK_PATH from environment variable
if(NOT MAX_SDK_PATH)
    if(DEFINED ENV{MAX_SDK_PATH})
        set(MAX_SDK_PATH_TEMP $ENV{MAX_SDK_PATH})
        message(STATUS "Using MAX_SDK_PATH from environment variable: ${MAX_SDK_PATH_TEMP}")
    else()
        if(WIN32)
            # Check user's Documents folder for Max 9 and Max 8
            if(EXISTS "$ENV{USERPROFILE}/Documents/Max 9/Packages/max-sdk")
                set(MAX_SDK_PATH_TEMP "$ENV{USERPROFILE}/Documents/Max 9/Packages/max-sdk")
            elseif(EXISTS "$ENV{USERPROFILE}/Documents/Max 8/Packages/max-sdk")
                set(MAX_SDK_PATH_TEMP "$ENV{USERPROFILE}/Documents/Max 8/Packages/max-sdk")
            # Check Program Files for Max 9 and Max 8
            elseif(EXISTS "$ENV{ProgramW6432}/Cycling '74/Max 9/resources/C74/max-sdk")
                set(MAX_SDK_PATH_TEMP "$ENV{ProgramW6432}/Cycling '74/Max 9/resources/C74/max-sdk")
            elseif(EXISTS "$ENV{ProgramFiles}/Cycling '74/Max 9/resources/C74/max-sdk")
                set(MAX_SDK_PATH_TEMP "$ENV{ProgramFiles}/Cycling '74/Max 9/resources/C74/max-sdk")
            elseif(EXISTS "$ENV{ProgramW6432}/Cycling '74/Max 8/resources/C74/max-sdk")
                set(MAX_SDK_PATH_TEMP "$ENV{ProgramW6432}/Cycling '74/Max 8/resources/C74/max-sdk")
            elseif(EXISTS "$ENV{ProgramFiles}/Cycling '74/Max 8/resources/C74/max-sdk")
                set(MAX_SDK_PATH_TEMP "$ENV{ProgramFiles}/Cycling '74/Max 8/resources/C74/max-sdk")
            endif()
        elseif(APPLE)
            # Standard macOS location
            if(EXISTS "/Applications/Max.app/Contents/Resources/C74/max-sdk")
                set(MAX_SDK_PATH_TEMP "/Applications/Max.app/Contents/Resources/C74/max-sdk")
            # Check user's Documents folder for Max 9 and Max 8 on macOS
            elseif(EXISTS "$ENV{HOME}/Documents/Max 9/Packages/max-sdk")
                set(MAX_SDK_PATH_TEMP "$ENV{HOME}/Documents/Max 9/Packages/max-sdk")
            elseif(EXISTS "$ENV{HOME}/Documents/Max 8/Packages/max-sdk")
                set(MAX_SDK_PATH_TEMP "$ENV{HOME}/Documents/Max 8/Packages/max-sdk")
            endif()
        else()
        # Linux or other OS
            message(WARNING "Linux and other Operating Systems (i.e. not Windows or macOS) are not officially supported for Max SDK. Proceeding without setting MAX_SDK_PATH automatically. You may need to set it manually if building with Wine or a custom setup.")
        endif()

        # Fallback to a relative path if still not found
        if(NOT MAX_SDK_PATH_TEMP AND EXISTS "${CMAKE_SOURCE_DIR}/../../MaxSDK")
            set(MAX_SDK_PATH_TEMP "${CMAKE_SOURCE_DIR}/../../MaxSDK")
        endif()

        if(NOT MAX_SDK_PATH_TEMP)
            message(FATAL_ERROR "MAX_SDK_PATH could not be automatically determined. "
                                "Please set it via CMake variable (-DMAX_SDK_PATH=...), "
                                "environment variable, or ensure Max SDK is in a standard location.")
        else()
            message(STATUS "Automatically determined Max SDK Path: ${MAX_SDK_PATH_TEMP}")
        endif()
    endif()
    # Normalize the path and set the final MAX_SDK_PATH variable
    file(TO_CMAKE_PATH "${MAX_SDK_PATH_TEMP}" MAX_SDK_PATH)
else()
    # If MAX_SDK_PATH was set as a CMake variable, normalize it too
    file(TO_CMAKE_PATH "${MAX_SDK_PATH}" MAX_SDK_PATH_NORMALIZED)
    set(MAX_SDK_PATH ${MAX_SDK_PATH_NORMALIZED})
    message(STATUS "Using MAX_SDK_PATH from CMake variable or cache: ${MAX_SDK_PATH}")
endif()

# This message will show the final path being used
message(STATUS "Effective Max SDK Path: ${MAX_SDK_PATH}")

# Define MAX_SDK_BASE_SCRIPT_PATH
set(MAX_SDK_BASE_SCRIPT_PATH "${MAX_SDK_PATH}/source/max-sdk-base/script")

# Include Max SDK pre-target script ONCE for common setup.
# This script is expected to call project() (e.g., project(max)) and set up common configurations.
include(${MAX_SDK_BASE_SCRIPT_PATH}/max-pretarget.cmake)


set(OUT_DIST_DIR "${PROJECT_BINARY_DIR}/../..")

# Determine Max external bundle extension once
if(WIN32)
    set(MAX_EXTERN_BUNDLE_EXTENSION "mxe64")
elseif(APPLE)
    set(MAX_EXTERN_BUNDLE_EXTENSION "mxo")
else()
    # Fallback or error for other systems if necessary
    set(MAX_EXTERN_BUNDLE_EXTENSION "mxe")
    message(WARNING "Unsupported OS for Max external bundle extension, using .mxe as default.")
endif()

# Find Max SDK libraries once (these are already outside the loop in your original file)
if(WIN32)
    # For Windows, link against MaxAPI.lib, MaxAudio.lib, and jitlib.lib
    find_library(MAX_API_LIBRARY_PATH
        NAMES MaxAPI MaxAPI.lib
        HINTS
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/max-includes/x64"
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/max-includes/lib/x64"
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/lib/x64"
            "${MAX_SDK_PATH}/lib/x64"
        REQUIRED
    )

    find_library(MAX_AUDIO_LIBRARY_PATH
        NAMES MaxAudio MaxAudio.lib
        HINTS
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/msp-includes/x64"
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/msp-includes/lib/x64"
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/lib/x64"
            "${MAX_SDK_PATH}/lib/x64"
    )

    find_library(JIT_LIBRARY_PATH
        NAMES jitlib jitlib.lib
        HINTS
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/jit-includes/x64"
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/jit-includes/lib/x64"
            "${MAX_SDK_PATH}/source/max-sdk-base/c74support/lib/x64"
            "${MAX_SDK_PATH}/lib/x64"
    )

    if(MAX_API_LIBRARY_PATH)
        message(STATUS "Found MaxAPI Library: ${MAX_API_LIBRARY_PATH}")
    else()
        message(FATAL_ERROR "MaxAPI library not found. Searched in common Max SDK locations.")
    endif()

    if(MAX_AUDIO_LIBRARY_PATH)
        message(STATUS "Found MaxAudio Library: ${MAX_AUDIO_LIBRARY_PATH}")
    else()
        message(WARNING "MaxAudio library not found. This might be okay if your external doesn't use MSP features.")
    endif()

    if(JIT_LIBRARY_PATH)
        message(STATUS "Found Jitter Library: ${JIT_LIBRARY_PATH}")
    else()
        message(WARNING "Jitter library (jitlib) not found. This might be okay if your external doesn't use Jitter features.")
    endif()
endif()

# Glob for all source files in the src directory
file(GLOB MAX_SOURCE_FILES "src/*.c" "src/*.cpp")

if(NOT MAX_SOURCE_FILES)
    message(WARNING "No source files found in src/ to build Max externals.")
endif()

foreach(MAX_SOURCE_FILE ${MAX_SOURCE_FILES})
    get_filename_component(RAW_BASENAME ${MAX_SOURCE_FILE} NAME_WE) # e.g., "rmsoverlap~" or "myobject"
    string(REPLACE "~" "_tilde" TARGET_NAME_SUFFIX ${RAW_BASENAME})
    set(CURRENT_MAX_TARGET "max_${TARGET_NAME_SUFFIX}") # Create a unique CMake target name, e.g., max_rmsoverlap_tilde

    message(STATUS "Configuring Max external: ${RAW_BASENAME} (CMake Target: ${CURRENT_MAX_TARGET}) from source ${MAX_SOURCE_FILE}")

    add_library(${CURRENT_MAX_TARGET} MODULE ${MAX_SOURCE_FILE})

    # Link against the shared core library
    target_link_libraries(${CURRENT_MAX_TARGET} PRIVATE SharedCore)

    # Max SDK specific includes
    target_include_directories(${CURRENT_MAX_TARGET} PRIVATE
        ../../shared_core/include
        "${MAX_SDK_PATH}/source/max-sdk-base/c74support/max-includes"
        "${MAX_SDK_PATH}/source/max-sdk-base/c74support/msp-includes"
        "${MAX_SDK_PATH}/source/max-sdk-base/c74support/jit-includes"
    )

    # Link Max SDK libraries
    if(WIN32)
        if(MAX_API_LIBRARY_PATH)
            target_link_libraries(${CURRENT_MAX_TARGET} PRIVATE "${MAX_API_LIBRARY_PATH}")
        endif()
        if(MAX_AUDIO_LIBRARY_PATH)
            target_link_libraries(${CURRENT_MAX_TARGET} PRIVATE "${MAX_AUDIO_LIBRARY_PATH}")
        endif()
        if(JIT_LIBRARY_PATH)
            target_link_libraries(${CURRENT_MAX_TARGET} PRIVATE "${JIT_LIBRARY_PATH}")
        endif()
    elseif(APPLE)
        target_link_libraries(${CURRENT_MAX_TARGET} PRIVATE "-framework CoreFoundation -framework CoreServices")
    endif()

    # Manually apply naming convention and properties similar to max-posttarget.cmake
    set_target_properties(${CURRENT_MAX_TARGET} PROPERTIES
        PREFIX ""  # Max externals typically have no prefix (like 'lib')
        OUTPUT_NAME "${RAW_BASENAME}" # Desired output name, e.g., "rmsoverlap~"
        SUFFIX ".${MAX_EXTERN_BUNDLE_EXTENSION}"
        # Set the output directory for the compiled externals within the build tree
        RUNTIME_OUTPUT_DIRECTORY "${OUT_DIST_DIR}/max"
        LIBRARY_OUTPUT_DIRECTORY "${OUT_DIST_DIR}/max"
        BUNDLE_OUTPUT_DIRECTORY "${OUT_DIST_DIR}/max"
    )

    if(APPLE)
        set(DEFAULT_INFO_PLIST_PATH "${MAX_SDK_BASE_SCRIPT_PATH}/Info.plist.in")
        if(NOT EXISTS ${DEFAULT_INFO_PLIST_PATH})
            message(FATAL_ERROR "Default Info.plist for macOS not found at ${DEFAULT_INFO_PLIST_PATH}. This is required for bundling Max externals on macOS.")
        endif()
        set_target_properties(${CURRENT_MAX_TARGET} PROPERTIES
            FRAMEWORK TRUE
            BUNDLE TRUE
            BUNDLE_EXTENSION "${MAX_EXTERN_BUNDLE_EXTENSION}" # Should be "mxo"
            MACOSX_BUNDLE_INFO_PLIST "${DEFAULT_INFO_PLIST_PATH}"
            # You might want to customize these per external if needed
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.cycling74.max.${RAW_BASENAME}"
            MACOSX_BUNDLE_BUNDLE_NAME "${RAW_BASENAME}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0" # Or from a variable
            MACOSX_BUNDLE_BUNDLE_VERSION "1.0" # Or from a variable
        )
    endif()

    # Install rules for the current external
    install(TARGETS ${CURRENT_MAX_TARGET}
        BUNDLE DESTINATION "dist/max_medusa" # For cmake --install
        LIBRARY DESTINATION "dist/max_medusa" # For cmake --install
        RUNTIME DESTINATION "dist/max_medusa" # For cmake --install
        ARCHIVE DESTINATION "dist/max_medusa" # For cmake --install
    )

    # Help file handling
    set(MAX_HELP_FILE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/help/${RAW_BASENAME}.maxhelp")
    if(EXISTS "${MAX_HELP_FILE_PATH}")
        # 1. Copy to build directory for immediate availability after build
        set(LOCAL_HELP_DEST_DIR "${OUT_DIST_DIR}/max/help")
        file(MAKE_DIRECTORY ${LOCAL_HELP_DEST_DIR}) # Ensure the directory exists
        file(COPY "${MAX_HELP_FILE_PATH}" DESTINATION ${LOCAL_HELP_DEST_DIR})
        message(STATUS "Copied help file for ${RAW_BASENAME} to ${LOCAL_HELP_DEST_DIR}")

        # 2. Install rule for packaging/distribution (remains as is)
        install(FILES "${MAX_HELP_FILE_PATH}" DESTINATION "dist/max_medusa/help")
        message(STATUS "Configured install rule for help file ${RAW_BASENAME}: ${MAX_HELP_FILE_PATH}")
    else()
        message(STATUS "No help file found for ${RAW_BASENAME} at ${MAX_HELP_FILE_PATH}")
    endif()

endforeach()

message(STATUS "Max wrapper build configuration complete. Check messages above for individual externals.")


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

# Set the desired external name BEFORE including max-pretarget.cmake
#set(MAX_EXTERNAL_NAME rmsoverlap~)

# Include Max SDK pre-target script
# This script is expected to call project() and set up PROJECT_NAME
# It also sets a cached variable ${PROJECT_NAME}_EXTERN_OUTPUT_NAME
include(${MAX_SDK_BASE_SCRIPT_PATH}/max-pretarget.cmake)

# PROJECT_NAME is now set (likely to "max" based on the directory name "max")
# Override the SDK's default output name for this project.
# The variable name is constructed using the PROJECT_NAME defined by max-pretarget.cmake.
if(PROJECT_NAME)
    set(${PROJECT_NAME}_EXTERN_OUTPUT_NAME "rmsoverlap~" CACHE STRING "The name to give to the external output file/directory" FORCE)
else()
    message(WARNING "PROJECT_NAME is not defined after max-pretarget.cmake. Cannot set custom external output name.")
endif()

# Add the library using the PROJECT_NAME defined by max-pretarget.cmake (e.g., "max")
# The actual output filename will be handled by max-posttarget.cmake using the variable we just set.
add_library(${PROJECT_NAME} SHARED src/rmsoverlap~.cpp)

# Link against the shared core library
target_link_libraries(${PROJECT_NAME} PRIVATE SharedCore)
target_include_directories(${PROJECT_NAME} PRIVATE ../../shared_core/include)

# Max SDK specific includes and libraries
target_include_directories(${PROJECT_NAME} PRIVATE "${MAX_SDK_PATH}/source/max-sdk-base/c74support/max-includes")
target_include_directories(${PROJECT_NAME} PRIVATE "${MAX_SDK_PATH}/source/max-sdk-base/c74support/msp-includes")
target_include_directories(${PROJECT_NAME} PRIVATE "${MAX_SDK_PATH}/source/max-sdk-base/c74support/jit-includes")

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
        target_link_libraries(${PROJECT_NAME} PRIVATE "${MAX_API_LIBRARY_PATH}")
    else()
        message(FATAL_ERROR "MaxAPI library not found. Searched in common Max SDK locations.")
    endif()

    if(MAX_AUDIO_LIBRARY_PATH)
        message(STATUS "Found MaxAudio Library: ${MAX_AUDIO_LIBRARY_PATH}")
        target_link_libraries(${PROJECT_NAME} PRIVATE "${MAX_AUDIO_LIBRARY_PATH}")
    else()
        message(WARNING "MaxAudio library not found. This might be okay if your external doesn't use MSP features.")
    endif()

    if(JIT_LIBRARY_PATH)
        message(STATUS "Found Jitter Library: ${JIT_LIBRARY_PATH}")
        target_link_libraries(${PROJECT_NAME} PRIVATE "${JIT_LIBRARY_PATH}")
    else()
        message(WARNING "Jitter library (jitlib) not found. This might be okay if your external doesn't use Jitter features.")
    endif()

elseif(APPLE)
    # Link necessary frameworks for macOS
    target_link_libraries(${PROJECT_NAME} PRIVATE "-framework CoreFoundation -framework CoreServices")
endif()

# Include Max SDK post-target script
# This script will use the ${PROJECT_NAME}_EXTERN_OUTPUT_NAME variable we set.
include(${MAX_SDK_BASE_SCRIPT_PATH}/max-posttarget.cmake)

# Install rules
install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION "dist/max_medusa"
    LIBRARY DESTINATION "dist/max_medusa"
    RUNTIME DESTINATION "dist/max_medusa"
    ARCHIVE DESTINATION "dist/max_medusa"
)

# Help file installation
set(MAX_HELP_BUILD_DIR "${PROJECT_BINARY_DIR}/../../dist/max_medusa/help")
file(MAKE_DIRECTORY ${MAX_HELP_BUILD_DIR})

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/help/rmsoverlap~.maxhelp")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/help/rmsoverlap~.maxhelp" DESTINATION ${MAX_HELP_BUILD_DIR})
    install(FILES "${MAX_HELP_BUILD_DIR}/rmsoverlap~.maxhelp" DESTINATION "dist/max_medusa/help")
endif()

# Update the status message to reflect the name that should be used by the SDK
if(PROJECT_NAME AND DEFINED ${PROJECT_NAME}_EXTERN_OUTPUT_NAME)
    message(STATUS "Max external '${${PROJECT_NAME}_EXTERN_OUTPUT_NAME}' configured. Build it and place in Max search path.")
else()
    message(STATUS "Max external configured (default name). Build it and place in Max search path.")
endif()


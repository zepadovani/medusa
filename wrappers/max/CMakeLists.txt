cmake_minimum_required(VERSION 3.10)
project(RMSOverlapMax)

# Set C++ standard if needed, e.g., C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Define a variable for the Max SDK path
# Users might need to set this as a CMake variable or environment variable
# e.g., cmake -DMAX_SDK_PATH=/path/to/max-sdk ..
if(NOT MAX_SDK_PATH)
    # Prioritize the new submodule location
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/max-sdk")
        set(MAX_SDK_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/max-sdk")
    elseif(DEFINED ENV{MAX_SDK_PATH})
        set(MAX_SDK_PATH $ENV{MAX_SDK_PATH})
    else()
        # Attempt to guess common locations or fallback
        if(EXISTS "${CMAKE_SOURCE_DIR}/../../MaxSDK") # Common relative path in some setups
            set(MAX_SDK_PATH "${CMAKE_SOURCE_DIR}/../../MaxSDK")
        elseif(EXISTS "/Applications/Max.app/Contents/Resources/C74/max-sdk") # macOS default
            set(MAX_SDK_PATH "/Applications/Max.app/Contents/Resources/C74/max-sdk")
        elseif(EXISTS "/usr/local/max-sdk") # Possible Linux location
            set(MAX_SDK_PATH "/usr/local/max-sdk")
        else()
            message(FATAL_ERROR "MAX_SDK_PATH is not defined. Please set it via CMake variable (-DMAX_SDK_PATH=...), environment variable, or ensure it's in 'thirdparty/max-sdk'.")
        endif()
    endif()
endif()

message(STATUS "Using Max SDK Path: ${MAX_SDK_PATH}")

# Include directories for Max SDK
include_directories(
    "${MAX_SDK_PATH}/source/c74support/max-includes"
    "${MAX_SDK_PATH}/source/c74support/msp-includes"
)

# Link directories for Max SDK (though typically Max externals are self-contained or link system libs)
# This might be needed if the SDK has precompiled libraries you depend on, but often not for simple externals.
# link_directories("${MAX_SDK_PATH}/source/c74support/max-libs") # Example

# SharedCore is added via add_subdirectory in the root CMakeLists.txt
# The add_library(SharedCore STATIC IMPORTED) and set_property lines are removed
# as SharedCore should be a known target.

# Define the source files for the Max external
set(MAX_EXTERNAL_SOURCES
    src/rmsoverlap_max.cpp
)

# Add the executable (Max external is a shared library)
add_library(rmsoverlap_max SHARED ${MAX_EXTERNAL_SOURCES})

# Target name for the external (Max convention: objectname~)
set_target_properties(rmsoverlap_max PROPERTIES OUTPUT_NAME "rmsoverlap~")

# Set the output directory for the compiled external
set_target_properties(rmsoverlap_max PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/../../dist/max_medusa"
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/../../dist/max_medusa"
)

# Add include directory for SharedCore
target_include_directories(rmsoverlap_max PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../shared_core/include # Adjusted path
)

# Add link libraries
target_link_libraries(rmsoverlap_max PRIVATE SharedCore)

# Platform-specific settings
if(APPLE)
    set_target_properties(rmsoverlap_max PROPERTIES
        SUFFIX ".mxo" # Max external suffix for macOS
        BUNDLE TRUE
        BUNDLE_EXTENSION "mxo"
    )
    # Add necessary frameworks for macOS
    target_link_libraries(rmsoverlap_max PRIVATE "-framework CoreFoundation -framework CoreServices")
    # You might need to set MACOSX_BUNDLE_INFO_PLIST, MACOSX_BUNDLE_ICON_FILE etc.
    # For a simple audio external, this might not be strictly necessary initially.

    # Set install path for macOS (e.g., to a user's Max externals folder or a package folder)
    # Example: install to a folder inside build directory for packaging
    install(TARGETS rmsoverlap_max
        BUNDLE DESTINATION "dist/max_medusa"  # Changed destination
        LIBRARY DESTINATION "dist/max_medusa" # Changed destination
    )

elseif(WIN32)
    set_target_properties(rmsoverlap_max PROPERTIES SUFFIX ".mxe64") # For 64-bit Windows
    # set_target_properties(rmsoverlap_max PROPERTIES SUFFIX ".mxe") # For 32-bit Windows (older Max)
    install(TARGETS rmsoverlap_max LIBRARY DESTINATION "dist/max_medusa") # Changed destination
else() # Linux and other Unix-like
    set_target_properties(rmsoverlap_max PROPERTIES SUFFIX ".mxo") # Linux also uses .mxo now
    install(TARGETS rmsoverlap_max LIBRARY DESTINATION "dist/max_medusa") # Changed destination
endif()

# --- Optional: Help file installation ---
# Create a directory for the help file if you have one
# Help files will be copied to the build output directory, and then installed to dist/max_medusa/help
set(MAX_HELP_BUILD_DIR "${PROJECT_BINARY_DIR}/../../dist/max_medusa/help") # Output to help subdir in dist/max_medusa
file(MAKE_DIRECTORY ${MAX_HELP_BUILD_DIR})

# Configure and copy help file (if you have a template or a ready one)
# Example: configure_file(
#   "${CMAKE_CURRENT_SOURCE_DIR}/help/rmsoverlap~.maxhelp.in"
#   "${MAX_HELP_BUILD_DIR}/rmsoverlap~.maxhelp"
# )
# Or just copy if it doesn't need configuration:
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/help/rmsoverlap~.maxhelp")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/help/rmsoverlap~.maxhelp" DESTINATION ${MAX_HELP_BUILD_DIR})
    # The install command below will handle placing it correctly for packaging/installation
    install(FILES "${MAX_HELP_BUILD_DIR}/rmsoverlap~.maxhelp" DESTINATION "dist/max_medusa/help") # Changed destination
endif()

# --- Optional: Packaging ---
# You might want to create a top-level "package" folder that contains the external,
# help files, examples, etc., ready for distribution.
# This can be done with install commands directing files to a common prefix.

# Example: Install the entire "rmsoverlap~" folder (containing the .mxo and help) 
# to a location that Max might search, or for easy zipping.
# install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/rmsoverlap~ DESTINATION .)

message(STATUS "Max external 'rmsoverlap~' configured. Build it and place in Max search path.")


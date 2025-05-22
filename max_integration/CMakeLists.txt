cmake_minimum_required(VERSION 3.10)
project(RMSOverlapMax)

# Set C++ standard if needed, e.g., C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Define a variable for the Max SDK path
# Users might need to set this as a CMake variable or environment variable
# e.g., cmake -DMAX_SDK_PATH=/path/to/max-sdk ..
if(NOT MAX_SDK_PATH)
    if(DEFINED ENV{MAX_SDK_PATH})
        set(MAX_SDK_PATH $ENV{MAX_SDK_PATH})
    else()
        # Attempt to guess common locations or fallback
        if(EXISTS "${CMAKE_SOURCE_DIR}/../../MaxSDK") # Common relative path in some setups
            set(MAX_SDK_PATH "${CMAKE_SOURCE_DIR}/../../MaxSDK")
        elseif(EXISTS "${CMAKE_SOURCE_DIR}/../../../max-sdk") # Path from our reference_stuff
             set(MAX_SDK_PATH "${CMAKE_SOURCE_DIR}/../../../reference_stuff/guides_examples/Max/max-sdk")
        elseif(EXISTS "/Applications/Max.app/Contents/Resources/C74/max-sdk") # macOS default
            set(MAX_SDK_PATH "/Applications/Max.app/Contents/Resources/C74/max-sdk")
        elseif(EXISTS "/usr/local/max-sdk") # Possible Linux location
            set(MAX_SDK_PATH "/usr/local/max-sdk")
        else()
            message(FATAL_ERROR "MAX_SDK_PATH is not defined. Please set it via CMake variable (-DMAX_SDK_PATH=...), environment variable, or update CMakeLists.txt to point to your Max SDK location.")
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

# Add SharedCore library
# Assuming SharedCore is built by a parent CMakeLists.txt and provides a target SharedCore
# If SharedCore is in a subdirectory and built with add_subdirectory, CMake handles this.
# If it's a prebuilt library, you'd use find_library or specify the path directly.
# For this project structure, we go up one level to the main CMakeLists.txt context
add_library(SharedCore STATIC IMPORTED)
set_property(TARGET SharedCore PROPERTY IMPORTED_LOCATION ${CMAKE_BINARY_DIR}/../shared_core/libSharedCore.a)
# If SharedCore has public include directories, they should be associated with the target
# target_include_directories(SharedCore INTERFACE ../shared_core/include) # This would be in SharedCore's CMake

# Include directory for SharedCore (relative to this CMakeLists.txt)
include_directories(${CMAKE_SOURCE_DIR}/../../shared_core/include)


# Define the source files for the Max external
set(MAX_EXTERNAL_SOURCES
    src/rmsoverlap_max.cpp
)

# Add the executable (Max external is a shared library)
add_library(rmsoverlap_max SHARED ${MAX_EXTERNAL_SOURCES})

# Target name for the external (Max convention: objectname~)
set_target_properties(rmsoverlap_max PROPERTIES OUTPUT_NAME "rmsoverlap~")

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
        BUNDLE DESTINATION "rmsoverlap~/Contents/MacOS"
        LIBRARY DESTINATION "rmsoverlap~/Contents/MacOS"
    )

elseif(WIN32)
    set_target_properties(rmsoverlap_max PROPERTIES SUFFIX ".mxe64") # For 64-bit Windows
    # set_target_properties(rmsoverlap_max PROPERTIES SUFFIX ".mxe") # For 32-bit Windows (older Max)
    install(TARGETS rmsoverlap_max LIBRARY DESTINATION "rmsoverlap~")
else() # Linux and other Unix-like
    set_target_properties(rmsoverlap_max PROPERTIES SUFFIX ".mxo") # Linux also uses .mxo now
    install(TARGETS rmsoverlap_max LIBRARY DESTINATION "rmsoverlap~")
endif()

# --- Optional: Help file installation ---
# Create a directory for the help file if you have one
set(MAX_HELP_DIR ${CMAKE_CURRENT_BINARY_DIR}/help)
file(MAKE_DIRECTORY ${MAX_HELP_DIR})

# Configure and copy help file (if you have a template or a ready one)
# Example: configure_file(
#   "${CMAKE_CURRENT_SOURCE_DIR}/help/rmsoverlap~.maxhelp.in"
#   "${MAX_HELP_DIR}/rmsoverlap~.maxhelp"
# )
# Or just copy if it doesn't need configuration:
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/help/rmsoverlap~.maxhelp")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/help/rmsoverlap~.maxhelp" DESTINATION ${MAX_HELP_DIR})
    install(FILES "${MAX_HELP_DIR}/rmsoverlap~.maxhelp" DESTINATION "rmsoverlap~/help")
endif()

# --- Optional: Packaging --- 
# You might want to create a top-level "package" folder that contains the external,
# help files, examples, etc., ready for distribution.
# This can be done with install commands directing files to a common prefix.

# Example: Install the entire "rmsoverlap~" folder (containing the .mxo and help) 
# to a location that Max might search, or for easy zipping.
# install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/rmsoverlap~ DESTINATION .)

message(STATUS "Max external 'rmsoverlap~' configured. Build it and place in Max search path.")


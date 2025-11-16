cmake_minimum_required(VERSION 3.15)

# --- Project Name Configuration ---
# Set your project name here. This will be used for:
# - Library names (e.g., libYourProjectName.dylib)
# - Distribution directories (e.g., build/dist/yourprojectname-pd)
# - CMake targets and namespaces
set(PROJECT_NAME_BASE "medusa" CACHE STRING "Base name for the project")
string(TOLOWER ${PROJECT_NAME_BASE} PROJECT_NAME_BASE_LOWER)

project(${PROJECT_NAME_BASE} LANGUAGES CXX C)

# Generate compile_commands.json for IDEs like VSCode
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Build Options for Wrappers ---
option(BUILD_PD_WRAPPER "Build the Pure Data wrapper" ON)
option(BUILD_MAX_WRAPPER "Build the Max/MSP wrapper" OFF)
option(BUILD_SC_WRAPPER "Build the SuperCollider wrapper" OFF)
option(BUILD_PYTHON_WRAPPER "Build the Python wrapper" OFF)

# --- Testing (Optional) ---
option(BUILD_TESTS "Build tests for the project" OFF)

# --- Standard Settings ---
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
set(CMAKE_MACOSX_RPATH ON)
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)

# macOS specific settings
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum OS X deployment version")
if(APPLE)
    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
        set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Building for Apple Silicon (ARM64)")
    elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
        set(CMAKE_OSX_ARCHITECTURES "x86_64" CACHE STRING "Building for Intel (x86_64)")
    else()
        message(WARNING "Arquitetura do macOS não reconhecida: ${CMAKE_SYSTEM_PROCESSOR}")
    endif()
endif()

# --- Output Directories (Consistent for the whole project) ---
set(PROJECT_DIST_DIR ${CMAKE_BINARY_DIR}/dist)
set(PROJECT_LIB_DIR ${PROJECT_DIST_DIR}/lib)
set(PROJECT_BIN_DIR ${PROJECT_DIST_DIR}/bin)
set(PROJECT_TESTS_DIR ${PROJECT_DIST_DIR}/tests)

# Wrapper-specific distribution directories (using project name)
set(PD_DIST_DIR ${PROJECT_DIST_DIR}/${PROJECT_NAME_BASE_LOWER}-pd)
set(MAX_DIST_DIR ${PROJECT_DIST_DIR}/${PROJECT_NAME_BASE_LOWER}-max)
set(SC_DIST_DIR ${PROJECT_DIST_DIR}/${PROJECT_NAME_BASE_LOWER}-sc)
set(PYTHON_DIST_DIR ${PROJECT_DIST_DIR}/${PROJECT_NAME_BASE_LOWER}-python)

# Create the directories
file(MAKE_DIRECTORY ${PROJECT_DIST_DIR})
file(MAKE_DIRECTORY ${PROJECT_LIB_DIR})
file(MAKE_DIRECTORY ${PROJECT_BIN_DIR})
file(MAKE_DIRECTORY ${PROJECT_TESTS_DIR})

set(PROJECT_BINARY_DIR ${CMAKE_BINARY_DIR}/${PROJECT_NAME}-build)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BIN_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_LIB_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_LIB_DIR})

# --- macOS SDK and Libc++ Checks ---
if(APPLE)
    message(STATUS "Configuring for macOS: SDK and libc++ checks")

    # Automatically detect the active macOS SDK path using xcrun
    execute_process(
        COMMAND xcrun --sdk macosx --show-sdk-path
        OUTPUT_VARIABLE OSX_SDK_PATH
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )

    if(OSX_SDK_PATH AND EXISTS "${OSX_SDK_PATH}")
        set(CMAKE_OSX_SYSROOT ${OSX_SDK_PATH} CACHE PATH "Path to macOS SDK" FORCE)
        message(STATUS "Using macOS SDK: ${CMAKE_OSX_SYSROOT}")
    else()
        message(WARNING "Could not determine macOS SDK path using xcrun.")
    endif()

    # Check whether standard C++ headers are found automatically
    include(CheckCXXSourceCompiles)
    check_cxx_source_compiles("
        #include <cstddef>
        int main() { std::size_t x = 0; return x; }
    " LIBCXX_HEADERS_FOUND)

    if(NOT LIBCXX_HEADERS_FOUND AND CMAKE_OSX_SYSROOT AND EXISTS "${CMAKE_OSX_SYSROOT}/usr/include/c++/v1")
        message(WARNING "Standard libc++ headers not found automatically. Adding SDK's libc++ include directory.")
        include_directories(SYSTEM "${CMAKE_OSX_SYSROOT}/usr/include/c++/v1")
    elseif(LIBCXX_HEADERS_FOUND)
        message(STATUS "Standard libc++ headers found automatically.")
    else()
        message(WARNING "Standard libc++ headers not found, and SDK path for libc++ is not available or invalid.")
    endif()
endif()

# --- Global Helper Function for Copying Dependencies ---
function(add_copy_dependency_command)
    set(options)
    set(oneValueArgs TARGET_NAME SOURCE_FILE DESTINATION_DIR LIB_FILENAME MESSAGE)
    set(multiValueArgs)
    cmake_parse_arguments(COPY_CMD "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(NOT COPY_CMD_TARGET_NAME OR NOT COPY_CMD_SOURCE_FILE OR NOT COPY_CMD_DESTINATION_DIR)
        message(FATAL_ERROR "add_copy_dependency_command: TARGET_NAME, SOURCE_FILE, and DESTINATION_DIR are required.")
    endif()

    if(NOT IS_ABSOLUTE "${COPY_CMD_DESTINATION_DIR}")
        message(FATAL_ERROR "add_copy_dependency_command: DESTINATION_DIR must be an absolute path. Got: ${COPY_CMD_DESTINATION_DIR}")
    endif()

    # If LIB_FILENAME is not provided, derive it from SOURCE_FILE
    if(NOT COPY_CMD_LIB_FILENAME)
        get_filename_component(COPY_CMD_LIB_FILENAME ${COPY_CMD_SOURCE_FILE} NAME)
    endif()

    # Default message if not provided
    if(NOT COPY_CMD_MESSAGE)
        set(COPY_CMD_MESSAGE "Copying dependency ${COPY_CMD_LIB_FILENAME} to ${COPY_CMD_DESTINATION_DIR} for ${COPY_CMD_TARGET_NAME}")
    endif()

    add_custom_command(
        TARGET ${COPY_CMD_TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${COPY_CMD_SOURCE_FILE}"
        "${COPY_CMD_DESTINATION_DIR}/${COPY_CMD_LIB_FILENAME}"
        COMMENT "${COPY_CMD_MESSAGE}"
        VERBATIM
    )
endfunction()

# --- Helper Function to Copy Core Libraries to Wrapper Distribution Directories ---
function(copy_core_libs_to_wrapper_dist)
    set(options)
    set(oneValueArgs TARGET_NAME DIST_DIR)
    set(multiValueArgs)
    cmake_parse_arguments(COPY_CORE "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(NOT COPY_CORE_TARGET_NAME OR NOT COPY_CORE_DIST_DIR)
        message(FATAL_ERROR "copy_core_libs_to_wrapper_dist: TARGET_NAME and DIST_DIR are required.")
    endif()

    # Copy the core library to the wrapper distribution directory
    if(TARGET ${PROJECT_NAME_BASE}Core)
        add_custom_command(
            TARGET ${COPY_CORE_TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:${PROJECT_NAME_BASE}Core>"
            "${COPY_CORE_DIST_DIR}/$<TARGET_FILE_NAME:${PROJECT_NAME_BASE}Core>"
            COMMENT "Copying ${PROJECT_NAME_BASE}Core library to ${COPY_CORE_DIST_DIR} for ${COPY_CORE_TARGET_NAME}"
            VERBATIM
        )
        
        # For macOS Max externals, also copy inside the .mxo bundle and fix install_name
        if(APPLE AND "${COPY_CORE_DIST_DIR}" MATCHES "medusa-max")
            # External is at: medusa-max/external~.mxo/Contents/MacOS/external~
            # Library is at: medusa-max/libmedusa_core.dylib
            # Relative path from executable: ../../../libmedusa_core.dylib
            add_custom_command(
                TARGET ${COPY_CORE_TARGET_NAME} POST_BUILD
                COMMAND install_name_tool -id "@loader_path/lib${PROJECT_NAME_BASE_LOWER}_core.dylib"
                "${COPY_CORE_DIST_DIR}/lib${PROJECT_NAME_BASE_LOWER}_core.dylib"
                COMMAND install_name_tool -change "@rpath/lib${PROJECT_NAME_BASE_LOWER}_core.dylib" 
                "@loader_path/../../../lib${PROJECT_NAME_BASE_LOWER}_core.dylib"
                "$<TARGET_BUNDLE_DIR:${COPY_CORE_TARGET_NAME}>/Contents/MacOS/$<TARGET_PROPERTY:${COPY_CORE_TARGET_NAME},OUTPUT_NAME>"
                COMMAND codesign --force --deep -s - "$<TARGET_BUNDLE_DIR:${COPY_CORE_TARGET_NAME}>"
                COMMENT "Fixing install_name for ${PROJECT_NAME_BASE}Core, updating bundle reference, and re-signing"
                VERBATIM
            )
        elseif(APPLE)
            # For other macOS wrappers (PD), just fix the install_name
            add_custom_command(
                TARGET ${COPY_CORE_TARGET_NAME} POST_BUILD
                COMMAND install_name_tool -id "@loader_path/lib${PROJECT_NAME_BASE_LOWER}_core.dylib"
                "${COPY_CORE_DIST_DIR}/lib${PROJECT_NAME_BASE_LOWER}_core.dylib"
                COMMENT "Fixing install_name for ${PROJECT_NAME_BASE}Core in ${COPY_CORE_DIST_DIR}"
                VERBATIM
            )
        endif()
    else()
        message(WARNING "${PROJECT_NAME_BASE}Core target not found. Cannot copy library for ${COPY_CORE_TARGET_NAME}.")
    endif()
endfunction()

# --- Include Directories (Public headers for the project) ---
include_directories(include)

# --- Build Core Library ---
add_subdirectory(shared_core)

# --- Build Wrappers ---
add_subdirectory(wrappers)

if(BUILD_TESTS)
    enable_testing()
    # add_subdirectory(tests)
endif()

# --- Default Build Type ---
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Default build type" FORCE)
endif()

message(STATUS "${PROJECT_NAME_BASE} project configuration complete. Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "Build directory: ${PROJECT_BINARY_DIR}")
message(STATUS "Core library: lib${PROJECT_NAME_BASE}Core")
message(STATUS "Distribution directories:")
message(STATUS "  PureData: ${PD_DIST_DIR}")
message(STATUS "  Max/MSP: ${MAX_DIST_DIR}")
message(STATUS "  SuperCollider: ${SC_DIST_DIR}")
message(STATUS "  Python: ${PYTHON_DIST_DIR}")

cmake_minimum_required(VERSION 3.15)
project(MedusaPythonWrapper CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# --- Pybind11 ---
find_package(pybind11 REQUIRED)

# --- Output Directory for Python module in build tree ---
set(PYTHON_MODULE_BUILD_DIR "${CMAKE_BINARY_DIR}/dist/python/medusa_audio_tools")
file(MAKE_DIRECTORY ${PYTHON_MODULE_BUILD_DIR})
# Create __init__.py in the build output package directory to make it a package
file(WRITE "${PYTHON_MODULE_BUILD_DIR}/__init__.py" "")

# --- Copy example script to the build output package directory ---
set(EXAMPLE_SCRIPT_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/python/test_rms_analyzer.py")
set(EXAMPLE_SCRIPT_DESTINATION "${PYTHON_MODULE_BUILD_DIR}/test_rms_analyzer.py")
if(EXISTS ${EXAMPLE_SCRIPT_SOURCE})
    file(COPY ${EXAMPLE_SCRIPT_SOURCE} DESTINATION ${PYTHON_MODULE_BUILD_DIR}
         FILES_MATCHING PATTERN "test_rms_analyzer.py") # Ensures only this file is copied
    message(STATUS "Copied example script to ${EXAMPLE_SCRIPT_DESTINATION}")
else()
    message(WARNING "Example script ${EXAMPLE_SCRIPT_SOURCE} not found. Cannot copy to build output.")
endif()

# --- Copy run_test_script.py to the build output root python directory ---
set(RUN_TEST_SCRIPT_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/python/run_test_script.py")
set(RUN_TEST_SCRIPT_DESTINATION "${CMAKE_BINARY_DIR}/dist/python/run_test_script.py")
if(EXISTS ${RUN_TEST_SCRIPT_SOURCE})
    file(COPY ${RUN_TEST_SCRIPT_SOURCE} DESTINATION "${CMAKE_BINARY_DIR}/dist/python"
         FILES_MATCHING PATTERN "run_test_script.py")
    message(STATUS "Copied run_test_script.py to ${RUN_TEST_SCRIPT_DESTINATION}")
else()
    message(WARNING "Run test script ${RUN_TEST_SCRIPT_SOURCE} not found. Cannot copy to build output.")
endif()

# --- Include Directories ---
include_directories(
    "${CMAKE_CURRENT_LIST_DIR}/../../../shared_core/include" # SharedCore
)

# --- Python Module ---
# This creates the target medusa_audio_tools_cpp
pybind11_add_module(medusa_audio_tools_cpp src/python_wrapper.cpp)

# Set the primary output directory for the compiled .so/.pyd file (in build tree)
set_target_properties(medusa_audio_tools_cpp PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${PYTHON_MODULE_BUILD_DIR}"
)

# --- Post-build command to copy the module to the source tree for easier local testing ---
# Destination directory in the source tree: wrappers/python/python/medusa_audio_tools/
set(PYTHON_MODULE_SOURCE_TEST_PACKAGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/python/medusa_audio_tools")

# Ensure the target package directory in the source tree exists (user should have created __init__.py here)
file(MAKE_DIRECTORY ${PYTHON_MODULE_SOURCE_TEST_PACKAGE_DIR})

add_custom_command(
    TARGET medusa_audio_tools_cpp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different # Only copy if changed
        $<TARGET_FILE:medusa_audio_tools_cpp>
        "${PYTHON_MODULE_SOURCE_TEST_PACKAGE_DIR}/$<TARGET_FILE_NAME:medusa_audio_tools_cpp>"
    COMMENT "Copying Python module to ${PYTHON_MODULE_SOURCE_TEST_PACKAGE_DIR} for local testing"
)

# Link against SharedCore
if(TARGET SharedCore)
    target_link_libraries(medusa_audio_tools_cpp PRIVATE SharedCore)
else()
    message(WARNING "Target SharedCore does not exist. Cannot link medusa_audio_tools_cpp.")
endif()

message(STATUS "Python wrapper medusa_audio_tools_cpp configuration complete. Module will be built to ${PYTHON_MODULE_BUILD_DIR} and copied to ${PYTHON_MODULE_SOURCE_TEST_PACKAGE_DIR} for local testing.")

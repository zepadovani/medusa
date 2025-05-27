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

# Link against SharedCore
if(TARGET SharedCore)
    target_link_libraries(medusa_audio_tools_cpp PRIVATE SharedCore)
else()
    message(WARNING "Target SharedCore does not exist. Cannot link medusa_audio_tools_cpp.")
endif()

message(STATUS "Python wrapper medusa_audio_tools_cpp configuration complete. Module will be built to ${PYTHON_MODULE_BUILD_DIR}.")

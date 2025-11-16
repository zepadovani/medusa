# CMakeLists.txt for wrappers

# This CMakeLists.txt conditionally adds subdirectories for each wrapper
# based on the options defined in the main CMakeLists.txt

if(BUILD_PD_WRAPPER)
    add_subdirectory(pd)
endif()

if(BUILD_MAX_WRAPPER)
    add_subdirectory(max)
endif()

if(BUILD_PYTHON_WRAPPER)
    add_subdirectory(python)
endif()

if(BUILD_SC_WRAPPER)
    add_subdirectory(sc)
endif()

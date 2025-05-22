cmake_minimum_required(VERSION 3.18)
project(PdIntegration)

# Set the path to pd.cmake relative to this CMakeLists.txt file
# Adjust this path if pd.cmake is located elsewhere in your project structure
set(PDCMAKE_DIR ../thirdparty/pd.cmake CACHE PATH "Path to pd.cmake")
include(${PDCMAKE_DIR}/pd.cmake)

# Add the PD object source file using pd_add_external
# pd_add_external will handle naming, suffixes, and basic PD include directories.
pd_add_external(rmsoverlap~ src/rmsoverlap_pd.cpp
    TARGET rmsoverlap_tilde_cpp # Explicit target name to avoid issues with '~'
)

# Link against the shared core library
# The target name for SharedCore comes from shared_core/CMakeLists.txt
target_link_libraries(rmsoverlap_tilde_cpp PRIVATE SharedCore)

# Add include directory for the shared_core library
# pd.cmake handles PD's own include directory.
target_include_directories(rmsoverlap_tilde_cpp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../shared_core/include
)

# Optional: If you have help files or other data files associated with your external
# pd_add_datafile(rmsoverlap_tilde_cpp help/rmsoverlap~-help.pd)



# --- Copy Help Files ---
set(HELP_FILES_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/help")

if(EXISTS "${HELP_FILES_SOURCE_DIR}" AND IS_DIRECTORY "${HELP_FILES_SOURCE_DIR}")
    add_custom_command(
        TARGET rmsoverlap_tilde_cpp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${HELP_FILES_SOURCE_DIR}"
        "$<TARGET_FILE_DIR:rmsoverlap_tilde_cpp>"
        COMMENT "Copying help files to output directory"
        VERBATIM
    )
else()
    message(WARNING "Help directory not found: ${HELP_FILES_SOURCE_DIR}")
endif()
# pd.cmake handles the installation rules if PD_INSTALL_LIBS is ON (default)
# and sets the correct output directory and extension for the external.

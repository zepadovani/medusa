cmake_minimum_required(VERSION 3.18)
project(PdIntegration)

# Set the path to pd.cmake relative to this CMakeLists.txt file
# Adjust this path if pd.cmake is located elsewhere in your project structure
set(PDCMAKE_DIR ../../thirdparty/pd.cmake CACHE PATH "Path to pd.cmake") # Adjusted path
include(${PDCMAKE_DIR}/pd.cmake)

# Add the PD object source file using pd_add_external
# pd_add_external will handle naming, suffixes, and basic PD include directories.
pd_add_external(rmsoverlap~ src/rmsoverlap_pd.cpp
    TARGET rmsoverlap_tilde_cpp # Explicit target name to avoid issues with '~'
)

# Set the output directory for the compiled external
set_target_properties(rmsoverlap_tilde_cpp PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/../../dist/pd_medusa"
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/../../dist/pd_medusa"
)

# Custom PD external extension logic based on OS and architecture
if(APPLE)
   set(PD_EXTENSION ".darwin-fat-32.so" CACHE STRING "File extension for pd external")
elseif(UNIX AND NOT APPLE) # Ensure this doesn't overlap with APPLE
   if (${CMAKE_SYSTEM_PROCESSOR} MATCHES "x86_64")
          set(PD_EXTENSION ".l_amd64" CACHE STRING "File extension for pd external")
   else() # Defaults to arm64 for other UNIX architectures as per user's structure
          set(PD_EXTENSION ".l_arm64" CACHE STRING "File extension for pd external")
   endif()
elseif(WIN32)
   # User requested .m_amd64; PD externals are typically .dll on Windows.
   # This will override the default extension set by pd.cmake.
   set(PD_EXTENSION ".m_amd64" CACHE STRING "File extension for pd external")
endif()

# Apply the custom extension if defined by the logic above
if(DEFINED PD_EXTENSION)
    set_target_properties(rmsoverlap_tilde_cpp PROPERTIES SUFFIX ${PD_EXTENSION})
    message(STATUS "Applied custom PD extension: ${PD_EXTENSION} for target rmsoverlap_tilde_cpp")
else()
    message(STATUS "Using default PD extension for target rmsoverlap_tilde_cpp (likely from pd.cmake)")
endif()

# Link against the shared core library
# The target name for SharedCore comes from shared_core/CMakeLists.txt
target_link_libraries(rmsoverlap_tilde_cpp PRIVATE SharedCore)

# Add include directory for the shared_core library
# pd.cmake handles PD's own include directory.
target_include_directories(rmsoverlap_tilde_cpp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../shared_core/include # Adjusted path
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
        "$<TARGET_FILE_DIR:rmsoverlap_tilde_cpp>" # This will now be dist/pd_medusa
        COMMENT "Copying help files to dist/pd_medusa directory"
        VERBATIM
    )
else()
    message(WARNING "Help directory not found: ${HELP_FILES_SOURCE_DIR}")
endif()
# pd.cmake handles the installation rules if PD_INSTALL_LIBS is ON (default)
# The build directory layout is now customized above.

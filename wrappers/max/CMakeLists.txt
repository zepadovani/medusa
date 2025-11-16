cmake_minimum_required(VERSION 3.10)

if(NOT (WIN32 OR APPLE))
    message(WARNING "! As you are building in ${CMAKE_SYSTEM_NAME}, the Max external will not be built. Only Windows and macOS are supported for Max externals at this time.")
    return()
endif()

set(MAX_DIST_DIR "max-objects" CACHE STRING "Directory for Max external distribution")

# Lógica de detecção do MAX_SDK_PATH
if(MAX_SDK_PATH)
    # Se MAX_SDK_PATH foi definido via -D ou está no cache, normaliza
    file(TO_CMAKE_PATH "${MAX_SDK_PATH}" MAX_SDK_PATH_NORMALIZED)
    set(MAX_SDK_PATH ${MAX_SDK_PATH_NORMALIZED})
    message(STATUS "Usando MAX_SDK_PATH (variável CMake ou cache): ${MAX_SDK_PATH}")
else()
    # Tenta variável de ambiente
    if(DEFINED ENV{MAX_SDK_PATH})
        set(MAX_SDK_PATH_TEMP $ENV{MAX_SDK_PATH})
        message(STATUS "Usando MAX_SDK_PATH (variável de ambiente): ${MAX_SDK_PATH_TEMP}")
    # Tenta o submódulo local 'thirdparty/max-sdk-base'
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/max-sdk-base")
        set(MAX_SDK_PATH_TEMP "${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/max-sdk-base")
        message(STATUS "Usando MAX_SDK_PATH (submódulo local): ${MAX_SDK_PATH_TEMP}")
    else()
        # Fallback para caminhos do sistema
        message(STATUS "Submódulo 'thirdparty/max-sdk-base' e variável de ambiente MAX_SDK_PATH não encontrados. Tentando caminhos do sistema...")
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
            message(WARNING "OS não Windows/macOS. Detecção automática do MAX_SDK_PATH pode falhar.")
        endif()

        if(NOT MAX_SDK_PATH_TEMP AND EXISTS "${CMAKE_SOURCE_DIR}/../../MaxSDK") # Fallback genérico
            set(MAX_SDK_PATH_TEMP "${CMAKE_SOURCE_DIR}/../../MaxSDK")
            message(STATUS "Usando MAX_SDK_PATH (fallback relativo genérico): ${MAX_SDK_PATH_TEMP}")
        endif()

        if(NOT MAX_SDK_PATH_TEMP)
            message(FATAL_ERROR "MAX_SDK_PATH não pôde ser determinado automaticamente. Verifique 'thirdparty/max-sdk-base', caminhos do sistema, ou defina MAX_SDK_PATH.")
        else()
            message(STATUS "MAX_SDK_PATH determinado (fallback sistema/genérico): ${MAX_SDK_PATH_TEMP}")
        endif()
    endif()

    # Normaliza e define MAX_SDK_PATH no cache
    if(MAX_SDK_PATH_TEMP)
        file(TO_CMAKE_PATH "${MAX_SDK_PATH_TEMP}" MAX_SDK_PATH_NORMALIZED_TEMP)
        set(MAX_SDK_PATH ${MAX_SDK_PATH_NORMALIZED_TEMP} CACHE PATH "Caminho para o Max SDK")
    elseif(NOT MAX_SDK_PATH) # Se ainda não estiver definido
         message(FATAL_ERROR "MAX_SDK_PATH não pôde ser determinado.")
    endif()
endif()

message(STATUS "Caminho efetivo do Max SDK: ${MAX_SDK_PATH}")

# Define MAX_SDK_BASE_SCRIPT_PATH (assumindo que MAX_SDK_PATH aponta para a raiz do max-sdk-base)
set(MAX_SDK_BASE_SCRIPT_PATH "${MAX_SDK_PATH}/script")
message(STATUS "Caminho dos scripts do Max SDK: ${MAX_SDK_BASE_SCRIPT_PATH}")

# Inclui o script pre-target do Max SDK
include(${MAX_SDK_BASE_SCRIPT_PATH}/max-pretarget.cmake)

set(OUT_DIST_DIR "${PROJECT_BINARY_DIR}/../../dist/${MAX_DIST_DIR}" CACHE PATH "Output directory for Max externals")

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
            "${MAX_SDK_PATH}/c74support/max-includes/x64"  # Caminho corrigido
            "${MAX_SDK_PATH}/c74support/lib/x64"           # Mantido como alternativa
        REQUIRED)

    find_library(MAX_AUDIO_LIBRARY_PATH
        NAMES MaxAudio MaxAudio.lib
        HINTS 
            "${MAX_SDK_PATH}/c74support/msp-includes/x64"  # Caminho corrigido
            "${MAX_SDK_PATH}/c74support/lib/x64"           # Mantido como alternativa
    )

    find_library(JIT_LIBRARY_PATH
        NAMES jitlib jitlib.lib
        HINTS 
            "${MAX_SDK_PATH}/c74support/jit-includes/x64"  # Caminho corrigido
            "${MAX_SDK_PATH}/c74support/lib/x64"           # Mantido como alternativa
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

    # Max SDK specific includes (ajustado para max-sdk-base)
    target_include_directories(${CURRENT_MAX_TARGET} PRIVATE
        ../../shared_core/include
        "${MAX_SDK_PATH}/c74support/max-includes"
        "${MAX_SDK_PATH}/c74support/msp-includes"
        "${MAX_SDK_PATH}/c74support/jit-includes"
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
        # Add framework search paths for local max-sdk-base
        target_link_options(${CURRENT_MAX_TARGET} PRIVATE 
            "-F${MAX_SDK_PATH}/c74support/max-includes"
            "-F${MAX_SDK_PATH}/c74support/msp-includes"
            "-F${MAX_SDK_PATH}/c74support/jit-includes"
        )
        
        # Link against Max frameworks and system frameworks
        target_link_libraries(${CURRENT_MAX_TARGET} PRIVATE 
            "-framework MaxAPI"
            "-framework MaxAudioAPI"
            "-framework CoreFoundation" 
            "-framework CoreServices"
            "-framework CoreAudio"
            "-framework AudioUnit"
        )
    endif()

    # Manually apply naming convention and properties similar to max-posttarget.cmake
    set_target_properties(${CURRENT_MAX_TARGET} PROPERTIES
        PREFIX ""  # Max externals typically have no prefix (like 'lib')
        OUTPUT_NAME "${RAW_BASENAME}" # Desired output name, e.g., "rmsoverlap~"
        SUFFIX ".${MAX_EXTERN_BUNDLE_EXTENSION}"
        # Set the output directory for the compiled externals within the build tree
        RUNTIME_OUTPUT_DIRECTORY "${OUT_DIST_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${OUT_DIST_DIR}"
        BUNDLE_OUTPUT_DIRECTORY "${OUT_DIST_DIR}"
    )

    if(APPLE)
        # Caminho do Info.plist ajustado para max-sdk-base
        set(DEFAULT_INFO_PLIST_PATH "${MAX_SDK_PATH}/script/Info.plist.in")
        if(NOT EXISTS ${DEFAULT_INFO_PLIST_PATH})
            message(FATAL_ERROR "Info.plist padrão para macOS não encontrado em ${DEFAULT_INFO_PLIST_PATH}.")
        endif()
        set_target_properties(${CURRENT_MAX_TARGET} PROPERTIES
            FRAMEWORK TRUE
            BUNDLE TRUE
            BUNDLE_EXTENSION "${MAX_EXTERN_BUNDLE_EXTENSION}" # Should be "mxo"
            MACOSX_BUNDLE_INFO_PLIST "${DEFAULT_INFO_PLIST_PATH}"
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.cycling74.max.${RAW_BASENAME}"
            MACOSX_BUNDLE_BUNDLE_NAME "${RAW_BASENAME}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0" # Or from a variable
            MACOSX_BUNDLE_BUNDLE_VERSION "1.0" # Or from a variable
        )
    endif()

    # Install rules for the current external
    # install(TARGETS ${CURRENT_MAX_TARGET}
    #     BUNDLE DESTINATION "dist/max_medusa" # For cmake --install
    #     LIBRARY DESTINATION "dist/max_medusa" # For cmake --install
    #     RUNTIME DESTINATION "dist/max_medusa" # For cmake --install
    #     ARCHIVE DESTINATION "dist/max_medusa" # For cmake --install
    # )

    # Help file handling
    set(MAX_HELP_FILE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/help/${RAW_BASENAME}.maxhelp")
    if(EXISTS "${MAX_HELP_FILE_PATH}")
        # 1. Copy to build directory for immediate availability after build
        set(LOCAL_HELP_DEST_DIR "${OUT_DIST_DIR}/help")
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

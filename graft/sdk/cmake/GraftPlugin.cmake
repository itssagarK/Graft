# GraftPlugin.cmake
# Helper for building native Graft plugins

macro(add_graft_plugin NAME)
    add_library(${NAME} SHARED ${ARGN})
    
    # Ensure C calling convention and minimal dependencies
    set_target_properties(${NAME} PROPERTIES 
        PREFIX ""
        SUFFIX ".dll"
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
    )

    # Link against required libraries if any
    if(WIN32)
        target_link_libraries(${NAME} PRIVATE advapi32 shell32 user32)
    endif()

    # Define GRAFT_PLUGIN_EXPORT for the DLL symbols
    target_compile_definitions(${NAME} PRIVATE GRAFT_PLUGIN_BUILDING)

    # Output to the plugins directory
    set_target_properties(${NAME} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    )

    message(STATUS "Configured Graft plugin: ${NAME}")
endmacro()


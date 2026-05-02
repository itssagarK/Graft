cmake_minimum_required(VERSION 3.20)
project(graft VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W3 /EHsc")

# Find WebView2 SDK - try multiple methods
find_package(WebView2 QUIET)

if(NOT WebView2_FOUND)
  set(WEBVIEW2_SDK_PATHS
    "C:/Program Files (x86)/Microsoft Edge WebView2/SDK"
    "C:/Program Files/Microsoft Edge WebView2/SDK"
    "$ENV{WEBVIEW2SDK}"
  )

  foreach(PATH ${WEBVIEW2_SDK_PATHS})
    if(EXISTS "${PATH}")
      set(WEBVIEW2_SDK_DIR "${PATH}")
      break()
    endif()
  endforeach()
endif()

# Include directories
include_directories(
  ${CMAKE_SOURCE_DIR}/lib
  ${CMAKE_SOURCE_DIR}/core
  ${CMAKE_SOURCE_DIR}/ipc
  ${CMAKE_SOURCE_DIR}/sdk
  ${CMAKE_SOURCE_DIR}/webview
  ${CMAKE_SOURCE_DIR}/plugins
)

# Include plugin helper
include(sdk/cmake/GraftPlugin.cmake)

if(WebView2_FOUND)
  include_directories(${WebView2_INCLUDE_DIRS})
elseif(WEBVIEW2_SDK_DIR)
  include_directories(${WEBVIEW2_SDK_DIR}/include)
endif()

# Core sources
set(CORE_SOURCES
  core/main.cpp
  core/settings.cpp
  core/logger.cpp
)

# IPC sources
set(IPC_SOURCES
  ipc/message.cpp
  ipc/pipe_server.cpp
  ipc/router.cpp
)

# WebView sources
set(WEBVIEW_SOURCES
  webview/webview_win.cpp
)

# Plugin system sources
set(PLUGIN_SOURCES
  plugins/loader.cpp
  plugins/registry.cpp
)

# Create main executable
add_executable(graft
  ${CORE_SOURCES}
  ${IPC_SOURCES}
  ${WEBVIEW_SOURCES}
  ${PLUGIN_SOURCES}
)

# Built-in Plugins
add_graft_plugin(graft-fs
  plugins_builtin/graft-fs/fs_plugin.cpp
)
target_include_directories(graft-fs PRIVATE ${CMAKE_SOURCE_DIR}/lib)

add_graft_plugin(graft-os
  plugins_builtin/graft-os/os_plugin.cpp
)
target_include_directories(graft-os PRIVATE ${CMAKE_SOURCE_DIR}/lib)

add_graft_plugin(graft-clipboard
  plugins_builtin/graft-clipboard/clipboard_plugin.cpp
)
target_include_directories(graft-clipboard PRIVATE ${CMAKE_SOURCE_DIR}/lib)

# Windows-specific libraries
if(WIN32)
  target_link_libraries(graft PRIVATE
    ws2_32
    advapi32
    shell32
    user32
    kernel32
  )

  if(WebView2_FOUND)
    target_link_libraries(graft PRIVATE ${WebView2_LIBRARIES})
  elseif(WEBVIEW2_SDK_DIR)
    target_link_libraries(graft PRIVATE "${WEBVIEW2_SDK_DIR}/lib/x64/WebView2Loader.lib")
  else()
    message(WARNING "WebView2 SDK not found. Please install WebView2 SDK.")
    target_link_libraries(graft PRIVATE WebView2Loader)
  endif()
endif()

# Copy app and client files to output directory
add_custom_command(TARGET graft POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/app
    $<TARGET_FILE_DIR:graft>/app
)

add_custom_command(TARGET graft POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/client
    $<TARGET_FILE_DIR:graft>/client
)

# Set output directory
set_target_properties(graft PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin
)

message(STATUS "GRAFT v${PROJECT_VERSION}")
message(STATUS "CMAKE_SYSTEM_PROCESSOR: ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "WebView2 SDK: ${WEBVIEW2_SDK_DIR}")


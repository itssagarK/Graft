cmake_minimum_required(VERSION 3.20)
project(graft VERSION 1.0.0 LANGUAGES C CXX)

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

# Fallback: Download WebView2 SDK if not found
if(WIN32 AND NOT WebView2_FOUND AND NOT WEBVIEW2_SDK_DIR)
  include(FetchContent)
  FetchContent_Declare(
    webview2_sdk
    URL https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.2849.39
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  FetchContent_MakeAvailable(webview2_sdk)
  # The NuGet package has a different structure than the SDK
  set(WEBVIEW2_SDK_DIR ${webview2_sdk_SOURCE_DIR}/build/native)
  set(WEBVIEW2_RUNTIME_DIR ${webview2_sdk_SOURCE_DIR}/runtimes/win-x64/native)
  message(STATUS "WebView2 SDK downloaded: ${WEBVIEW2_SDK_DIR}")
endif()

# Include directories
include_directories(
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/lib
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/src/core
  ${CMAKE_CURRENT_SOURCE_DIR}/src/ipc
  ${CMAKE_CURRENT_SOURCE_DIR}/src/webview
  ${CMAKE_CURRENT_SOURCE_DIR}/src/plugins_system
  ${CMAKE_CURRENT_SOURCE_DIR}/src/auth
)

# Include plugin helper
include(include/graft/cmake/GraftPlugin.cmake)

if(WebView2_FOUND)
  include_directories(${WebView2_INCLUDE_DIRS})
elseif(WEBVIEW2_SDK_DIR)
  include_directories(${WEBVIEW2_SDK_DIR}/include)
endif()

# Core sources
set(CORE_SOURCES
  src/core/app.cpp
  src/core/settings.cpp
  src/core/logger.cpp
  src/core/helpers.cpp
  src/core/errors.cpp
  src/core/resources.cpp
  src/core/shared_memory.cpp
)

if(WIN32)
  list(APPEND CORE_SOURCES
    src/core/menu_win.cpp
    src/core/tray_win.cpp
    src/core/updater_win.cpp
  )
elseif(APPLE)
  list(APPEND CORE_SOURCES
    src/core/menu_mac.mm
    src/core/tray_mac.mm
  )
elseif(UNIX AND NOT APPLE)
  list(APPEND CORE_SOURCES
    src/core/menu_linux.cpp
    src/core/tray_linux.cpp
  )
endif()

# IPC sources
set(IPC_SOURCES
  src/ipc/message.cpp
  src/ipc/ipc_server.cpp
  src/ipc/pipe_server.cpp
  src/ipc/pipe_client.cpp
  src/ipc/router.cpp
)

if(NOT WIN32)
  list(APPEND IPC_SOURCES src/ipc/unix_socket_server.cpp)
endif()

# WebView sources
set(WEBVIEW_SOURCES
  src/webview/window_manager.cpp
)

if(WIN32)
  list(APPEND WEBVIEW_SOURCES src/webview/webview_win.cpp)
elseif(APPLE)
  list(APPEND WEBVIEW_SOURCES src/webview/webview_mac.mm)
elseif(UNIX AND NOT APPLE)
  list(APPEND WEBVIEW_SOURCES src/webview/webview_linux.cpp)
endif()

# Plugin system sources
set(PLUGIN_SOURCES
  src/plugins_system/loader.cpp
  src/plugins_system/registry.cpp
  src/plugins_system/hot_reload.cpp
  src/plugins_system/sandbox.cpp
)

# Auth sources
set(AUTH_SOURCES
  src/auth/token.cpp
  src/auth/permission.cpp
)

# --- VFS Asset Bundling (Roadmap Step #2) ---
add_executable(graft-packer tools/packer/main.cpp)

# --- Plugin Sandboxing Host (Roadmap Step #8) ---
add_executable(graft-plugin-host tools/plugin-host/main.cpp)
target_include_directories(graft-plugin-host PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/lib)
set_target_properties(graft-plugin-host PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/bin
)

if(WIN32)
  target_link_libraries(graft-plugin-host PRIVATE shlwapi)
else()
  target_link_libraries(graft-plugin-host PRIVATE ${CMAKE_DL_LIBS})
endif()

# --- Auto-Updater Sidecar (Roadmap Step #9) ---
if(WIN32)
  add_executable(graft-updater tools/updater/main.cpp)
  set_target_properties(graft-updater PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/bin
  )
endif()

set(ASSETS_DIR "${CMAKE_CURRENT_BINARY_DIR}/assets_to_pack")
set(EMBEDDED_ASSETS_CPP "${CMAKE_CURRENT_BINARY_DIR}/embedded_assets.cpp")

# Create a staging area for assets
add_custom_command(
    OUTPUT ${ASSETS_DIR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${ASSETS_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets/app ${ASSETS_DIR}/app
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets/client ${ASSETS_DIR}/client
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets/file-forge ${ASSETS_DIR}/file-forge
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets/studio ${ASSETS_DIR}/studio
    COMMENT "Staging assets for bundling..."

)

# Run the packer on the staging area
add_custom_command(
    OUTPUT ${EMBEDDED_ASSETS_CPP}
    COMMAND graft-packer ${ASSETS_DIR} ${EMBEDDED_ASSETS_CPP}
    DEPENDS graft-packer ${ASSETS_DIR}
    COMMENT "Packing assets into C++ source..."
)

# Create main executable
add_executable(graft
  src/core/main.cpp
  ${CORE_SOURCES}
  ${IPC_SOURCES}
  ${WEBVIEW_SOURCES}
  ${PLUGIN_SOURCES}
  ${AUTH_SOURCES}
  ${EMBEDDED_ASSETS_CPP}
)

# Built-in Plugins
add_graft_plugin(graft-fs
  plugins/graft-fs/fs_plugin.cpp
)
target_include_directories(graft-fs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)

add_graft_plugin(graft-os
  plugins/graft-os/os_plugin.cpp
)
target_include_directories(graft-os PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)
target_link_libraries(graft-os PRIVATE userenv shell32 wininet)

add_graft_plugin(graft-clipboard
  plugins/graft-clipboard/clipboard_plugin.cpp
)
target_include_directories(graft-clipboard PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)

add_graft_plugin(graft-dialog
  plugins/graft-dialog/dialog_plugin.cpp
)
target_include_directories(graft-dialog PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)
target_link_libraries(graft-dialog PRIVATE comdlg32 ole32)

add_graft_plugin(graft-store
  plugins/graft-store/store_plugin.cpp
  src/core/helpers.cpp
)
target_include_directories(graft-store PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(graft-store PRIVATE bcrypt)

add_graft_plugin(graft-pulse
  plugins/graft-pulse/pulse_plugin.cpp
)
target_include_directories(graft-pulse PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)
target_link_libraries(graft-pulse PRIVATE pdh psapi)

# Graft CLI
add_executable(graft-cli tools/graft-cli/main.cpp)
set_target_properties(graft-cli PROPERTIES OUTPUT_NAME graft)

# Windows-specific libraries
if(WIN32)
  target_link_libraries(graft PRIVATE
    ws2_32
    advapi32
    shell32
    user32
    kernel32
    bcrypt
    ole32
  )

  if(WebView2_FOUND)
    target_link_libraries(graft PRIVATE ${WebView2_LIBRARIES})
  elseif(WEBVIEW2_SDK_DIR)
    if(EXISTS "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.dll.lib")
      target_link_libraries(graft PRIVATE "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.dll.lib")
    elseif(EXISTS "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.lib")
      target_link_libraries(graft PRIVATE "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.lib")
    else()
      target_link_libraries(graft PRIVATE "${WEBVIEW2_SDK_DIR}/lib/x64/WebView2Loader.lib")
    endif()
  else()
    message(WARNING "WebView2 SDK not found. Please install WebView2 SDK.")
    target_link_libraries(graft PRIVATE WebView2Loader)
  endif()
elseif(APPLE)
  target_link_libraries(graft PRIVATE "-framework Cocoa" "-framework WebKit")
elseif(UNIX AND NOT APPLE)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
  pkg_check_modules(WEBKIT REQUIRED webkit2gtk-4.0)

  target_include_directories(graft PRIVATE ${GTK3_INCLUDE_DIRS} ${WEBKIT_INCLUDE_DIRS})
  target_link_libraries(graft PRIVATE ${GTK3_LIBRARIES} ${WEBKIT_LIBRARIES})
endif()

# Copy app and client files to output directory
add_custom_command(TARGET graft POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/app
    $<TARGET_FILE_DIR:graft>/app
)

add_custom_command(TARGET graft POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/client
    $<TARGET_FILE_DIR:graft>/client
)

# Copy config file
add_custom_command(TARGET graft POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/graft.config.json
    $<TARGET_FILE_DIR:graft>/graft.config.json
)

# Copy plugin DLLs to graft output/plugins/
add_custom_command(TARGET graft POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:graft>/plugins
)

foreach(PLUGIN graft-fs graft-os graft-clipboard graft-dialog graft-store graft-pulse graft-vcs)
  add_custom_command(TARGET graft POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE:${PLUGIN}>
      $<TARGET_FILE_DIR:graft>/plugins/$<TARGET_FILE_NAME:${PLUGIN}>
  )
endforeach()

# Copy WebView2Loader.dll if found in WEBVIEW2_RUNTIME_DIR or WEBVIEW2_SDK_DIR
if(WEBVIEW2_RUNTIME_DIR)
  add_custom_command(TARGET graft POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${WEBVIEW2_RUNTIME_DIR}/WebView2Loader.dll"
      $<TARGET_FILE_DIR:graft>/WebView2Loader.dll
  )
elseif(WEBVIEW2_SDK_DIR)
  # Check multiple possible locations in the SDK/NuGet package
  if(EXISTS "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.dll")
    add_custom_command(TARGET graft POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.dll"
        $<TARGET_FILE_DIR:graft>/WebView2Loader.dll
    )
  elseif(EXISTS "${WEBVIEW2_SDK_DIR}/bin/x64/WebView2Loader.dll")
    add_custom_command(TARGET graft POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${WEBVIEW2_SDK_DIR}/bin/x64/WebView2Loader.dll"
        $<TARGET_FILE_DIR:graft>/WebView2Loader.dll
    )
  endif()
endif()

# --- graft-vcs Part 1: Storage & Object Model (SQLite3 + zlib/miniz + SHA-256 CNG) ---
include(FetchContent)

FetchContent_Declare(
  sqlite3_amalgamation
  URL https://www.sqlite.org/2025/sqlite-amalgamation-3500400.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(sqlite3_amalgamation)

add_library(graft_sqlite3 STATIC ${sqlite3_amalgamation_SOURCE_DIR}/sqlite3.c)
target_include_directories(graft_sqlite3 PUBLIC ${sqlite3_amalgamation_SOURCE_DIR})
set_target_properties(graft_sqlite3 PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(
  miniz
  URL https://github.com/richgel999/miniz/archive/refs/tags/3.0.2.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SOURCE_SUBDIR non_existent_subdir_to_skip_cmake
)
FetchContent_MakeAvailable(miniz)

# Build only zlib deflate/inflate sources (avoids CMake <3.5 error in upstream miniz 3.0.2 CMakeLists.txt)
set(MINIZ_EXPORT_INC "${CMAKE_CURRENT_BINARY_DIR}/miniz_export_inc")
file(WRITE "${MINIZ_EXPORT_INC}/miniz_export.h" "#ifndef MINIZ_EXPORT_H\n#define MINIZ_EXPORT_H\n#define MINIZ_EXPORT\n#endif\n")

add_library(graft_miniz STATIC
  ${miniz_SOURCE_DIR}/miniz.c
  ${miniz_SOURCE_DIR}/miniz_tdef.c
  ${miniz_SOURCE_DIR}/miniz_tinfl.c
)
target_include_directories(graft_miniz PUBLIC ${miniz_SOURCE_DIR} ${MINIZ_EXPORT_INC})
target_compile_definitions(graft_miniz PUBLIC MINIZ_NO_ARCHIVE_APIS MINIZ_NO_STDIO)
set_target_properties(graft_miniz PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(graft_vcs_storage STATIC
  plugins/graft-vcs/object_store.cpp
  plugins/graft-vcs/repo_db.cpp
)
target_include_directories(graft_vcs_storage PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/plugins/graft-vcs)
target_link_libraries(graft_vcs_storage PUBLIC graft_sqlite3 graft_miniz)
if(WIN32)
  target_link_libraries(graft_vcs_storage PUBLIC bcrypt)
endif()
set_target_properties(graft_vcs_storage PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(graft_vcs_core STATIC
  plugins/graft-vcs/vcs_repo.cpp
  plugins/graft-vcs/diff_engine.cpp
  plugins/graft-vcs/shm_writer.cpp
  src/core/shared_memory.cpp
)
target_include_directories(graft_vcs_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/plugins/graft-vcs ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(graft_vcs_core PUBLIC graft_vcs_storage)
set_target_properties(graft_vcs_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_graft_plugin(graft-vcs
  plugins/graft-vcs/vcs_plugin.cpp
)
target_include_directories(graft-vcs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(graft-vcs PRIVATE graft_vcs_core)

# --- Tests ---
add_executable(test-helpers tests/test_helpers.cpp src/core/helpers.cpp)
target_include_directories(test-helpers PRIVATE src)

add_executable(test-vcs-storage tests/test_vcs_storage.cpp)
target_link_libraries(test-vcs-storage PRIVATE graft_vcs_storage)

add_executable(test-vcs-plugin
  tests/test_vcs_plugin.cpp
  src/plugins_system/registry.cpp
  src/plugins_system/loader.cpp
  src/ipc/pipe_client.cpp
  src/core/logger.cpp
  src/core/helpers.cpp
)
target_include_directories(test-vcs-plugin PRIVATE src lib include)
target_link_libraries(test-vcs-plugin PRIVATE graft_vcs_core)
add_executable(test-vcs-diff-shm
  tests/test_vcs_diff_shm.cpp
  src/plugins_system/registry.cpp
  src/plugins_system/loader.cpp
  src/ipc/pipe_client.cpp
  src/core/logger.cpp
  src/core/helpers.cpp
)
target_include_directories(test-vcs-diff-shm PRIVATE src lib include)
target_link_libraries(test-vcs-diff-shm PRIVATE graft_vcs_core)

add_executable(test-hot-reload
  tests/test_hot_reload.cpp
  src/plugins_system/registry.cpp
  src/plugins_system/loader.cpp
  src/ipc/pipe_client.cpp
  src/core/logger.cpp
  src/core/helpers.cpp
)
target_include_directories(test-hot-reload PRIVATE src lib include)

# Integration Test Plugin
add_graft_plugin(integration_test_plugin
  tests/integration/test_plugin.cpp
)
target_include_directories(integration_test_plugin PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)

# Integration Test Runner
add_executable(integration-test 
  tests/integration/main.cpp
  ${CORE_SOURCES}
  ${IPC_SOURCES}
  ${WEBVIEW_SOURCES}
  ${PLUGIN_SOURCES}
  ${AUTH_SOURCES}
  ${EMBEDDED_ASSETS_CPP}
)
target_include_directories(integration-test PRIVATE src)

# Link integration-test (reuse graft's libraries)
if(WIN32)
  target_link_libraries(integration-test PRIVATE ws2_32 advapi32 shell32 user32 kernel32 bcrypt ole32)
  if(WebView2_FOUND)
    target_link_libraries(integration-test PRIVATE ${WebView2_LIBRARIES})
  elseif(WEBVIEW2_SDK_DIR)
    # Re-use logic for WebView2 library selection
    if(EXISTS "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.dll.lib")
      target_link_libraries(integration-test PRIVATE "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.dll.lib")
    elseif(EXISTS "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.lib")
      target_link_libraries(integration-test PRIVATE "${WEBVIEW2_SDK_DIR}/x64/WebView2Loader.lib")
    else()
      target_link_libraries(integration-test PRIVATE "${WEBVIEW2_SDK_DIR}/lib/x64/WebView2Loader.lib")
    endif()
  endif()
elseif(APPLE)
  target_link_libraries(integration-test PRIVATE "-framework Cocoa" "-framework WebKit")
elseif(UNIX AND NOT APPLE)
  target_link_libraries(integration-test PRIVATE ${GTK3_LIBRARIES} ${WEBKIT_LIBRARIES})
endif()

# Set output directory
set_target_properties(graft integration-test integration_test_plugin PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/bin
  LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/bin/plugins
)

# Copy integration test assets
add_custom_command(TARGET integration-test POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:integration-test>/tests/integration
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/index.html
    $<TARGET_FILE_DIR:integration-test>/tests/integration/index.html
)

message(STATUS "GRAFT v${PROJECT_VERSION}")
message(STATUS "CMAKE_SYSTEM_PROCESSOR: ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "WebView2 SDK: ${WEBVIEW2_SDK_DIR}")

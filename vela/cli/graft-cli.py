#!/usr/bin/env python3
"""
GRAFT CLI Tool
Usage: graft create <app-name>
       graft create-plugin <plugin-name> --lang <cpp|rust>
       graft version
"""

import argparse
import os
import sys
import json
import shutil
from pathlib import Path

VERSION = "1.0.0"


def create_app(name: str, output_dir: str = "."):
    """Create a new GRAFT app"""
    app_path = Path(output_dir) / name
    app_path.mkdir(parents=True, exist_ok=False)

    # Create app directory
    (app_path / "app").mkdir()

    # Create plugins directory
    (app_path / "plugins").mkdir()
    (app_path / "plugins" / ".gitkeep").touch()

    # Create config
    config = {
        "applicationId": f"com.{name.lower().replace('-', '.')}",
        "version": "1.0.0",
        "startUrl": "app/index.html",
        "window": {
            "title": name,
            "width": 1200,
            "height": 800
        },
        "plugins": []
    }
    with open(app_path / "graft.config.json", "w") as f:
        json.dump(config, f, indent=2)

    # Create index.html
    html = '''<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>''' + name + '''</title>
  <style>
    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
      background: #0f0f1a;
      color: #e0e0e0;
      min-height: 100vh;
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      margin: 0;
    }
    .container {
      background: rgba(255,255,255,0.05);
      padding: 2rem;
      border-radius: 12px;
      max-width: 600px;
      text-align: center;
    }
    h1 { margin-bottom: 1rem; }
    p { color: #a0a0a0; }
  </style>
</head>
<body>
  <div class="container">
    <h1>''' + name + '''</h1>
    <p>Built with GRAFT</p>
  </div>
  <script src="../client/graft.js"></script>
</body>
</html>'''
    with open(app_path / "app" / "index.html", "w") as f:
        f.write(html)

    # Create README
    readme = '''# ''' + name + '''

A GRAFT application.

## Quick Start

1. Run `graft.exe` (requires GRAFT runtime)
2. The app will open in a WebView2 window

## Development

Edit `app/index.html` to build your UI.

## Build

To build a standalone executable, use CMake:
```bash
cd ..
cmake -B build
cmake --build build
```
'''
    with open(app_path / "README.md", "w") as f:
        f.write(readme)

    print(f"GRAFT app created: {app_path}")
    print(f"Run: cd {name} && graft.exe")


def create_plugin(name: str, lang: str, plugins_dir: str = "plugins"):
    """Create a new GRAFT plugin"""
    plugin_path = Path(plugins_dir) / name
    plugin_path.mkdir(parents=True, exist_ok=False)

    if lang == "cpp":
        # Create C++ plugin
        cpp_content = '''#include "graft_plugin.h"
#include <nlohmann/json.hpp>
#include <cstdlib>

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

// Thread-safe result helper
static GraftValue make_result(const json& j) {
    thread_local std::string tl_buffer;
    tl_buffer = j.dump();
    return { tl_buffer.c_str() };
}

extern "C" {

void graft_plugin_init(GraftContext* ctx) {
    g_ctx = ctx;
    g_ctx->log(GRAFT_LOG_INFO, "Plugin initialized: ''' + name + '''");
}

GraftValue graft_plugin_call(const char* method, const char* json_args) {
    json args;
    try { args = json::parse(json_args); }
    catch (...) { return make_result({{"error", "Invalid JSON"}}); }

    std::string m(method);

    if (m == "add") {
        int a = args.value("a", 0);
        int b = args.value("b", 0);
        return make_result({{"result", a + b}});
    }
    else if (m == "multiply") {
        int a = args.value("a", 1);
        int b = args.value("b", 1);
        return make_result({{"result", a * b}});
    }

    return make_result({{"error", "Unknown method: " + m}});
}

void graft_plugin_shutdown() {
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "Plugin shutdown: ''' + name + '''");
    }
}

} // extern "C"
'''
        with open(plugin_path / "plugin.cpp", "w") as f:
            f.write(cpp_content)

        # Create CMakeLists.txt
        cmake_content = f'''cmake_minimum_required(VERSION 3.20)
project({name}Plugin VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(${{CMAKE_SOURCE_DIR}}/sdk ${{CMAKE_SOURCE_DIR}}/lib)

add_library({name} SHARED plugin.cpp)

target_link_libraries({name} PRIVATE)

set_target_properties({name} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${{CMAKE_SOURCE_DIR}}/bin/plugins
    OUTPUT_NAME "{name}"
)
'''
        with open(plugin_path / "CMakeLists.txt", "w") as f:
            f.write(cmake_content)

    elif lang == "rust":
        # Create Cargo.toml
        toml_content = f'''[package]
name = "{name}"
version = "1.0.0"
edition = "2021"

[lib]
crate-type = ["cdylib"]

[dependencies]
serde_json = "1"
'''
        with open(plugin_path / "Cargo.toml", "w") as f:
            f.write(toml_content)

        # Create src/lib.rs
        lib_content = f'''use serde_json::{{json, Value}};
use std::ffi::{{CStr, CString}};
use std::ptr;

#[repr(C)]
pub struct GraftValue {{
    json: *const i8,
}}

#[repr(C)]
pub struct GraftContext {{
    emit_event: extern "C" fn(*const i8, *const i8),
    log: extern "C" fn(i32, *const i8),
    get_config: extern "C" fn(*const i8) -> *const i8,
    version: i32,
}}

#[no_mangle]
pub extern "C" fn graft_plugin_init(ctx: *mut GraftContext) {{
    unsafe {{
        if !ctx.is_null() {{
            ((*ctx).log)(1, CString::new("{name} plugin initialized\\0").unwrap().as_ptr());
        }}
    }}
}}

#[no_mangle]
pub extern "C" fn graft_plugin_call(method: *const i8, json_args: *const i8) -> GraftValue {{
    let mut result_json = String::new();

    unsafe {{
        if !method.is_null() && !json_args.is_null() {{
            let method_str = CStr::from_ptr(method).to_string_lossy().into_owned();
            let args_str = CStr::from_ptr(json_args).to_string_lossy();

            if let Ok(args) = serde_json::from_str::<Value>(&args_str) {{
                match method_str.as_str() {{
                    "add" => {{
                        let a = args.get("a").and_then(|v| v.as_i64()).unwrap_or(0) as i32;
                        let b = args.get("b").and_then(|v| v.as_i64()).unwrap_or(0) as i32;
                        let result = json!({{ "result": a + b }});
                        result_json = result.to_string();
                    }}
                    "multiply" => {{
                        let a = args.get("a").and_then(|v| v.as_i64()).unwrap_or(1) as i32;
                        let b = args.get("b").and_then(|v| v.as_i64()).unwrap_or(1) as i32;
                        let result = json!({{ "result": a * b }});
                        result_json = result.to_string();
                    }}
                    _ => {{
                        let error = json!({{ "error": "Unknown method" }});
                        result_json = error.to_string();
                    }}
                }}
            }}
        }}
    }}

    if result_json.is_empty() {{
        result_json = r#"{{"error": "Unknown error"}}"#.to_string();
    }}

    let c_string = CString::new(result_json).unwrap();
    GraftValue {{ json: c_string.into_raw() }}
}}

#[no_mangle]
pub extern "C" fn graft_plugin_shutdown() {{
    // Cleanup if needed
}}
'''
        # Create src directory
        (plugin_path / "src").mkdir()
        with open(plugin_path / "src" / "lib.rs", "w") as f:
            f.write(lib_content)

        # Create build script
        build_script = '''# Build script for Rust plugin
cargo build --release
copy target\\release\\*.dll ..\\bin\\plugins\\
'''
        with open(plugin_path / "build.ps1", "w") as f:
            f.write(build_script)

    print(f"Plugin created: {plugin_path}")
    print(f"Language: {lang}")
    print(f"To build: cd {name} && {'cargo build --release' if lang == 'rust' else 'cmake --build .'}")


def show_version():
    """Show GRAFT version"""
    print(f"GRAFT CLI v{VERSION}")


def main():
    parser = argparse.ArgumentParser(
        description="GRAFT CLI - Lightweight Desktop App Framework",
        formatter_class=argparse.RawDescriptionHelpFormatter
    )

    subparsers = parser.add_subparsers(dest="command", help="Available commands")

    # create command
    create_parser = subparsers.add_parser("create", help="Create a new GRAFT app")
    create_parser.add_argument("name", help="App name")
    create_parser.add_argument("-o", "--output", default=".", help="Output directory")

    # create-plugin command
    plugin_parser = subparsers.add_parser("create-plugin", help="Create a new plugin")
    plugin_parser.add_argument("name", help="Plugin name")
    plugin_parser.add_argument("--lang", choices=["cpp", "rust"], default="cpp", help="Plugin language")

    # version command
    subparsers.add_parser("version", help="Show version")

    args = parser.parse_args()

    if args.command == "create":
        create_app(args.name, args.output)
    elif args.command == "create-plugin":
        create_plugin(args.name, args.lang)
    elif args.command == "version":
        show_version()
    else:
        parser.print_help()


if __name__ == "__main__":
    main()
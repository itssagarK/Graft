import argparse
import os
import sys
import pathlib
import textwrap
import json

VERSION = "0.1.0-alpha"

def create_app(name):
    path = pathlib.Path(name)
    if path.exists():
        print(f"Error: Folder {name} already exists.")
        return

    os.makedirs(path / "app")
    os.makedirs(path / "plugins")
    
    with open(path / "app" / "index.html", "w") as f:
        f.write(textwrap.dedent(f"""
            <!DOCTYPE html>
            <html>
            <head>
                <meta charset="UTF-8">
                <title>{name}</title>
                <style>
                    body {{ font-family: sans-serif; background: #0f172a; color: white; padding: 2rem; }}
                    .card {{ background: #1e293b; padding: 1.5rem; border-radius: 8px; border: 1px solid #334155; }}
                </style>
            </head>
            <body>
                <div class="card">
                    <h1>Hello Graft!</h1>
                    <p>Your high-performance native-web app is ready.</p>
                </div>
                <script src="../graft.js"></script>
                <script>
                    console.log("Graft app initialized");
                </script>
            </body>
            </html>
        """))

    with open(path / "graft.config.json", "w") as f:
        config = {
            "applicationId": f"com.example.{name.replace(' ', '.')}",
            "window": {
                "title": name,
                "width": 800,
                "height": 600
            }
        }
        f.write(json.dumps(config, indent=4))

    with open(path / "plugins/.gitkeep", "w") as f: f.write("")
    
    print(f"Graft app '{name}' created! Run: graft.exe from the {name} folder")

def create_plugin(name, lang):
    plugin_path = pathlib.Path("plugins") / name
    if plugin_path.exists():
        print(f"Error: Plugin {name} already exists.")
        return
    
    os.makedirs(plugin_path)
    
    if lang == "cpp":
        with open(plugin_path / "plugin.cpp", "w") as f:
            f.write(textwrap.dedent("""
                #include "../../sdk/graft_plugin.h"
                #include <nlohmann/json.hpp>
                
                using json = nlohmann::json;

                extern "C" {
                    void graft_plugin_init(GraftContext* ctx) {
                        ctx->log(GRAFT_LOG_INFO, "Plugin initialized");
                    }
                    
                    GraftValue graft_plugin_call(const char* method, const char* json_args) {
                        return { "{\\"ok\\": true}" };
                    }
                    
                    void graft_plugin_shutdown() {}
                }
            """))
    elif lang == "rust":
        os.makedirs(plugin_path / "src")
        with open(plugin_path / "Cargo.toml", "w") as f:
            f.write(textwrap.dedent(f"""
                [package]
                name = "{name}"
                version = "0.1.0"
                edition = "2021"

                [lib]
                crate-type = ["cdylib"]

                [dependencies]
                serde_json = "1"
            """))
        with open(plugin_path / "src" / "lib.rs", "w") as f:
            f.write(textwrap.dedent("""
                use std::os::raw::c_char;
                use std::ffi::CStr;

                #[repr(C)]
                pub struct GraftValue {
                    pub json: *const c_char,
                }

                #[no_mangle]
                pub extern "C" fn graft_plugin_call(_m: *const c_char, _a: *const c_char) -> GraftValue {
                    // Simple "ok" response
                    GraftValue { json: "{\\"ok\\": true}\\0".as_ptr() as *const c_char }
                }
            """))

    print(f"Plugin template for {name} ({lang}) created in {plugin_path}")

def main():
    parser = argparse.ArgumentParser(description="Graft CLI Tool")
    parser.add_argument("-v", "--version", action="store_true", help="Show version info")
    subparsers = parser.add_subparsers(dest="command")

    create_parser = subparsers.add_parser("create")
    create_parser.add_argument("name")

    plugin_parser = subparsers.add_parser("create-plugin")
    plugin_parser.add_argument("name")
    plugin_parser.add_argument("--lang", choices=["cpp", "rust"], default="cpp")

    subparsers.add_parser("version")

    args = parser.parse_args()
    
    if args.version or args.command == "version":
        print(f"Graft CLI v{VERSION}")
        return

    if args.command == "create":
        create_app(args.name)
    elif args.command == "create-plugin":
        create_plugin(args.name, args.lang)
    else:
        parser.print_help()

if __name__ == "__main__":
    main()

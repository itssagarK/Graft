# Contributing to Graft

First off, thank you for considering contributing to Graft! It's people like you who make Graft a great tool for everyone.

## How Can I Contribute?

### Reporting Bugs
- Use the **Bug Report** template to report any issues.
- Provide as much detail as possible, including your OS, Graft version, and steps to reproduce.

### Suggesting Enhancements
- Use the **Feature Request** template.
- Explain why this enhancement would be useful to most Graft users.

### Your First Code Contribution
Looking for a place to start? Check out our **Good First Issues** in the GitHub Issues tab. These are specifically selected to help you get familiar with the codebase.

Current Good First Issues include:
1.  **Standardize Plugin Naming**: Clean up old 'Vela' references.
2.  **Implement `window.setTitle`**: Connect the IPC handler to the native window.
3.  **Add `getHomeDir` to OS Plugin**: Expand the native OS capabilities.
4.  **Secure Router Errors**: Use JSON objects instead of manual strings.
5.  **Add `--version` to CLI**: Improve the developer experience.
6.  **Configurable HTTP Port**: Link the config file to the server logic.
7.  **Restrict HTTP to Localhost**: Improve out-of-the-box security.
8.  **Doxygen for SDK**: Document the core plugin ABI.
9.  **Native Window Controls**: Implement minimize/maximize logic.
10. **Hardened URL Decoding**: Improve string utility robustness.

## Style Guides

### C++ Style
- Follow the existing indentation and naming conventions (snake_case for functions/variables).
- Use RAII wherever possible.
- Avoid raw pointers if `std::unique_ptr` or `std::shared_ptr` can be used.

### JavaScript/TypeScript Style
- Use TypeScript for all client-side logic.
- Prefer async/await over raw Promises.

## Development Setup

1. Clone the repo: `git clone https://github.com/itssagarK/Graft.git`
2. Install dependencies:
   - Windows: Visual Studio 2022 + Desktop C++ Workload.
   - Linux: `libgtk-3-dev`, `libwebkit2gtk-4.0-dev`.
   - macOS: Xcode.
3. Build using CMake:
   ```bash
   mkdir build
   cd build
   cmake ..
   cmake --build . --config Release
   ```

## Pull Request Process

1. Create a new branch for your feature or bugfix.
2. Ensure your code compiles on at least one platform (ideally all).
3. Update the `CHANGELOG.md` with your changes.
4. Submit the PR and wait for review!

Happy hacking! 🌳

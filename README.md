# GameHub UWP

GameHub is an experimental Xbox Developer Mode game-library and compatibility-runtime project.

## Target architecture

- Native C++ application for Xbox UWP / packaged deployment.
- Two rendering paths under investigation: Direct3D 11 and Direct3D 12.
- Mesa3D OpenGL integration, subject to a compatible Xbox UWP build and graphics backend.
- GLFW integration through a platform adaptation for CoreWindow; upstream Win32 GLFW is not assumed to work unchanged in UWP.
- Library adapters for Steam and Epic Games. These adapters must use supported APIs and local metadata; desktop launcher binaries are not assumed to run on Xbox.
- Experimental Windows compatibility runtime based on Wine/WoW64, with PE32 and PE32+ (PE64) inspection and later loader work.
- JIT x86/x64 is a research goal, gated by Xbox UWP dynamic-code, memory-protection, ABI, and packaging restrictions.

## Important platform constraints

This repository does **not** claim that arbitrary Windows games, Steam, or Epic Games Launcher can run on Xbox. Xbox Developer Mode is a restricted UWP environment, not unrestricted desktop Windows. Compatibility depends on each game's APIs, CPU architecture, graphics interfaces, DRM, anti-cheat, services, and available system calls.

The first runtime milestone is a safe PE file inspector. It parses executable metadata only; it does not map, execute, or JIT untrusted binaries.

## Repository layout

- `src/pe/`: bounds-checked PE32 / PE32+ metadata parser.
- `tools/pe-inspect/`: host-side command-line inspection tool for development and tests.
- `docs/ARCHITECTURE.md`: component boundaries and Xbox implementation plan.\n- `docs/WINE_PORT.md`: Wine port feasibility, host requirements, and integration milestones.

## Build the PE inspection tool

Requires CMake 3.20+ and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build --config Release
```

Run:

```sh
./build/pe-inspect path/to/program.exe
```

On Windows, the executable is normally `build\\tools\\pe-inspect\\Release\\pe-inspect.exe` with a multi-configuration generator.

## Current status

The repository is being initialized. The PE inspector is a development foundation, not yet a Windows compatibility runtime or an Xbox-installable app. Wine is currently a porting plan only; no Wine binaries or Xbox host adaptation are integrated.

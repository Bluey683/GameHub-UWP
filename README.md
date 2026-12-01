# GameHub UWP

GameHub is an experimental Xbox Developer Mode game-library and compatibility-runtime project.

## Target architecture

- Native C++ application for Xbox UWP / packaged deployment.
- Two rendering paths under investigation: Direct3D 11 and Direct3D 12.
- Mesa3D OpenGL integration, subject to a compatible Xbox UWP build and graphics backend.
- GLFW integration through a platform adaptation for CoreWindow; upstream Win32 GLFW is not assumed to work unchanged in UWP.
- Library adapters for Steam and Epic Games. These adapters must use supported APIs and local metadata; desktop launcher binaries are not assumed to run on Xbox.
- Experimental Windows compatibility runtime based on Wine/WoW64, with PE32 and PE32+ (PE64) inspection and later loader work.
- JIT orchestration scaffold for x86 and x64 guests, with a bounded cache and a platform backend interface. Dynamic code is disabled by default pending Xbox UWP validation.

## Important platform constraints

This repository does **not** claim that arbitrary Windows games, Steam, or Epic Games Launcher can run on Xbox. Xbox Developer Mode is a restricted UWP environment, not unrestricted desktop Windows. Compatibility depends on each game's APIs, CPU architecture, graphics interfaces, DRM, anti-cheat, services, and available system calls.

The PE inspector parses executable metadata only; the experimental mapper copies PE headers/sections into read/write memory, applies x86/x64 base relocations, resolves normal and RVA-based delay imports, and inspects TLS callback metadata without invoking it. An explicit API-set alias table, x86/x64 initial CPU-context builder, and Wine-to-JIT bridge are present. The bridge currently reaches the existing JIT policy gate; dynamic code remains disabled by default. The bootstrap pipeline sequences mapping, relocation, normal/delay imports, TLS metadata inspection, and initial CPU-context creation, then leaves the image prepared but not running. None of these components creates a runnable Windows process or executes guest code.

## Repository layout

- `src/pe/`: bounds-checked PE32 / PE32+ metadata parser.
- `src/runtime/jit/`: policy-gated x86/x64 JIT orchestration scaffold.
- `src/runtime/wine/`: fail-closed WineHost capability contract, read/write-only virtual-memory adapter, and basic thread/synchronization wrappers, and app-data file descriptor I/O, packaged DLL loading, basic IPv4 TCP sockets, a C++ exception boundary, cooperative signal queue, PE32/PE64 guest-process lifecycle registry, bounded PE section mapper, TLS metadata inspector, explicit API-set alias table, CPU-context builder, integrated guest-image bootstrap pipeline, and JIT bridge; includes a guest module/export metadata registry with explicit SYSTEM/BUILTIN/GUEST/UNAVAILABLE routes; no guest PE execution backend or Wine runtime is integrated yet.
- `src/platform/winrt/`: optional C++/WinRT adapter with CoreDispatcher scheduling, cancellable thread-pool operations, read-only UWP package identity and Local/Roaming/Temporary ApplicationData paths; reports unavailable when required C++/WinRT headers are not present.
- `tools/pe-inspect/`: host-side command-line inspection tool for development and tests.
- `docs/ARCHITECTURE.md`: component boundaries and Xbox implementation plan.
- `docs/WINE_PORT.md`: Wine port feasibility, host requirements, and integration milestones.
- `docs/TIRAMISU_INTEGRATION.md`: source-level assessment of the Tiramisu Xbox UWP runtime, overlap analysis, staged integration plan, and MIT/third-party license requirements.
- `docs/JIT_DESIGN.md`: JIT architecture, safety gates, and required validation.

## Build

Requires CMake 3.20+ and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build --config Release
```

Run the PE inspector:

```sh
./build/pe-inspect path/to/program.exe
```

## Current status

The PE inspector, WinRT adapter, and JIT orchestration scaffold are development foundations, not an Xbox-installable compatibility runtime. WinRT support includes package identity and sandboxed ApplicationData path discovery, but remains an adapter rather than a complete Xbox application shell; account access, package activation orchestration, and arbitrary WinRT API forwarding are not implemented. Wine remains a porting plan; only a fail-closed WineHost capability scaffold and metadata-only guest-process registry and a read/write-only PE section mapper are present, with no POSIX compatibility implementation, guest process executor, or Wine binaries. The CPU context is metadata-only; TLS callbacks are enumerated but not invoked; API-set aliases must be supplied explicitly; and the JIT bridge returns `DisabledByPolicy` by default. No executable-memory backend is installed.


## Planned in-app GameHub experience

The target product is the GameHub Xbox app itself: an in-app game library and ZIP import portal, advisory Unreal Engine 4/5 and Unity detection, per-game compatibility reports, configurable Xbox-controller/keyboard/mouse mapping, and a GameHub-rendered virtual desktop. Steam and Epic support must use permitted official account/library/download flows; their desktop launchers are not assumed to run in Xbox UWP. These are product goals, not completed features. See [docs/GAMEHUB_APP_EXPERIENCE.md](docs/GAMEHUB_APP_EXPERIENCE.md) for the architecture, security requirements and implementation stages.

# GameHub architecture

## Application shell

The eventual Xbox package will use a native C++ UWP application shell and CoreApplication/CoreWindow lifecycle. A desktop Win32 window and a UWP CoreWindow are different hosting environments; code must select the appropriate platform backend at compile time.

Requested two-view design:

| View | Intended role | Graphics path |
|---|---|---|
| View 1 | Steam library UI | Direct3D 11 |
| View 2 | Epic Games library UI | Direct3D 12 |

Whether two independently visible CoreWindow views are supported in the target Xbox app lifecycle must be validated on-device. The design must fall back to one view with switchable renderers if the platform does not permit simultaneous presentation.

## WinRT platform adapter

`src/platform/winrt/` provides a small C++/WinRT boundary that can initialize and shut down the calling thread's WinRT apartment and create/normalize `Windows.Foundation.Uri` values. The public header does not expose WinRT projection types, so non-Windows development builds can compile and report `BackendUnavailable`. The adapter is deliberately opt-in at compile time when `winrt/Windows.Foundation.h` is available. Initialize and shut down on the same thread; do not call apartment shutdown while WinRT objects from that apartment remain in use.

This is a foundation, not a complete WinRT implementation or a guarantee that every Windows Runtime class is available to an Xbox UWP package. Each API must be checked against the Xbox/UWP contract and package capabilities. The application shell, CoreWindow dispatch, async operation orchestration, storage, and controller APIs remain separate follow-up integrations.

## Graphics

- D3D11 renderer: independent device, swap chain, resources, and presentation.
- D3D12 renderer: independent device, command queue, allocator, command list, fences, resources, and swap chain.
- Mesa3D: OpenGL implementation/backend must be built specifically for the target UWP environment. A desktop Mesa build cannot simply be copied into the package.
- GLFW: upstream Win32 backend is not a CoreWindow backend. A dedicated platform layer or maintained fork is required. Keep window/input abstractions separate from the renderer.

## Windows compatibility runtime

Planned layers:

1. PE parser and architecture validation.
2. PE loader and image mapping.
3. Wine user-mode API compatibility, subject to a separately implemented Xbox/UWP host adaptation.
4. WoW64 support for 32-bit Windows applications on an x64 host.
5. DLL search/loading and import resolution.
6. POSIX host facilities expected by Wine, mapped only to documented and permitted Xbox UWP APIs.
7. Virtual memory and thread/process abstractions.
8. CPU translation/JIT only if Xbox UWP permits the required executable-memory model.
9. Graphics and audio translation/adaptation.

PE32 means the 32-bit optional-header format (normally x86); PE32+ is the 64-bit optional-header format (normally x64). File format support alone does not imply that an executable can run.

## Wine port feasibility

Upstream Wine is primarily designed to run Windows applications on POSIX hosts. It is not a drop-in runtime for a Windows UWP application. An Xbox port would require a substantial host layer for Wine's expected POSIX process, thread, memory, synchronization, filesystem, socket, and dynamic-loading facilities, plus adapted graphics/audio drivers. Xbox UWP may not expose all required facilities. See [WINE_PORT.md](WINE_PORT.md).

## JIT subsystem

The initial x86/x64 JIT orchestration scaffold is in `src/runtime/jit/`. It provides architecture selection, policy checks, a bounded block cache, and an abstract compiler backend. It does not yet decode instructions, translate CPU semantics, allocate executable memory, or execute generated code. JIT is disabled by default until the target Xbox UWP executable-memory and instruction-cache behavior is validated. See [JIT_DESIGN.md](JIT_DESIGN.md).

## Security and platform feasibility

JIT compilation requires executable memory and correct instruction-cache handling. The implementation must follow the platform's permitted memory-protection transitions and must never assume unrestricted VirtualAlloc/VirtualProtect behavior. Do not disable platform security or attempt to bypass package restrictions. If dynamic code is prohibited or unavailable, use an interpreter or a supported precompiled path.

## Store integrations

Steam and Epic support is not equivalent to embedding their desktop clients. Prefer official, documented account/library interfaces where available, user-authorized authentication, and metadata-only library views. Launching a PC game requires a separately validated execution path and may be impossible for games requiring unsupported Windows services, kernel drivers, DRM, or anti-cheat.

## Milestones

- [x] Initialize repository documentation and PE inspection foundation.
- [ ] Add PE parser unit tests and malformed-file corpus.
- [ ] Create Xbox UWP application shell and package manifest.
- [ ] Validate CoreWindow lifecycle and controller input on Xbox.
- [ ] Validate D3D11 and D3D12 renderers independently.
- [ ] Evaluate Mesa3D UWP build feasibility.
- [ ] Evaluate GLFW CoreWindow platform adaptation.
- [ ] Evaluate Wine 11.0 host requirements and Xbox UWP feasibility.
- [ ] Prototype a minimal WineHost abstraction using only documented UWP APIs.
- [ ] Build and package an Xbox-compatible Wine runtime.
- [ ] Validate Wine WoW64 PE32 and PE64 smoke tests.
- [x] Add policy-gated x86/x64 JIT orchestration scaffold.
- [ ] Implement and validate an instruction decoder and x86/x64 translator.
- [ ] Validate Xbox executable-memory policy before enabling a native JIT backend.
- [ ] Add an interpreter fallback and differential CPU tests.
- [ ] Add Steam/Epic Games library metadata adapters.

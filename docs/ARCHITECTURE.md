# GameHub architecture

## Application shell

The eventual Xbox package will use a native C++ UWP application shell and CoreApplication/CoreWindow lifecycle. A desktop Win32 window and a UWP CoreWindow are different hosting environments; code must select the appropriate platform backend at compile time.

Requested two-view design:

| View | Intended role | Graphics path |
|---|---|---|
| View 1 | Steam library UI | Direct3D 11 |
| View 2 | Epic Games library UI | Direct3D 12 |

Whether two independently visible CoreWindow views are supported in the target Xbox app lifecycle must be validated on-device. The design must fall back to one view with switchable renderers if the platform does not permit simultaneous presentation.

## Graphics

- D3D11 renderer: independent device, swap chain, resources, and presentation.
- D3D12 renderer: independent device, command queue, allocator, command list, fences, resources, and swap chain.
- Mesa3D: OpenGL implementation/backend must be built specifically for the target UWP environment. A desktop Mesa build cannot simply be copied into the package.
- GLFW: upstream Win32 backend is not a CoreWindow backend. A dedicated platform layer or maintained fork is required. Keep window/input abstractions separate from the renderer.

## Windows compatibility runtime

Planned layers:

1. PE parser and architecture validation.
2. PE loader and image mapping.
3. Wine user-mode API compatibility.
4. WoW64 support for 32-bit Windows applications on an x64 host.
5. DLL search/loading and import resolution.
6. Virtual memory and thread/process abstractions.
7. CPU translation/JIT only if Xbox UWP permits the required executable-memory model.
8. Graphics and audio translation/adaptation.

PE32 means the 32-bit optional-header format (normally x86); PE32+ is the 64-bit optional-header format (normally x64). File format support alone does not imply that an executable can run.

## JIT security and platform feasibility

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
- [ ] Evaluate Wine/WoW64 build and required UWP APIs.
- [ ] Prototype PE loading only after sandbox and memory constraints are validated.
- [ ] Evaluate JIT feasibility; retain interpreter fallback.
- [ ] Add Steam/Epic Games library metadata adapters.

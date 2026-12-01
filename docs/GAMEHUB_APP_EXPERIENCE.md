# GameHub in-app experience: game portal, stores, input and virtual desktop

## Product goal

GameHub is intended to be the Xbox-facing application. The user opens GameHub from Xbox Developer Mode and uses its own screens to import, organize, configure and launch supported content. A separate Windows desktop executable is not the primary entry point.

This document defines the application architecture and delivery gates. It does not claim that the features below are already implemented or that arbitrary PC games can run on Xbox.

## Main application areas

1. **Library** — installed/imported titles, metadata, artwork, launch profile, engine/architecture detection and compatibility status.
2. **Web Import** — an in-app web-style portal and a native file picker for importing a user-owned ZIP package. The import pipeline validates the archive, rejects path traversal and unsafe entries, extracts into the app's LocalFolder, scans for executable candidates and records the selected launch target. A browser upload page is optional; the Xbox app must not depend on exposing an unauthenticated network upload server.
3. **Compatibility** — PE32/PE32+ inspection, runtime selection, dependency report and a per-game compatibility profile.
4. **Input** — Xbox controller, keyboard and mouse input; per-game virtual controller mapping when a title has no usable controller support. Mapping must be configurable and must not pretend that a virtual mapping is equivalent to native gamepad support.
5. **Stores** — Steam and Epic account/store integrations through supported web/API flows where available. GameHub may show library metadata and official install/download hand-offs only when permitted. The Windows desktop Steam/Epic launchers are not assumed to run inside Xbox UWP, and GameHub must not bypass DRM, account security, anti-cheat or store restrictions.
6. **Virtual Desktop** — an in-app workspace with windows/panels, pointer, focus, on-screen keyboard and virtual mouse. This is a GameHub UI surface, not a hidden Windows desktop or unrestricted Win32 shell.
7. **Runtime** — Wine/Win32 compatibility services hosted by GameHub, subject to Xbox UWP capabilities and explicit execution-backend validation.

## Proposed component boundaries

- `GameHubApp`: packaged UWP application entry point, lifecycle, navigation and CoreWindow event loop.
- `GameLibrary`: title records, metadata, launch profiles and persistence.
- `ZipImportService`: picker-based ZIP intake, archive validation, extraction and executable discovery.
- `EngineDetector`: heuristic identification of Unreal Engine 4, Unreal Engine 5 and Unity from package layout and known metadata. Detection is advisory, not a compatibility guarantee.
- `CompatibilityReport`: PE architecture, imports, graphics/API requirements and unsupported-feature reporting.
- `InputRouter`: keyboard, mouse, Xbox controller and per-title mapping profiles.
- `VirtualDesktop`: in-app window/panel manager, cursor state, focus and virtual pointer.
- `StoreAdapters`: separate Steam and Epic metadata/account adapters using supported endpoints and explicit user sign-in. No embedded desktop launcher assumption.
- `WineRuntime`: in-process runtime facade; must report unavailable until its guest execution, Win32 API and memory backends are implemented and validated.
- `PlatformServices`: WinRT Storage, CoreWindow, async operations and permitted network APIs.

## Import security requirements

- Use the WinRT file picker or another user-consented StorageFile flow.
- Keep extracted content under the app's sandboxed LocalFolder.
- Normalize every archive path and reject absolute paths, drive prefixes, parent traversal, alternate-stream syntax and entries escaping the destination.
- Enforce configurable limits for compressed size, expanded size, entry count and nesting.
- Do not auto-run an imported executable. Show the detected file, architecture, publisher/signature information when available and compatibility report first.
- Treat imported archives and metadata as untrusted input.

## Engine and runtime compatibility

Engine detection should report one of: Unreal Engine 4, Unreal Engine 5, Unity, Unknown, or Mixed/Uncertain. It should also report confidence and evidence. It must never display “supported” based on engine detection alone.

Each launch profile must be evaluated independently for:
- PE32 x86 or PE32+ x64 guest architecture;
- required Win32/WinRT APIs and DLL imports;
- Direct3D/OpenGL/Vulkan requirements and available Xbox UWP graphics backend;
- CPU features and executable-memory/JIT policy;
- DRM, anti-cheat, online services and launcher dependencies;
- memory and storage requirements.

## Store integration boundaries

Steam and Epic support is split into account/library metadata, user-authorized download/install flows, and game launch compatibility. Store authentication must use official supported flows and never collect passwords directly in GameHub. A successful store sign-in or download does not imply that the resulting desktop game can execute on Xbox. Do not bundle or launch desktop Steam/Epic binaries unless a separately validated and permitted UWP-compatible implementation exists.

## Virtual desktop and controls

The virtual desktop is a GameHub-rendered workspace inside the app. It can provide a cursor and virtual mouse for navigating GameHub panels and supported in-app surfaces. It cannot promise to inject arbitrary mouse/keyboard events into every guest game: that requires a validated input bridge.

Input mapping profiles should support:
- Xbox controller buttons and sticks mapped to keyboard keys and mouse actions;
- dead zones, sensitivity, toggle/hold behavior and per-game profiles;
- physical keyboard and mouse passthrough where the platform exposes them;
- on-screen keyboard and pointer fallback;
- clear indication when a game does not accept a particular input route.

## Delivery stages

1. **App shell** — packaged UWP entry point, CoreWindow lifecycle, navigation, settings and LocalFolder setup.
2. **Library and ZIP import** — safe import, extraction, executable discovery and persistence.
3. **Compatibility report** — PE32/PE32+ and UE4/UE5/Unity detection with evidence and warnings.
4. **Input and virtual desktop** — controller/keyboard/mouse router, virtual cursor and configurable mapping profiles.
5. **Store adapters** — official sign-in/library metadata and permitted user-consented install flows.
6. **Runtime integration** — load Wine/runtime services in-process and validate each host capability on actual Xbox hardware.
7. **Game-by-game validation** — compatibility matrix, performance, memory, suspend/resume and failure reporting.

## Current repository status

The current repository is a C++ research/library scaffold. It has PE parsing, a WinRT adapter, JIT orchestration and Wine host/loader scaffolding. It does not yet contain a packaged UWP app shell, navigation UI, ZIP extraction service, engine detector, input router, virtual desktop, Steam/Epic adapters or a guest-code execution backend. The first deliverable must therefore be the real app shell and its service interfaces, not a claim of finished game compatibility.

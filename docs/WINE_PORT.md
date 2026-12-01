# Wine integration plan for GameHub Xbox

## Status: research and porting plan (not an integrated Wine build)

GameHub targets Xbox Developer Mode / UWP. Upstream Wine is primarily a compatibility layer for Windows applications on POSIX operating systems. It is not a drop-in DLL that can be linked into a normal WinRT/UWP C++ application. Building upstream Wine with MSVC and calling its loader from a UWP app is not a valid integration strategy.

A real Xbox port would need a substantial host-compatibility layer that supplies or adapts the POSIX facilities Wine expects, including process and thread behavior, signals/exception handling, virtual memory, file descriptors, dynamic loading, synchronization, sockets, and filesystem semantics. It would also need to replace or adapt host-specific graphics, audio, input, and window-system drivers. Xbox UWP restrictions may make some required facilities unavailable.

## Current implementation checkpoint

**Milestone 1 started: WineHost feasibility contract.** The repository now contains:
- `src/runtime/wine/WineHost.h/.cpp`: a platform-neutral capability model for virtual memory, threads, synchronization, file descriptors, dynamic loading, sockets, signals/exceptions, process creation, filesystem access, and executable memory;
- a fail-closed initialization result (`FeasibilityNotValidated`); no capability is reported as available;
- `tests/WineHostTests.cpp`: tests for the conservative default state;
- a CMake target named `gamehub_wine_host`.

This is an interface and safety scaffold only. It does not implement POSIX, load Wine, launch PE files, or enable JIT. The test target has been added but has not yet been built or run.

### Virtual-memory milestone

The first virtual-memory adapter is now present in `src/runtime/wine/WineVirtualMemory.h/.cpp`.

- Windows builds call `VirtualAlloc(MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)` and release with `VirtualFree(MEM_RELEASE)`.
- The interface rejects zero-byte allocations and null releases.
- Non-Windows builds return `BackendUnavailable`.
- Only read/write data pages are supported. There is no executable-memory allocation, no `PAGE_EXECUTE*`, and no protection-change API.
- A successful Windows API call is not proof that the same behavior is permitted by an Xbox UWP package. Xbox deployment and runtime behavior still require validation.

The CMake test target `gamehub-wine-vm-tests` checks argument handling and, on Windows, a small read/write allocation. It has not yet been built or run in this change.

### Threading and synchronization milestone

Added `src/runtime/wine/WineThreading.h/.cpp`:
- `WineThread` starts and joins a host thread and supports cooperative stop requests through an atomic flag.
- `WineSynchronization` provides mutex acquisition and condition-variable wait/notify operations.
- Thread callbacks must check the stop flag; the host never force-terminates a thread.
- Thread creation failures are reported as `BackendUnavailable`.

The implementation currently uses the C++ standard-library threading primitives. This is a development abstraction, not a claim that all required Wine pthread semantics or Xbox UWP threading behavior are satisfied. It does not implement POSIX pthreads, signals, process semantics, or guest-thread scheduling. Xbox UWP compilation and runtime behavior still need validation. The CMake target `gamehub-wine-threading-tests` was added but has not yet been built or run.

### File descriptors and I/O milestone

Added `src/runtime/wine/WineFileDescriptors.h/.cpp`:
- descriptor-style `Open`, `Read`, `Write`, `Close`, and `CloseAll`;
- Windows backend uses `CreateFile2`, `ReadFile`, `WriteFile`, and `CloseHandle`;
- callers provide the package app-data directory (normally the WinRT `ApplicationData::Current().LocalFolder().Path()`);
- only leaf filenames are accepted; absolute paths, separators, drive-colon syntax, dot entries, and control characters are rejected;
- non-Windows builds return `BackendUnavailable`.

This is a narrow app-data file adapter, not a complete POSIX file-descriptor implementation: it has no pipes, sockets, inheritance, asynchronous I/O, seek/append API, or Wine fd-server semantics. The Xbox UWP availability of the selected Win32 file APIs and the package LocalFolder path must be validated on-device. The CMake target `gamehub-wine-file-tests` was added but has not yet been built or run.

### Dynamic-library loading milestone

Added `src/runtime/wine/WineModuleLoader.h/.cpp`:
- `LoadPackaged` loads a DLL by leaf name through Windows `LoadPackagedLibrary`;
- `GetSymbol` resolves an exported symbol with `GetProcAddress`;
- `Unload` and `UnloadAll` release module references;
- DLL names must end in `.dll` and cannot contain path separators, drive syntax, or control characters;
- non-Windows builds report `BackendUnavailable`.

The loader is intentionally limited to DLLs in the trusted application package/dependency graph. It does not load arbitrary DLLs from user-writable folders, implement Wine's `dlopen`/ELF loader, map PE images manually, resolve PE imports for guest processes, or execute guest code. Xbox UWP package dependency and API behavior must be tested on-device. The CMake target `gamehub-wine-module-tests` was added but has not yet been built or run.

### Network sockets milestone

Added `src/runtime/wine/WineSockets.h/.cpp`:
- IPv4 TCP socket creation, connect, bind/listen, accept, send, receive, and close;
- Windows backend uses Winsock 2 and CMake links `ws2_32`;
- numeric IPv4 addresses only; DNS, IPv6, UDP, TLS, nonblocking/event I/O, and Wine's full socket/fd semantics are not implemented;
- non-Windows builds report `BackendUnavailable`.

The adapter does not grant network permission. Xbox/UWP use requires the appropriate package capabilities (for example, outbound internet access or private-network access where applicable), plus on-device validation. Blocking socket calls may block the calling thread; callers must not run them on the UI dispatcher. The CMake target `gamehub-wine-socket-tests` was added but has not yet been built or run.

### Exception boundary and cooperative signals milestone

Added `WineExceptionBoundary.h/.cpp` and `WineSignalRouter.h/.cpp`:
- the exception boundary catches standard and unknown C++ exceptions at an explicit host-callback boundary;
- Win32 error codes and HRESULT values can be represented in a common diagnostic record;
- a bounded, thread-safe application signal queue supports `Interrupt`, `Terminate`, `User1`, and `User2`;
- signal handlers run only when the application explicitly calls `DispatchPending`, and handler exceptions are contained.

This is deliberately not POSIX signal emulation. It does not catch access violations/SEH, install global exception filters, translate CPU faults, or deliver asynchronous OS signals. The queue is cooperative and must be polled by the host. Full Wine signal and exception semantics remain unimplemented and may not be available in Xbox UWP. CMake test targets `gamehub-wine-exception-tests` and `gamehub-wine-signal-tests` were added but have not been built or run.

### PE32/PE64 guest-process lifecycle milestone

Added `src/runtime/wine/WineGuestProcess.h/.cpp` and `tests/WineGuestProcessTests.cpp`:
- validates the PE machine/format pair for I386 PE32 and AMD64 PE32+;
- registers a bounded-by-memory process metadata record with a unique ID, architecture, image name, entry-point RVA, and image size;
- exposes query/list operations and explicit lifecycle transitions for stop, exit, and failure;
- `Start` intentionally returns `ProcessBackendUnavailable` and leaves the record in `Prepared` because no guest PE loader, import resolver, address-space mapper, CPU context, or execution backend exists.

This is process bookkeeping only, not process creation in the Windows/Wine sense. It does not launch arbitrary EXE files, map PE sections, resolve imports, create guest threads, implement WoW64, or run x86/x64 code. The CMake target `gamehub-wine-process-tests` was added; tests have not yet been built or run. The manager is currently intended for single-threaded orchestration and is not internally synchronized.

### PE32/PE64 image mapping milestone

Added `WinePeImageLoader.h/.cpp` and `tests/WinePeImageLoaderTests.cpp`:
- accepts already-parsed PE metadata plus the original file bytes;
- validates image-size limit (256 MiB), entry-point range, section raw-file bounds, virtual-image bounds, and section overlap;
- reserves read/write memory through the existing `WineVirtualMemory` adapter, zeroes the image buffer, and copies each section's raw bytes to its virtual address;
- releases the mapped allocation through the same virtual-memory adapter.

This is an early section mapper, not a complete Windows PE loader. It now copies bounded PE headers and section data, supports x86 `IMAGE_REL_BASED_HIGHLOW` and x64 `IMAGE_REL_BASED_DIR64` base relocations against an explicit guest virtual load address, walks normal import descriptors/thunks, and resolves RVA-based delay-import descriptors through a caller-supplied resolver that returns guest virtual addresses. PE directory parsing now records the delay-import directory (index 13), and the parser checks minimum PE32/PE32+ optional-header sizes before reading architecture-specific fields. It validates directory bounds, thunk termination, names/ordinals, relocation blocks, and PE32 address width. VA-based delay-import descriptors, ARM relocations, forwarded exports, Windows API-set namespace parsing, TLS callback invocation, unwind registration, final per-section protections, and CPU context execution are not implemented. An explicit API-set contract-to-module table is available, but aliases must be populated by the application; it does not discover the Windows API-set schema. TLS callback VAs can be enumerated with a bounded scan, but callbacks are never called. Delay-import support is limited to RVA-based descriptors (`dlattrRva`); it is explicit and is not automatically invoked by `Load`. The resolver must provide guest addresses, not host pointers; PE32 results must fit in 32 bits. Memory remains read/write and non-executable. On non-Windows hosts the current memory backend returns `BackendUnavailable`. Xbox UWP behavior remains unvalidated. The CMake target `gamehub-wine-pe-loader-tests` was expanded but has not been built or run.

## Proposed version baseline

Evaluate upstream Wine 11.0 first. Its release notes describe the new WoW64 architecture as fully supported, allowing 32-bit Windows applications to run in a 64-bit host environment. This is a useful PE32-on-x64 baseline, but it does not prove compatibility with Xbox or UWP.

- Upstream project: https://gitlab.winehq.org/wine/wine
- Wine 11.0 source: https://dl.winehq.org/wine/source/11.0/wine-11.0.tar.xz
- Wine 11.0 release notes: https://list.winehq.org/hyperkitty/list/wine-releases%40list.winehq.org/message/UL6L2GJ55VYUJ5KUMBZ3TZSXRFJ52QG6/

Do not copy a Linux Wine binary or Linux-built DLLs into the Xbox package. A compatible host port and a reproducible build are required.

## Target component boundaries

```text
GameHub/
  src/
    WinRT/                 # UWP app lifecycle, CoreWindow, Storage
    Win32/                 # GameHub's own supported Win32 helpers
    Runtime/
      WineHost/            # Xbox/UWP host adaptation (to be researched)
      WineBridge/          # Narrow boundary between app and runtime
      PE/                  # Existing safe PE metadata inspector
      WoW64/               # Wine WoW64 integration (not implemented)
      JIT/                 # Only if platform policy/API permits it
    Graphics/
      D3D11/
      D3D12/
      Mesa3D/
      GLFW/
  third_party/
    wine/README.md         # Upstream pinning and port notes; source not vendored yet
```

## Implementation phases

1. **Host feasibility spike**: define the WineHost capability contract, read/write virtual-memory adapter, basic thread/synchronization wrappers, app-data file descriptor I/O, packaged DLL loading, basic IPv4 TCP sockets, a C++ exception boundary, and cooperative signal queue (scaffolds added); validate the exact APIs and behavior in the Xbox UWP package. Record each unsupported requirement.
2. **Wine source/build spike on a normal Windows or Linux development host**: pin an upstream commit/release and build the upstream components in their supported host environment. This is a development experiment, not an Xbox package.
3. **Host adaptation prototype**: define the narrow WineHost interface and implement only facilities proven available in the Xbox app sandbox.
4. **Minimal runtime test**: attempt a non-graphical Wine test program only after the host layer exists. Capture logs and unsupported API results.
5. **WoW64 test**: validate a harmless PE32 test program and a PE64 test program separately.
6. **Graphics/audio**: evaluate Wine's graphics and audio driver interfaces against the GameHub D3D11, D3D12, Mesa3D, GLFW, and XAudio2 plans.
7. **JIT feasibility**: validate executable-memory policy and instruction-cache requirements. Keep an interpreter or stop the JIT work if dynamic code is not permitted.
8. **Per-title compatibility**: test games individually. No arbitrary Windows game, Steam desktop client, or Epic Games desktop client compatibility is implied.

## Security and sandbox rules

- Do not attempt to escape AppContainer, bypass Xbox package restrictions, disable platform security, or load unsigned kernel drivers.
- Treat all user-selected EXE/DLL files as untrusted input.
- Keep the existing PE inspector metadata-only until a separately reviewed loader design exists.
- Apply strict file-size, section-range, import-table, and resource bounds checks.
- Do not execute arbitrary downloaded binaries as part of automated CI.
- JIT must use only documented, permitted memory-protection transitions. If executable memory is blocked, disable JIT and report the limitation.

## Acceptance criteria

Wine is not considered integrated until the project has:
- a documented, reproducible source revision and build;
- an Xbox-compatible WineHost implementation;
- a packaged runtime that passes Xbox deployment and startup tests;
- PE32 and PE64 smoke tests with logs;
- an explicit list of unsupported APIs and known limitations.

Until then, the repository contains an integration plan only.


### CPU context and JIT bridge milestone

Added `WineCpuContext.h/.cpp` and `WineJitBridge.h/.cpp`:
- creates an initial x86 or x64 guest register-state record with entry IP, stack bounds, stack pointer, and reserved EFLAGS/RFLAGS bit;
- validates image/entry and stack ranges and x86 address-width constraints;
- x64 initial stack pointer follows the Windows entry alignment convention (RSP modulo 16 equals 8);
- the JIT bridge validates the context and guest code range, then submits the guest byte span to the existing `JitEngine`;
- CMake builds the bridge as a separate target linked to the JIT library.

This is only a CPU-context description and orchestration bridge. It does not implement an instruction interpreter, full register semantics, calling convention setup, guest memory address translation, stack allocation, context switching, or native code invocation. `JitEngine` still rejects compilation with `DisabledByPolicy` unless a validated policy and backend are supplied; no executable-memory backend is provided. The tests cover initial-state validation and the disabled JIT gate, but have not yet been built or run.

### API-set and TLS metadata milestone

Added an explicit `WineApiSetResolver` table for caller-supplied `api-ms-win-*` and `ext-ms-win-*` contract aliases. It validates contract/module names and resolves only entries that the application registered. It is not a parser for the undocumented Windows API-set namespace and is not automatically wired to a system DLL export table.

The PE parser now records TLS directory index 9. `WinePeImageLoader::InspectTlsCallbacks` validates the TLS directory and bounded callback array, then returns guest callback virtual addresses. It never invokes callbacks. TLS tests were added; all new tests remain unbuilt/unrun at this checkpoint.


### Integrated guest bootstrap pipeline

Added `WineGuestBootstrap.h/.cpp` as an orchestration layer. It validates the PE machine/format pair, maps the image, applies relocations for the selected guest virtual base, resolves normal and delay imports through the supplied callback, inspects bounded TLS callback metadata, and prepares the initial CPU context and stack bounds. On any failed stage it releases the mapped image and returns a stage-specific status. A successful result is marked `ready`, meaning prepared metadata and read/write image memory only.

This pipeline does **not** allocate the guest stack, load dependent DLLs, invoke TLS callbacks, apply final per-section memory protections, create a native or guest thread, or execute the entry point. The import resolver must provide guest virtual addresses. The API-set alias table is an optional helper for an application-provided import resolver; it does not discover host mappings automatically. Xbox UWP execution and memory behavior remain unvalidated.


For desktop Windows CI, the C++/WinRT adapter is disabled by default so SDK header presence alone cannot accidentally enable an unsupported projection build. Windows Store/UWP toolchains enable `GAMEHUB_ENABLE_CPPWINRT` automatically; other builds can set `-DGAMEHUB_ENABLE_CPPWINRT=ON` when a complete C++/WinRT header set is installed.


### Executable bootstrap and CI artifact

The repository now builds a native `gamehub-wine` executable:
- `gamehub-wine --version` and `--help` provide a runnable entry point;
- `gamehub-wine --inspect <file.exe|file.dll>` parses PE32/PE32+ headers and prints architecture, image base, entry-point RVA, image size, and section count;
- `gamehub-wine --launch <file.exe>` performs the same validation, then exits with a clear `launch unavailable` diagnostic until the guest CPU execution backend and audited Win32 API bridge exist.

GitHub Actions builds and tests this executable on Windows and Ubuntu, then publishes the platform-specific executable as a workflow artifact. The Windows artifact contains `gamehub-wine.exe`. This is a real bootstrap/diagnostic executable, not yet a runnable Wine compatibility layer; it does not execute arbitrary Windows applications.

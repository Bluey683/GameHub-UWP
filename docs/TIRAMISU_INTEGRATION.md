# Tiramisu UWP integration assessment

## Purpose

This document records a source-level assessment of [Tiramisu UWP](https://github.com/xanstomper/Tiramisu) as a donor/reference runtime for GameHub-UWP. It is an integration plan, not a claim that Tiramisu has been merged or that GameHub can currently execute Windows games.

## Reviewed source snapshot

- Repository: https://github.com/xanstomper/Tiramisu
- Branch reviewed: `master`
- Commit reviewed: `8fdb2202a165fe29b8ab2877e8167f53c94f7f64`
- Review date: 2026-12-01
- Tiramisu license: MIT (see its `LICENSE`).
- Third-party dependencies have separate licenses; see Tiramisu `THIRD-PARTY.md`. The top-level MIT license does not relicense vendored dependencies.

The donor tree is active. Re-check the exact commit and its license/dependency notices before every future import.

## Main finding

Tiramisu is not upstream Wine compiled for Xbox. It is a native Windows PE runtime and Win32 compatibility layer hosted by a UWP Xbox application. Its architecture is a much closer fit for GameHub's Xbox target than attempting to embed the POSIX-oriented Wine runtime unchanged.

The current GameHub tree already contains useful scaffolding for PE metadata, image mapping, relocations, imports, API-set aliases, guest CPU context, a JIT orchestration interface, and a fail-closed guest bootstrap. Tiramisu has working implementations and broader runtime layers in several of those areas, but they are not drop-in replacements.

## Source areas reviewed

| Tiramisu source | Role | GameHub integration assessment |
|---|---|---|
| `src/trt/pe_loader.cpp` | PE32/PE32+ mapping, relocation, imports, TLS registration and image sealing | Highest-priority reference. Compare validation and lifecycle semantics before porting. Depends on Tiramisu runtime types, backend callbacks, memory budget and image registry. |
| `src/trt/module_table.cpp` | SYSTEM / BUILTIN / STUB module routing, system DLL aliases, native DLL overrides | High priority. GameHub currently has a small packaged-DLL loader and API-set alias helper, not a guest module/export routing table. Port the explicit routing model, not its entire registry blindly. |
| `src/trt/apiset.cpp` | API-set contract-family normalization and mapping | Directly relevant to GameHub's explicit API-set resolver. Compare alias rules and tests; do not assume prefix fallback is always a correct Windows API-set mapping. |
| `src/trt/x86_32.cpp`, `x86_exec.cpp`, `x86_image.cpp`, `x86_jit.cpp` | x86-32 CPU execution/translation and PE32 guest integration | Important reference for the experimental x86 path. GameHub's current x86 decoder/emitter is only a tiny inert-byte translator, not an execution engine. Porting requires CPU-state, memory, exception and ABI integration. |
| `src/trt/dynamic_api.cpp` | Dynamic API/module provisioning and generated fallback thunks | Useful design reference, but generated fallback answers must remain fail-visible and must not claim unsupported API semantics. Avoid blanket fake-success behavior. |
| `src/host/main.cpp` | Xbox UWP host, CoreWindow, launch orchestration and runtime integration | Reference for the host boundary. Do not copy the large launcher/application file into GameHub as one unit. |
| `src/trt/bridge_*.cpp` | Win32, graphics, audio, input and middleware API bridges | Selective future work only. Each bridge needs API-contract review, Xbox capability checks and tests. |
| `src/guest/*.def` and `guest_*.c` | Guest-facing DLL exports and ABI forwarding | Useful for export inventories and ABI design; these are not all standalone host DLLs. |

## Existing GameHub overlap

GameHub already has:

- `src/pe/PeImage.*`: bounded PE32/PE32+ metadata parsing.
- `src/runtime/wine/WinePeImageLoader.*`: section mapping, relocations, normal imports, delay imports and TLS callback metadata inspection.
- `WineApiSetResolver.*`: explicit application-supplied API-set aliases.
- `WineCpuContext.*` and `WineGuestBootstrap.*`: initial context metadata and staged image preparation.
- `WineModuleLoader.*`: trusted packaged-DLL loading, not a guest PE module table.
- `WineJitBridge.*` and `src/runtime/jit/*`: a bounded translation scaffold. Emitted bytes are inert and are never executed.
- `WineHost.*`, virtual memory, threading, file, socket and exception/signal adapters: limited fail-closed host abstractions.

Therefore, copying Tiramisu's PE loader or API-set implementation wholesale would duplicate existing GameHub components and create two competing sources of truth.

## Recommended integration sequence

### Stage 1 — runtime contracts and module routing

1. Add a GameHub-owned guest module registry with case-insensitive DLL names and explicit `SYSTEM`, `BUILTIN`, `GUEST`, and `UNAVAILABLE` routes.
2. Represent each export by name or ordinal and preserve the requested DLL/symbol in diagnostics.
3. Resolve a `SYSTEM` route only through a documented and package-available Xbox/UWP system DLL.
4. Resolve a `GUEST` route by recursively loading a game-shipped PE module from an approved game directory.
5. Keep unresolved exports as a named load failure by default. Do not silently return success-shaped values.
6. Add safe desktop-to-UWP DLL aliases only when the target module and ABI have been verified.

Candidate donor reference: `module_table.cpp`, `apiset.cpp`, and `dynamic_api.cpp`.

### Stage 2 — PE loader hardening

1. Compare GameHub's section bounds, alignment, overlap, relocation and import validation against `pe_loader.cpp`.
2. Add an injectable memory backend so tests can exercise mapping without relying on the host OS.
3. Design per-section protection finalization and W^X behavior. Do not enable executable pages until the exact Xbox UWP package policy and documented APIs are validated on hardware.
4. Replace TLS callback enumeration-only behavior with a complete TLS lifecycle design: template registration, per-thread blocks, index assignment, and teardown. Callback invocation must wait for a valid guest execution/exception boundary.
5. Add PE export parsing, forwarded-export handling and recursive dependency loading before claiming guest DLL loading.

Candidate donor reference: `pe_loader.cpp`, `images.*`, and `pe_exports.*`.

### Stage 3 — x86-32 execution path

1. Treat PE32 execution as a separate CPU subsystem, not as an extension of the current small x86-to-x64 emitter.
2. Evaluate Tiramisu's interpreter and x86 execution/JIT code for a clean, testable CPU core.
3. Define guest memory access, register/flags semantics, stack and calling conventions, host bridge thunks, exception delivery and instruction coverage.
4. Use differential tests and a guest test corpus. Keep x86 execution disabled until the execution backend is complete and Xbox memory policy is validated.

Candidate donor reference: `x86_32.*`, `x86_exec.cpp`, `x86_image.cpp`, and `x86_jit.cpp`.

### Stage 4 — Win32 API bridges

Start with a small, measured API surface required by test programs (for example kernel32 memory/thread primitives, user32 window/input, and XInput). Add a bridge only with:
- an explicit ABI/signature,
- correct structure layouts and calling convention,
- documented Xbox/UWP host implementation,
- a unit or guest integration test,
- named behavior for unsupported operations.

Graphics and audio bridges should remain separate projects with their own validation. Tiramisu's D3D11/OpenGL/Vulkan implementations are references, not drop-in GameHub backends.

### Stage 5 — Xbox package validation

Build and test the GameHub UWP host on an actual Xbox Developer Mode console. Validate CoreWindow lifecycle, package capabilities, memory budget, storage, thread behavior, graphics device access and executable-memory policy independently. Desktop Windows CI is not Xbox proof.

## Licensing and code-import rules

- Tiramisu's own source is MIT licensed. If any source file or substantial portion is copied, preserve its copyright and MIT permission notice in the relevant source distribution and add a clear attribution entry.
- Tiramisu's `THIRD-PARTY.md` lists vendored projects with different licenses. Do not copy those directories or generated binaries without reviewing and preserving each component's license and notices.
- GameHub currently uses BSD-3-Clause. MIT-licensed contributions can be incorporated while preserving the applicable MIT notice; do not replace GameHub's top-level license or imply third-party dependencies are relicensed.
- Prefer small, reviewed ports over importing the entire Tiramisu tree. Record the exact donor commit for every imported file.

## Current integration status

- [x] Identify Tiramisu as the most relevant Xbox UWP runtime reference.
- [x] Review its PE loader, module table, API-set resolver, x86 execution files, top-level license and third-party inventory.
- [x] Compare those layers with GameHub's existing PE/JIT/Wine scaffolding.
- [x] Record a staged integration plan and licensing rules.
- [x] Add a GameHub-owned guest module/export metadata registry with explicit SYSTEM/BUILTIN/GUEST/UNAVAILABLE routes and named/ordinal export records.
- [ ] Add PE export and forwarded-export parsing.
- [ ] Add recursive guest DLL dependency loading.
- [ ] Implement full TLS/TEB lifecycle.
- [ ] Implement and validate x86-32 interpreter/JIT execution.
- [ ] Implement measured Win32 API bridges.
- [ ] Validate the packaged runtime on Xbox hardware.

The new GameHub registry is metadata only: it does not load DLLs, resolve host exports, map guest images, or execute code. The next step is to connect it to PE export parsing and the import resolver with explicit route handlers.

**No Tiramisu source code or binaries have been copied into GameHub in this assessment.** GameHub still does not execute arbitrary Windows EXEs or games.

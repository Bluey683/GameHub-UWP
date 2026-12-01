# GameHub JIT design

## Status

This is a host-independent JIT orchestration scaffold with an experimental,
very limited x86-to-x64 translation backend. No generated code is allocated as executable memory or invoked.
The default policy disables JIT.

## Intended guest targets

- PE32 / x86 guest code.
- PE32+ / x64 guest code.

Guest architecture is not the same as host architecture. An x64 Xbox host
cannot execute x86 machine code directly; x86 requires a translator or a
separate supported execution mechanism. The backend must implement instruction
decoding, CPU state, flags, exceptions, calling conventions, and ABI bridging.

## Components

- `JitEngine`: policy checks, bounded block cache, and backend dispatch.
- `IJitBackend`: future architecture-specific translator interface.
- `CompiledBlock`: guest bytes and generated host bytes; it is not executable.
- Wine/WoW64: remains responsible for Windows process, loader, and API semantics.

## Xbox/UWP gate

Keep `JitPolicy::allow_dynamic_code` false until a real Xbox Developer Mode
build and device test establish that the app may perform the required
memory-protection transitions and instruction-cache synchronization using
documented APIs. Do not attempt to bypass AppContainer/UWP restrictions or
weaken platform security.

If dynamic code is unavailable, route execution to an interpreter or a
supported precompiled implementation. A compiled byte buffer must never be
cast to a function pointer or executed.

## Required future tests

1. Unit tests for cache keys, architecture separation, bounds, and eviction.
2. Decoder tests with valid and invalid x86/x64 instruction streams.
3. Differential tests against a trusted CPU emulator/interpreter.
4. Xbox-specific executable-memory and instruction-cache capability test.
5. Wine ABI and exception integration tests.
6. Confirm that generated code is never run when policy denies JIT.


## Initial automated tests

`tests/JitEngineTests.cpp` exercises the default-deny policy, backend dispatch,
architecture separation, bounded cache lookup, and cache clearing with a fake
backend. The fake backend returns inert byte buffers; it does not emit valid
machine code and is never executed. Run with:

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

These tests validate orchestration only. They do not validate instruction
decoding, translation correctness, Xbox executable memory, or Wine execution.


## Basic instruction decoder milestone

`src/runtime/jit/X86Decoder.cpp` now contains a deliberately limited,
bounds-checked decoder for NOP, RET, INT3, XOR EAX,EAX, MOV r32,imm32, and
REX.W MOV r64,imm64. Unknown instructions and truncated encodings fail closed.
This is not a complete x86/x64 decoder, does not handle general ModRM/SIB
addressing or prefixes, and does not translate or execute instructions.

`tests/X86DecoderTests.cpp` covers supported encodings and rejection paths.
Build and run all tests with:

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```


## Expanded decoder milestone

The bounded decoder now recognizes a small subset of ModRM/SIB forms for
MOV, ADD, SUB, XOR, CMP, TEST and group-1 immediate operations, plus relative
CALL, JMP, short JMP, and short conditional branches. It records addressing
metadata and rejects unknown opcodes, unsupported prefixes, truncated fields,
and instructions longer than 15 bytes.

This remains a decoder-only milestone. It does not validate every legal
encoding, resolve branch targets, emulate CPU flags, translate instructions,
or execute guest code. The group-1 immediate extension is recorded for a
future translator; semantic execution is not implemented. Expand coverage
against a trusted disassembler and add fuzzing before using it on untrusted
executables.


## Initial x64 emitter milestone

`src/runtime/jit/X64Emitter.cpp` translates only NOP, RET, INT3, MOV
register-immediate (32/64-bit), and the exact XOR EAX,EAX form into x64
machine-code bytes. Unsupported decoded instructions fail closed. This is
not yet a general x86-to-x64 translator: it does not maintain a guest CPU
state, virtualize registers, reproduce flags, resolve branches/calls, or
bridge Windows APIs and calling conventions.

The emitted bytes remain ordinary data. No executable memory is allocated
and no generated code is invoked. JIT policy remains disabled by default.
`tests/X64EmitterTests.cpp` checks emitted byte sequences and rejection of
unsupported operations.


## Register-only arithmetic translation milestone

The decoder now records the ModRM r/m register and REX.W operand width.
The x64 emitter supports register-register MOV, ADD, SUB, and XOR encodings
when ModRM.mod is 3, including the x64 REX.R/REX.B register extensions.
Memory operands, flags-sensitive instructions (CMP/TEST), immediates beyond
MOV, branches, calls, stack behavior, and general guest CPU state remain
unsupported and fail closed. This is still a small instruction subset, not a
general-purpose x86 compatibility layer. Generated bytes remain inert data;
JIT stays disabled by default.


## Guest context and bridge milestone

`WineCpuContext` prepares a metadata-only initial x86/x64 register state,
entry instruction pointer, stack bounds, and architecture-specific stack
alignment. It does not allocate guest stack memory or implement a full register
file, ABI setup, exceptions, context switching, or CPU semantics.

`WineJitBridge` validates that context and the guest code address range, then
submits a bounded code span to `JitEngine`. `BasicX64JitBackend` connects the
existing decoder and emitter to the backend interface. It translates only the
small instruction subset documented above into inert x64 byte buffers.
Unsupported instructions fail closed. No emitted bytes are mapped executable
or invoked. The default JIT policy remains disabled; setting the policy for
offline translation tests does not grant executable-memory permission.

# JIT subsystem

The current code provides a bounded cache and a policy-gated compiler interface.
It does not contain an x86/x64 instruction translator or executable-memory
allocator. JIT is disabled by default.

Implement a backend only after Xbox UWP dynamic-code policy is verified on
hardware. Until then WineHost must use an interpreter or report JIT unavailable.
See [JIT_DESIGN.md](../../../docs/JIT_DESIGN.md).

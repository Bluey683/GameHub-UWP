# WinRT integration

## First milestone

The initial adapter lives in `src/platform/winrt/` and deliberately exposes a plain C++ interface:

- Initialize the calling thread as a single-threaded WinRT apartment.
- Shut down that apartment explicitly on the same thread.
- Create a `Windows.Foundation.Uri` and return its canonical absolute URI.
- Return `BackendUnavailable` on builds without C++/WinRT headers.

The public header does not expose projected WinRT types. This keeps the rest of GameHub independent of the C++/WinRT projection and allows host-side builds to compile the adapter stub.

## Build requirements

On Windows, provide the C++/WinRT headers (normally through the Windows SDK / C++/WinRT toolchain). CMake checks for `winrt/Windows.Foundation.h` and enables the implementation only when that header is available. For Xbox packaging, use the UWP toolchain and target SDK supported by the installed Visual Studio/Xbox development environment.

## Threading rules

- Initialize and shut down on the same thread.
- Do not call `Shutdown()` while projected WinRT objects from that apartment are still in use.
- Use a dispatcher/async bridge for UI-thread-bound work; do not block the CoreWindow thread waiting for asynchronous WinRT operations.
- Treat apartment initialization failures as normal runtime errors.

## Xbox/UWP constraints

This adapter does not grant additional capabilities and does not bypass package identity, capability declarations, API contracts, or Xbox restrictions. Availability must be checked for each WinRT API on the actual target device and package. It does not yet provide a CoreWindow event loop, storage picker, file access layer, networking, Xbox user identity, achievements, or controller integration.

## Next milestones

1. Add a CoreDispatcher-aware async operation bridge.
2. Add package-safe StorageFolder/StorageFile access under permitted locations.
3. Add CoreWindow lifecycle and input integration.
4. Add API-contract/capability checks for each Xbox-specific service.
5. Add Xbox UWP packaging and on-device smoke tests.

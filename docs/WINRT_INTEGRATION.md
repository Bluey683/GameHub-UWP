# WinRT integration

## First milestone

The initial adapter lives in `src/platform/winrt/` and deliberately exposes a plain C++ interface:

- Initialize the calling thread as a single-threaded WinRT apartment.
- Shut down that apartment explicitly on the same thread.
- Create a `Windows.Foundation.Uri` and return its canonical absolute URI.
- Return `BackendUnavailable` on builds without the required C++/WinRT headers.
- Capture the current thread's `CoreWindow.Dispatcher`.
- Queue callbacks through `CoreDispatcher.RunAsync` without synchronously blocking the UI thread.
- Start worker operations through `Windows.System.Threading.ThreadPool` and receive completion results.
- Request cancellation by operation ID; work cooperatively checks a cancellation predicate.

The public header does not expose projected WinRT types. This keeps the rest of GameHub independent of the C++/WinRT projection and allows host-side builds to compile the adapter stub.

## Build requirements

On Windows, provide the C++/WinRT headers (normally through the Windows SDK / C++/WinRT toolchain). CMake checks for `winrt/Windows.Foundation.h` and enables the implementation only when that header is available. For Xbox packaging, use the UWP toolchain and target SDK supported by the installed Visual Studio/Xbox development environment.

## Threading rules

- Initialize and shut down on the same thread.
- Capture the dispatcher on the thread that owns the current `CoreWindow`.
- `DispatchToUi` only queues work; its success result means the callback was accepted for scheduling, not that it has completed.
- `StartAsync` returns an operation ID (zero means startup failed); completion runs on a worker/completion thread and must be sent to the UI with `DispatchToUi` before touching UI state.
- Cancellation is cooperative: `CancelAsync` requests WinRT cancellation and flips the predicate, but the work function must poll `is_cancelled()` and stop promptly. Cancellation is not forced thread termination.
- The completion callback is invoked once by the WinRT completion handler, with success, cancellation, or failure status.
- Exceptions thrown by a dispatched callback are contained at the callback boundary; production code should report errors through its own logging/error channel.
- Do not call `Shutdown()` while projected WinRT objects from that apartment are still in use.
- Use a dispatcher/async bridge for UI-thread-bound work; do not block the CoreWindow thread waiting for asynchronous WinRT operations.
- Treat apartment initialization failures as normal runtime errors.

## Example

```cpp
const auto operationId = platform.StartAsync(
    [](const std::function<bool()>& is_cancelled) {
        // Replace this demonstration loop with bounded background work.
        for (int step = 0; step < 100; ++step) {
            if (is_cancelled()) {
                return WinRtResult{WinRtStatus::Cancelled, {}, L"Stopped by request."};
            }
            // Do a small unit of work here.
        }
        return WinRtResult{WinRtStatus::Success, L"Finished", {}};
    },
    [&platform](WinRtResult result) {
        // Completion is not on the UI thread.
        platform.DispatchToUi([result = std::move(result)] {
            // Update CoreWindow-owned UI state here.
        });
    });

if (operationId == 0) {
    // The operation could not be started.
}

// Later, if needed:
// platform.CancelAsync(operationId);
```

Call lifecycle, dispatcher, and operation-management methods from the WinRT owner/UI thread. Keep background work bounded and cooperative; never block the CoreWindow thread waiting for completion.

## Xbox/UWP constraints

This adapter does not grant additional capabilities and does not bypass package identity, capability declarations, API contracts, or Xbox restrictions. Availability must be checked for each WinRT API on the actual target device and package. It does not yet provide a CoreWindow event loop, storage picker, file access layer, networking, Xbox user identity, achievements, or controller integration.

## Next milestones

1. Add package-safe StorageFolder/StorageFile access under permitted locations.
2. Add CoreWindow lifecycle and input integration.
3. Add API-contract/capability checks for each Xbox-specific service.
4. Add Xbox UWP packaging and on-device smoke tests.

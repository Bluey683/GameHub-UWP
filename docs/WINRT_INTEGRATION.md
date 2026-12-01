# WinRT integration

## Implemented adapter

The adapter in `src/platform/winrt/` provides:
- Explicit single-threaded apartment initialization/shutdown.
- Foundation URI normalization.
- CoreWindow dispatcher capture and callback dispatch.
- Worker operations with completion and cooperative cancellation.
- Package-local storage through `ApplicationData::Current().LocalFolder()`.

## StorageFolder / StorageFile

The storage methods deliberately stay inside the package's writable local app data area. They do not accept arbitrary filesystem paths or attempt to escape the UWP sandbox.

- `ReadLocalFileAsync(name, completion)`: opens a file in LocalFolder and reads UTF-8 text using `FileIO::ReadTextAsync`.
- `WriteLocalFileAsync(name, contents, completion)`: creates/replaces a file in LocalFolder and writes text.
- `CreateLocalFolderAsync(name, completion)`: creates or opens a child folder in LocalFolder.
- Each operation is executed through `StartAsync`; its completion callback runs off the UI thread. Use `DispatchToUi` before updating CoreWindow state.
- Names are restricted to a single leaf component; separators, drive syntax, dot entries and control characters are rejected.
- Cancellation is cooperative between storage API awaits. A WinRT storage request already in progress may finish before cancellation is observed.

Example:

```cpp
const auto op = platform.WriteLocalFileAsync(
    L"settings.json", L"{\"firstRun\":false}",
    [&platform](WinRtResult result) {
        platform.DispatchToUi([result = std::move(result)] {
            // Update UI with result.status here.
        });
    });
```

Use LocalFolder for persistent package data. Temporary/cache data should use ApplicationData::Current().TemporaryFolder in a future dedicated API. Roaming storage is intentionally not used.

## Threading and lifecycle

- Initialize and shut down on the same thread.
- Capture the dispatcher on the thread owning the current CoreWindow.
- A successful dispatch means the callback was queued, not completed.
- Async completion callbacks run on a worker/completion thread.
- Cancellation is cooperative; it does not forcibly terminate a worker.
- Do not shut down the apartment while projected WinRT objects are still in use.
- Do not block the CoreWindow thread waiting for storage or other asynchronous operations.

## Xbox/UWP limitations

This adapter does not grant capabilities or bypass package identity, sandboxing, API contracts, or Xbox restrictions. LocalFolder is the app's package-scoped writable storage; it is not general access to the console filesystem. Validate the exact API contracts and package target on the Xbox SDK/device. The current repository changes have not been compiled or smoke-tested on Xbox.

# WinRT integration

## Implemented adapter

The adapter in `src/platform/winrt/` provides:
- Explicit single-threaded apartment initialization/shutdown.
- Foundation URI normalization.
- CoreWindow capture, activation, dispatcher dispatch and input/lifecycle events.
- Worker operations with completion and cooperative cancellation.
- Package-local storage through `ApplicationData::Current().LocalFolder()`.

## StorageFolder / StorageFile

The storage methods deliberately stay inside the package's writable local app data area. They do not accept arbitrary filesystem paths or attempt to escape the UWP sandbox.

- `ReadLocalFileAsync(name, completion)`: reads a file from LocalFolder.
- `WriteLocalFileAsync(name, contents, completion)`: creates/replaces a file in LocalFolder.
- `CreateLocalFolderAsync(name, completion)`: creates or opens a child folder.
- Completion runs off the UI thread; use `DispatchToUi` before updating UI state.
- Names are restricted to one leaf component; path separators and drive syntax are rejected.
- Cancellation is cooperative between storage requests.

## CoreWindow, events and controls

`StartCoreWindowEvents(handler)` captures the current thread's CoreWindow if needed and subscribes to:
- `KeyDown` / `KeyUp`: virtual-key code.
- `PointerPressed` / `PointerReleased` / `PointerMoved`: pointer ID, coordinates and left-button state.
- `SizeChanged`: client width and height in DIPs.
- `Closed`: window closing notification.

`ActivateCoreWindow()` activates the captured CoreWindow. `StopCoreWindowEvents()` removes all event subscriptions and clears the callback. Call attach, detach, activation and shutdown on the UI thread that owns the CoreWindow. Event callbacks are delivered on that thread. The adapter reports raw input events; GameHub must map virtual keys, pointer gestures and controller input into its own UI actions. It does not create XAML controls or a rendered UI.

Example:

```cpp
platform.CaptureCurrentThreadDispatcher();
platform.StartCoreWindowEvents([](const CoreWindowEvent& event) {
    switch (event.type) {
    case CoreWindowEventType::KeyDown:
        // Map event.virtual_key to a GameHub keyboard action.
        break;
    case CoreWindowEventType::PointerPressed:
        // Use event.x / event.y for hit testing.
        break;
    case CoreWindowEventType::SizeChanged:
        // Resize the D3D swap chain to event.width / event.height.
        break;
    case CoreWindowEventType::Closed:
        // Begin orderly shutdown.
        break;
    default:
        break;
    }
});
platform.ActivateCoreWindow();
```

## Threading and lifecycle

- Initialize and shut down on the same thread.
- Capture the dispatcher on the thread owning the current CoreWindow.
- A successful dispatch means the callback was queued, not completed.
- Async completion callbacks run on a worker/completion thread.
- Cancellation is cooperative; it does not forcibly terminate a worker.
- Detach CoreWindow event handlers before destroying UI state.
- Do not block the CoreWindow thread waiting for asynchronous work.

## Xbox/UWP limitations

This adapter does not grant capabilities or bypass package identity, sandboxing, API contracts, or Xbox restrictions. LocalFolder is package-scoped storage, not general console filesystem access. CoreWindow exposes keyboard and pointer events; Xbox controller input should be integrated through the supported Gamepad APIs in a separate milestone. The code has not yet been compiled or smoke-tested against the target Xbox SDK/device.

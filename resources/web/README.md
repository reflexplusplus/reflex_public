# Browser runtime

The browser port uses Clang/wasm-ld and explicit JavaScript imports. Compiled WASI libc/libc++/pthread/unwind support supplies the C++ ABI, malloc, thread stacks and TLS; browser filesystem/network services use the Reflex System bridge.

## Generated projects

Web targets use `launch_folder` to overlay custom launcher files onto the stock
`index.html`, `styles.css`, `viewport.js` and `.htaccess`. The launcher imports the optional
viewport helper from `./viewport.js?[BUILD_TIMESTAMP]`.
The generator replaces `[CONFIGURATION]` in launcher files with the configuration
name. To show a custom header only in Debug, add `header[hidden] { display: none; }`
to the stylesheet and run the following script after the header element.

```js
document.querySelector("header").hidden = "[CONFIGURATION]" !== "Debug";
```

Packaging gzip-compresses the public `.wasm` file
and substitutes `[BUILD_SIZE]` with its uncompressed byte count. The stock Apache
configuration and local server supply gzip and decoded-size headers.
The stock launcher's `./[FILENAME].wasm?[TIMESTAMP]` and the app templates'
`[MODULE]?[BUILD_TIMESTAMP]` produce the same relative URL. Generation resolves
the filename and packaging supplies the same timestamp for both forms.
See the [generated-project notes](../../build/tools/ReflexCLI/resources/project_generator/web_templates/README.md)
for all placeholders and custom hosting requirements.

`startReflex()` accepts an optional `commandLine` array of strings. The arguments
are passed to `OnStart` in array order. For example, add
`commandLine: ["--preset", "Demo"]` to the options in your `index.html`. Omitting
`commandLine` passes an empty argument list. To forward URL query parameters,
parse them in your launcher and pass the resulting arguments as `commandLine`.

Pass an optional `deepLink` string independently of `commandLine`, for example
`deepLink: window.location.href`. Register `Bootstrap::global->CreateDeepLinkListener(...)`
during application instance construction and retain the listener. The runtime
delivers the full URL without parsing it after instance construction and before
opening the editor. An omitted or empty string dispatches no link.

Use `reflex generate web` and `reflex build web` with Clang/LLVM helpers.
If changing the generator/templates, rebuild ReflexCLI and its embedded resources
before regenerating projects. See [generated-project notes](../../build/tools/ReflexCLI/resources/project_generator/web_templates/README.md).

System::Detail::Log and worker stdout/stderr are routed to the browser developer console.

The stock launcher displays “Starting…” until `startReflex()` resolves. The app
templates pass an `onProgress({ loaded, total, done })` callback to show a
percentage when the total is known and downloaded MiB otherwise. The callback
counts decoded Wasm bytes. `done` marks the end of the download, before
compilation and application startup.

For gzip responses, serve `X-Uncompressed-Content-Length` with the original
Wasm byte count and expose it through CORS for cross-origin requests.
The runtime uses `Content-Length` only when there is no `Content-Encoding`.
Without a usable length, `total` stays `null` until the download completes.

`System::GetSystemID()` returns a nonzero random 64-bit browser installation ID stored in origin-local storage and supplied consistently to all workers. It is not a hardware ID. Clearing site data, switching profiles, or changing origin (including the localhost port) changes the identity. Use a fixed local server port when testing persisted activation. If storage is unavailable, the ID lasts for the process only.

## Build and run

Startup creates `/temp/`, `/user_data/` and `/user_documents/` in OPFS before
starting C++; existing contents are preserved. `/temp/` is currently persistent
OPFS storage too, with no automatic cleanup. `System::GetPath()` also returns
virtual paths for `/app_data/`, `/desktop/` and `/user_home/`, but startup does
not create those folders. Shipped application content normally uses embedded
resources rather than `/app_data/`.

`System::Open()` opens absolute HTTP/HTTPS URLs in a new browser tab (or window,
depending on browser settings). C++ rejects paths without an `http://` or
`https://` prefix before dispatching to JavaScript. The
page handles requests from both application and pthread workers and returns
`false` for unsupported URLs or popup blocking. Call it promptly in response to
a user click or key action; browser user-activation rules still apply. A `true`
result means the navigation was requested, not that the destination loaded.

From your project folder:

```powershell
reflex generate web
reflex build web debug
python projects/web/serve_local.py --configuration Debug
```

Open the URL printed by the local server. Generation emits Debug and Release configurations; choose the configuration with `reflex build web debug` or `release`.

Set `LLVM_ROOT` and `WASI_SYSROOT` for other installations. Windows defaults are LLVM 23.1.1 under `%LOCALAPPDATA%/Programs/LLVM-23.1.1/LLVM` and WASI SDK 34's sysroot under `%LOCALAPPDATA%/Programs/ReflexWasm/wasi-sysroot-34.0`. Matching compiler-builtins must be installed in Clang's target runtime directory. Standard builds use the generated CLI web projects.

Compile for `wasm32-wasip1-threads` with atomics/bulk-memory, standardized Wasm exceptions, Wasm setjmp support, `libsetjmp` and `libunwind`. All objects must use the same exception encoding; mixed legacy/new encodings fail browser validation.

Set `initialBytes` and `maximumBytes` in the launcher's `startReflex()` call
to control shared memory. The supplied launchers start at 32 MiB and allow
growth to 512 MiB. Both values must be positive multiples of 64 KiB.
The initial size must cover the linked static data and 4 MiB application stack.
The maximum must be at least the initial size and can reach the wasm32 limit
of 4 GiB, subject to browser limits. Changes within these bounds require no
linker changes.

## Windows and sizing

The runtime shares one canvas across logical windows. The launcher chooses
where to show window controls, if any.

- `app.getWindows()` returns a snapshot of the open windows. Each entry has
  a numeric `id`, a `title` and a `selected` flag.
- `app.onWindowsChanged(listener)` calls the listener immediately with the
  current list, then again when windows open, close, change title or change
  selection. Call the returned function to unsubscribe.
- `app.selectWindow(id)` requests a switch on the next worker frame.
- `app.setWindowSize(width, height)` requests a logical size for the selected
  window. The native client applies its size constraints.

For automatic fitting and a window selector, see the
[launcher helper](../../build/tools/ReflexCLI/resources/project_generator/web_templates/README.md).

## Touch input

The runtime forwards every canvas touch through the worker to `Window::Client::OnTouchBegin`,
`OnTouchMove`, `OnTouchEnd` and `OnTouchCancel`. Contacts retain their IDs, logical
coordinates, modifier keys and timestamps in the shared process timebase. Each
contact stays associated with its original logical window; destroying that
window or replacing its client cancels the contact. Browser cancellation,
lost capture, page hiding and focus loss also cancel active contacts. Touches
do not generate duplicate mouse input. Pen input retains mouse behaviour.

`app.cancelTouches()` sends `OnTouchCancel` for each active contact and ignores
further events for those contacts. New touches are forwarded normally. A custom
launcher taking over a gesture should intercept new pointer downs in the capture
phase before they reach the canvas.

The optional launcher helper implements two-finger gestures. Set
`touchMode: "viewport"` in `attachViewport()` to allow gestures on the canvas
and the stage background. Only single touches starting on the canvas go to Reflex.
When the second finger arrives, the forwarded contact is cancelled and the
gesture remains owned by JavaScript until all fingers lift. Existing native
actions already performed on touch-down cannot be undone by that cancellation;
GLX currently implements `OnTouchCancel` using its touch-end path.

Viewport mode owns the canvas CSS transform and transform origin. It scales the
displayed canvas between 0.25x and 8x, zooming around the gesture centre, without
resizing the C++ layout or its drawing buffer. Mouse and subsequent touch
coordinates are mapped back into logical canvas coordinates. `touch-action:
none` prevents the browser's own page gestures from competing with this mode.

`viewport.setTouchMode("raw")` and `viewport.setTouchMode("viewport")` switch modes at
runtime. Switching during a touch sequence cancels native contacts and waits
until all fingers lift before applying the new mode. The visual transform is
preserved across mode changes; call `viewport.resetZoom()` to restore the
original canvas transform and zoom. The existing mouse/keyboard/wheel bridge
continues to operate independently.

## Execution and ownership

System uses separate `src/reflex/system/web_app.cpp` and `web_audioapp.cpp`
umbrellas, sharing `web/build.cpp`. `ReflexTargetApp` and
`ReflexTargetAudioApp` select their respective sources; the System backend does
not use Bootstrap extension defines to choose its application implementation.

`runtime.js` compiles the module, creates shared memory, transfers the canvas and starts application/I/O workers. Serve COOP `same-origin` and COEP `require-corp`; the local server supplies both. Only the application worker initializes the reactor/C++ constructors and Reflex modules. Export `__wasm_call_ctors` to suppress automatic constructor wrappers. Secondary workers enter `wasi_thread_start`; linker-generated passive-data initialization coordinates shared process memory.

The loader supplies one process time origin to the application worker and every managed thread. `System::GetElapsedTime()` and the WASI monotonic clock normalize each worker's local performance clock to that origin, so timestamps can be compared across threads.

`application-worker.js` owns WebGL2 and invokes the System clock through worker animation frames. `gl.js` supplies the ES3 ABI used by the common renderer with integer object handles and refreshed memory views. `input.js` decides DOM defaults on the page, then forwards events to System. Renderer/window operations require the application worker; secondary renderer imports fail explicitly when invoked.

`threads.js` maps each dynamic pthread creation to a new browser worker, terminated when the thread finishes. The calling worker waits for readiness while the page remains available. A fatal application, pthread, or I/O worker error stops the runtime and terminates its workers.

`io-worker.js` owns OPFS handles and fetch streams. The page connects each Wasm worker to it with a `MessagePort` at startup. Each request travels directly over that port. The I/O worker writes the result into the caller's Wasm stack and wakes it with `Atomics.notify`. A failed operation returns `-1`. OPFS reads and writes use views into shared Wasm memory directly, with one browser call for requests up to the native transfer limit. HTTP bodies are pulled into bounded caller buffers with backpressure; callbacks execute synchronously on the calling Reflex thread. CORS, restricted headers, quotas and OPFS locks remain browser constraints. Read-only handles can coexist; writable handles use browser locking even for `lock=false`. Timestamp setters are unsupported; rename requires browser `move` support. Rebuild the Wasm module when updating to the `reflex_io.requestOnStack` import.

`worker-imports.js` implements the support ABI used by both application and pthread workers, including host calls, file I/O, and the small WASI surface for clocks, randomness, and console streams. It does not emulate a general WASI filesystem. Math uses the compiled standard library rather than JavaScript imports. Missing imports fail instantiation; the linker allows only declared host GL imports, so unresolved Reflex symbols fail the build.

### Application imports

Set `importsUrl` in `startReflex()` to load an application JavaScript module in
the application worker and each pthread worker. A relative URL is resolved
against the page. The module exports `createImports({ memory, pagePort, workerType })`
and returns a WebAssembly import object. For example, a C++ function declared
with `import_module("app")` and `import_name("doubleValue")` can bind to this module.

```js
export const createImports = () => ({
    app: { doubleValue: value => value * 2 },
});
```

The runtime reserves its existing import module names and the `reflex_` prefix.
`workerType` is `"application"` or `"pthread"`. To communicate with the launcher,
pass a `MessagePort` as `importsPort`. The application worker receives that port
as `pagePort`. The launcher retains the other end of the channel. The optional
`onInstance({ instance, memory, pagePort, workerType })` hook can access Wasm
exports. It runs after startup in the application worker and before execution
in each pthread worker.

The Web packager combines `worker-imports.js` and the pthread entry into a
self-contained deployed `runtime/thread-worker.js`. Pthread workers load
that module directly from its versioned URL and use normal browser caching.

### Browser secret storage

`System::SecretStorage`
The first `Create()` starts a dedicated worker,
separate from file and HTTP I/O. The last store to be released shuts it down.
In a secure browser context it uses IndexedDB and Web Crypto to store encrypted
records and a non-exportable AES-256-GCM key. Choose a distinct store name for
each app served from the same origin. Scripts on that origin can use the key to
decrypt records, and clearing or evicting site data can remove both the records
and the key.

## Current limits

On browsers reporting `(pointer: coarse)` at startup, GLX text editing clones the dialog in the launcher's `<template id="reflex-keyboard">`. Include an input, a textarea and buttons with `data-action="cancel"` and `data-action="done"`. The runtime removes the unused field and adds the `multiline` class for textareas. Missing elements cancel the edit and log a console error. Customise the markup in `index.html` and the appearance in `styles.css`.

When the worker requests the keyboard during a touch, the page opens the dialog in the pointer release handler. A later request opens it asynchronously. If the browser suppresses the software keyboard, tap the field.

Desktop canvas editors support plain-text Ctrl+C and Ctrl+V (Cmd+C and Cmd+V on macOS). Copy uses the same `navigator.clipboard.writeText()` path as other GLX clipboard writes. It requires a secure context and the browser may reject the write if user activation expires. Paste uses the browser paste event. The application worker can read the pasted text only during that key dispatch. Cut is disabled on the canvas. The HTML editor uses native browser clipboard handling.

The Project UI renders and accepts mouse, wheel, touch and basic keyboard input. Multiple logical windows share one canvas and WebGL context; the stock launcher provides a selector for the visible/input window, preserving each client's state and requested dimensions. Only the selected window renders; no cross-context resource sharing is needed. System mouse cursors map to CSS cursor keywords on the page canvas, with each window's cursor restored on selection. Stereo output advertises one synthetic `Web Audio` device; Fit, density updates, drag pointer capture and virtual cursor recentering are implemented. Audio input, IME, general clipboard access, external pickers, real fullscreen, capture-loss handling and drag/drop remain unfinished. Simultaneous multi-window display and non-RGBA8 images are unsupported; WebGL context-loss recovery is not implemented.


After startup, `beforeunload` requests normal application teardown on the
application worker. A non-persisted `pagehide` is the fallback. The runtime
requests teardown only once and keeps I/O available until it returns.
If navigation is cancelled or a cached page returns after `beforeunload`,
the app may already have stopped and require a reload.
Browsers can discard a page before the request runs or saves
finish, so save critical changes during use.

There is no public stop/restart API. Internal startup-failure cleanup still terminates acquired workers. Abnormal pthread-worker exits can strand joins, and post-start application errors do not perform full process cleanup; these remain outstanding failure-handling fixes. Canvas transfer is one-shot; replace the DOM canvas before retrying startup.

### Stereo output

The web audio backend's `OnResume()` requests AudioContext creation/resume through
the page bridge. Initialization is asynchronous and shared by repeated resume
requests, including the lock used to configure the actual browser sample rate.
There is no launcher Start overlay. If autoplay is blocked, a click or key action
on the app canvas retries the pending resume directly in that DOM event handler.
`OnPause()` still synchronously stops DSP production; it does not suspend the
browser AudioContext or discard already queued output. Legacy `runAudio()` and
`pauseAudio()` JavaScript helpers remain available for custom launchers.
Reflex DSP runs in a managed pthread worker at the context's actual sample rate,
producing 512-frame stereo blocks.
A nonblocking AudioWorklet consumes a shared ring; shortages output silence.
The selectable buffer sizes are 512, 1024, 1536 and 2048 queued frames. The default
is 2048 frames (approximately 43 ms at 48 kHz); DSP blocks remain 512 frames.
The producer waits for consumption and pause/resume notifications, retaining a
four-block ring capacity. Reducing the target lets existing queued audio drain.
Browser/device latency is additional; measure underruns under realistic load
before settling on a production default. Audio input is not implemented. The worklet refreshes typed views after memory growth.


### MIDI

The Bootstrap MIDI panel requests access when it attaches to a window. Custom
panels can request access asynchronously with
`Data::SetBool(audioapp, "request_midi", true)`. On success `GetMidiPorts` lists
the browser's ports and `System::kNotificationChangeDevices` signals the update.
The browser must support Web MIDI and permit access in a secure context (HTTPS or
localhost); embedded launchers also need the `midi` Permissions Policy permission.
Unavailable or denied access leaves the port lists empty and audio continues.
Access/open/send failures are reported in the browser console.

The existing `GetMidiPorts` and `AudioPlugin::Lock::EnableMidiPort` APIs enumerate
and select browser MIDI inputs and outputs. Ports start disabled. Selection follows
browser port IDs across enumeration changes; disconnection disables the port and
reconnection requires enabling it again. Input events enter a bounded 256-event
queue and are delivered at position zero in the next DSP block. Already queued
audio still contributes the configured output latency. Output MIDI is sent
immediately to every enabled output, matching the standalone desktop routing;
output event sample offsets are not scheduled against browser audio playback.

Only short MIDI 1.0 messages (one to three bytes) are supported by the Reflex event
payload. Message lengths are preserved on output, including program changes,
channel pressure, and system realtime messages. SysEx access is not requested.

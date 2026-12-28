// Page-side loader. Reflex application execution takes place in the worker.
const PAGE_BYTES = 65536;
import { createMIDIManager } from "./midi.js?r9";
import { createThreadManager } from "./threads.js?r9";
import { attachInput } from "./input.js?r9";
import { createKeyboard } from "./keyboard.js?r9";
import { createIOManager } from "./io.js?r9";
import { createSecretStorageManager } from "./secret-storage.js?r9";

function workerError(message) {
    const error = new Error(message);
    // Preserve the worker's Wasm stack instead of the page-side wrapping stack.
    error.stack = message;
    return error;
}

function pages(bytes, name) {
    if (!Number.isSafeInteger(bytes) || bytes <= 0 || bytes % PAGE_BYTES !== 0)
        throw new RangeError(`${name} must be a positive multiple of 64 KiB`);
    return bytes / PAGE_BYTES;
}

function readSystemID() {
    const key = "reflex.systemID";
    try {
        const stored = localStorage.getItem(key);
        if (/^[0-9a-f]{16}$/i.test(stored || "") && BigInt(`0x${stored}`) !== 0n)
            return BigInt(`0x${stored}`);
    } catch { /* Storage may be unavailable; retain a process-local identity. */ }
    const words = crypto.getRandomValues(new Uint32Array(2));
    const id = ((BigInt(words[0]) << 32n) | BigInt(words[1])) || 1n;
    try { localStorage.setItem(key, id.toString(16).padStart(16, "0")); }
    catch { console.warn("Reflex system ID cannot persist because browser storage is unavailable"); }
    return id;
}

async function downloadModule(response, onProgress) {
    if (!onProgress) return response.arrayBuffer();
    if (!response.body) {
        onProgress({ loaded: 0, total: null });
        const bytes = await response.arrayBuffer();
        onProgress({ loaded: bytes.byteLength, total: bytes.byteLength, done: true });
        return bytes;
    }
    const length = Number(response.headers.get("Content-Length"));
    // Compressed transfer sizes do not describe the decoded stream's size.
    const decodedLength = Number(response.headers.get("X-Uncompressed-Content-Length"));
    const total = decodedLength > 0 ? decodedLength :
        length > 0 && !response.headers.get("Content-Encoding") ? length : null;
    const reader = response.body.getReader();
    const chunks = [];
    let loaded = 0;
    onProgress({ loaded, total });
    try {
        for (;;) {
            const { done, value } = await reader.read();
            if (done) break;
            chunks.push(value);
            loaded += value.byteLength;
            onProgress({ loaded, total });
        }
    } finally { reader.releaseLock(); }
    const bytes = new Uint8Array(loaded);
    let offset = 0;
    for (const chunk of chunks) { bytes.set(chunk, offset); offset += chunk.byteLength; }
    onProgress({ loaded, total: loaded, done: true });
    return bytes.buffer;
}

export async function startReflex({ moduleUrl, canvas, initialBytes, maximumBytes, commandLine = [], deepLink = "", onError = console.error, onProgress, importsUrl, importsPort,
    getScreenSize = () => ({ width: window.innerWidth, height: window.innerHeight }) }) {
    if (!globalThis.crossOriginIsolated)
        throw new Error("Reflex shared memory requires cross-origin isolation (COOP/COEP)");
    const initial = pages(initialBytes, "initialBytes");
    const maximum = pages(maximumBytes, "maximumBytes");
    if (initial > maximum) throw new RangeError("Initial memory exceeds maximum memory");
    if (!canvas || typeof canvas.transferControlToOffscreen !== "function")
        throw new Error("Reflex requires a canvas with OffscreenCanvas support");
    const applicationImportsUrl = importsUrl === undefined ? undefined : new URL(importsUrl, document.baseURI).href;
    if (importsPort && !applicationImportsUrl) throw new Error("importsPort requires importsUrl");
    const storage = await navigator.storage.getDirectory();
    for (const name of ["temp", "user_data", "user_documents"])
    {
        await storage.getDirectoryHandle(name, { create: true });
    }
    const response = await fetch(moduleUrl);
    if (!response.ok) throw new Error(`Wasm download failed: ${response.status}`);
    const module = await WebAssembly.compile(await downloadModule(response, onProgress));
    const exports = new Set(WebAssembly.Module.exports(module).filter(item => item.kind === "function").map(item => item.name));
    const audioSupported = exports.has("reflexConfigureAudio");
    const midiSupported = exports.has("reflexMidiPorts") && exports.has("reflexMidiInput");
    const memory = new WebAssembly.Memory({ initial, maximum, shared: true });
    const timeOrigin = performance.timeOrigin + performance.now();
    const worker = new Worker(new URL("./application-worker.js?r9", import.meta.url), { type: "module" });
    const keyboard = createKeyboard(canvas, worker);
    const windows = new Map();
    const windowListeners = new Set();
    const getWindows = () => Array.from(windows.values());
    const updateWindow = ({ id, title, alive, selected }) => {
        if (alive) windows.set(id, Object.freeze({ id, title, selected }));
        else windows.delete(id);
        for (const listener of windowListeners) listener(getWindows());
    };
    const io = createIOManager(memory, failRuntime);
    const secrets = createSecretStorageManager(memory);
    const midi = createMIDIManager(worker);
    const openURL = url =>
    {
        if (!["http:", "https:", "mailto:", "tel:"].includes(url.protocol)) return false;

        // Open a blank tab first so popup blocking has an observable result.
        let opened;
        try
        {
            opened = window.open("about:blank", "_blank");
            if (!opened) return false;

            opened.opener = null;
            opened.location.replace(url.href);
            return true;
        }
        catch
        {
            if (opened) opened.close();
            return false;
        }
    };
    let sharing = false;
    const shareURL = data =>
    {
        const url = new URL(data.url);
        if (!["http:", "https:"].includes(url.protocol)) return false;
        if (sharing) return true;

        const copyURL = () =>
        {
            if (!navigator.clipboard?.writeText) return false;
            navigator.clipboard.writeText(url.href)
                .catch(error => console.warn("Clipboard write failed", error));
            return true;
        };
        const payload = { url: url.href };
        if (data.text) payload.text = data.text;
        if (typeof navigator.share !== "function" || navigator.userActivation?.isActive === false)
            return copyURL();

        // Invoke share on the page while the original gesture is still active.
        let share;
        try
        {
            if (navigator.canShare && !navigator.canShare(payload)) return copyURL();
            share = navigator.share(payload);
        }
        catch (error)
        {
            return error.name === "AbortError" || copyURL();
        }
        sharing = true;
        share.catch(error =>
        {
            if (!failure && error.name !== "AbortError") copyURL();
        }).finally(() => { sharing = false; });
        return true;
    };
    const handleService = event =>
    {
        const { data } = event;
        if (secrets.handle(event)) return true;
        if (midiSupported && midi.handle(event)) return true;
        if (data.type === "audio-resume")
        {
            audioRequested = true;
            resumeRequestedAudio();
            return true;
        }
        if (data.type !== "open-url" && data.type !== "share-url") return false;
        const result = new Int32Array(data.result);
        let success = false;
        try
        {
            success = data.type === "open-url" ? openURL(new URL(data.url)) : shareURL(data);
        }
        catch { /* Invalid URL or unavailable browser UI. */ }
        finally
        {
            Atomics.store(result, 0, success ? 1 : -1);
            Atomics.notify(result, 0);
        }
        return true;
    };
    const systemID = readSystemID();
    const threads = createThreadManager(module, memory, io.connect, failRuntime, handleService, systemID, timeOrigin, applicationImportsUrl);
    let detachInput = () => {};
    let detachDensity = () => {};
    let detachAudio = () => {};
    // Keep Reflex's integer density and compensate CSS sizing so each backing
    // pixel maps to one physical display pixel, including fractional browser DPR.
    const readPixelRatio = () => window.devicePixelRatio || 1;
    let pixelRatio = readPixelRatio();
    let density = Math.max(1, Math.ceil(pixelRatio));
    let logicalSize;
    const cssScale = () => density / pixelRatio;
    const logicalScreenSize = ({ width, height }) => ({
        width: Math.max(1, Math.floor(width / cssScale())),
        height: Math.max(1, Math.floor(height / cssScale())),
        density
    });
    let screenSize;
    const setScreenSize = (width, height) => {
        if (keyboard.active) return; // A soft keyboard resize must not restart GLX.
        const next = logicalScreenSize({ width, height });
        if (next.width === screenSize.width && next.height === screenSize.height && next.density === screenSize.density) return;
        screenSize = next;
        if (!failure) worker.postMessage({ type: "screen-size", screenSize });
    };
    const setSize = size => {
        logicalSize = size;
        const { width, height, minWidth, minHeight, windowId } = size;
        canvas.dataset.minWidth = minWidth;
        canvas.dataset.minHeight = minHeight;
        canvas.dataset.windowId = windowId;
        canvas.style.width = `${width * cssScale()}px`;
        canvas.style.height = `${height * cssScale()}px`;
        canvas.dataset.logicalWidth = width;
        canvas.dataset.logicalHeight = height;
    };
    let audioConfiguration;
    let audioContext, audioNode;
    let audioInitialization;
    let audioReady = false;
    let audioRequested = false;
    let audioOnState = () => {};
    let audioOnStats = () => {};
    const reportError = error =>
    {
        if (audioConfiguration) { audioConfiguration.reject(error); audioConfiguration = undefined; }
        onError(error);
    };
    let failure;
    let resolveStartup;
    let rejectStartup;
    const detachShutdown = () => {
        window.removeEventListener("beforeunload", requestShutdown);
        window.removeEventListener("pagehide", requestShutdown);
    };
    const requestShutdown = event => {
        if (event.type === "pagehide" && event.persisted) return;
        detachShutdown();
        // Leave I/O available until C++ teardown returns.
        worker.postMessage({ type: "stop" });
    };
    const stop = () =>
    {
        detachShutdown();
        // Terminate the Wasm callers. Pending synchronous calls must never resume after a worker crash.
        worker.terminate();
        threads.stop();
        io.stop();
        secrets.stop();
        midi.stop();
        windows.clear();
        for (const listener of windowListeners) listener([]);
        windowListeners.clear();
        detachAudio();
        if (audioContext) audioContext.close().catch(onError);
        detachDensity();
        detachInput();
        keyboard.dismiss();
    };
    function failRuntime(error)
    {
        if (failure) return;
        failure = error;
        if (rejectStartup) rejectStartup(error);
        else
        {
            stop();
            reportError(error);
        }
    }
    const initializeAudio = async () =>
    {
        await audioContext.audioWorklet.addModule(new URL("./audio-worklet.js?r9", import.meta.url));
        if (failure) throw failure;
        const pointer = await new Promise((resolve, reject) =>
        {
            audioConfiguration = { resolve, reject };
            worker.postMessage({ type: "audio-configure", sampleRate: audioContext.sampleRate });
        });
        audioNode = new AudioWorkletNode(audioContext, "reflex-output", {
            numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2],
            processorOptions: { memory, pointer },
        });
        audioNode.port.onmessage = event => audioOnStats(event.data);
        audioNode.onprocessorerror = () => { audioOnState("failed"); reportError(new Error("AudioWorklet processor failed")); };
        audioNode.connect(audioContext.destination);
    };
    const runAudio = async (onState = audioOnState, onStats = audioOnStats) =>
    {
        if (failure) throw failure;
        if (!audioSupported) throw new Error("This Reflex application does not include audio output");
        audioRequested = true;
        audioOnState = onState;
        audioOnStats = onStats;
        if (!audioContext)
        {
            audioContext = new AudioContext({ latencyHint: "interactive" });
            audioContext.onstatechange = () => audioOnState(audioContext.state);
        }
        // Resume directly during a canvas gesture when autoplay was denied at startup.
        const resumed = audioContext.resume();
        if (!audioInitialization)
        {
            // Configuration can run while suspended. Its C++ lock calls OnResume again.
            audioInitialization = initializeAudio().catch(error => { audioInitialization = undefined; throw error; });
        }
        await Promise.all([resumed, audioInitialization]);
        audioOnState(audioContext.state);
    };
    const resumeRequestedAudio = () =>
    {
        if (audioReady && audioRequested && (!audioInitialization || audioContext.state !== "running")) runAudio().catch(reportError);
    };
    try {
        const offscreen = canvas.transferControlToOffscreen();
        worker.onerror = event => failRuntime(new Error(event.message || "Reflex application worker failed"));
        worker.onmessageerror = () => failRuntime(new Error("Could not decode a message from the Reflex application worker"));
        worker.onmessage = event => {
            if (failure) return;
            if (threads.handle(event) || handleService(event)) return;
            const { data } = event;
            switch (data.type) {
                case "size": setSize(data); break;
                case "window": updateWindow(data); break;
                case "title": document.title = data.text; break;
                case "cursor": canvas.style.cursor = data.cursor; break;
                case "set-clipboard":
                    if (navigator.clipboard?.writeText) {
                        navigator.clipboard.writeText(data.text)
                            .catch(error => console.warn("Clipboard write failed", error));
                    } else console.warn("Clipboard write unavailable");
                    break;
                case "show-keyboard": keyboard.show(data); break;
                case "dismiss-keyboard": keyboard.dismiss(data.request); break;
                case "error": failRuntime(workerError(data.message)); break;
                case "stopped": stop(); break;
                case "audio-configured":
                    if (audioConfiguration) {
                        audioConfiguration.resolve(data.pointer);
                        audioConfiguration = undefined;
                    }
                    break;
                case "ready": resolveStartup(); break;
            }
        };
        await new Promise((resolve, reject) => {
            resolveStartup = resolve;
            rejectStartup = reject;
            const transfer = importsPort ? [offscreen, importsPort] : [offscreen];
            screenSize = logicalScreenSize(getScreenSize());
            io.connect(worker, { type: "start", module, memory, canvas: offscreen, screenSize, systemID, timeOrigin, commandLine, deepLink,
                coarsePointer: matchMedia("(pointer: coarse)").matches,
                importsUrl: applicationImportsUrl, pagePort: importsPort }, transfer);
        });
        resolveStartup = undefined;
        rejectStartup = undefined;
        window.addEventListener("beforeunload", requestShutdown);
        window.addEventListener("pagehide", requestShutdown);
        const input = attachInput(canvas, worker, timeOrigin, keyboard);
        detachInput = input.detach;
        if (audioSupported)
        {
            canvas.addEventListener("click", resumeRequestedAudio);
            canvas.addEventListener("keydown", resumeRequestedAudio);
            detachAudio = () =>
            {
                canvas.removeEventListener("click", resumeRequestedAudio);
                canvas.removeEventListener("keydown", resumeRequestedAudio);
            };
        }
        audioReady = true;
        resumeRequestedAudio();
        let media;
        const watchDensity = () => {
            if (media) media.removeEventListener("change", updateDensity);
            media = matchMedia(`(resolution: ${window.devicePixelRatio || 1}dppx)`);
            media.addEventListener("change", updateDensity);
        };
        const updateDensity = () => {
            pixelRatio = readPixelRatio();
            density = Math.max(1, Math.ceil(pixelRatio));
            const { width, height } = getScreenSize();
            setScreenSize(width, height);
            if (logicalSize) setSize(logicalSize);
            watchDensity();
        };
        watchDensity();
        window.addEventListener("resize", updateDensity);
        detachDensity = () => { media.removeEventListener("change", updateDensity); window.removeEventListener("resize", updateDensity); };
        updateDensity();
        const setWindowSize = (width, height) => {
            if (!failure) worker.postMessage({ type: "window-size", width: Math.max(1, Math.floor(width)), height: Math.max(1, Math.floor(height)) });
        };
        return {
            memory,
            cancelTouches: input.cancelTouches,
            audioSupported,
            get cssScale() { return cssScale(); },
            setScreenSize,
            setWindowSize,
            getWindows,
            onWindowsChanged(listener) {
                windowListeners.add(listener);
                listener(getWindows());
                return () => windowListeners.delete(listener);
            },
            selectWindow(id) {
                worker.postMessage({ type: "select-window", id });
            },
            runAudio,
            pauseAudio: () => { audioRequested = false; return audioContext ? audioContext.suspend() : Promise.resolve(); },
        };
    } catch (error) {
        failure = error;
        stop();
        throw error;
    }
}

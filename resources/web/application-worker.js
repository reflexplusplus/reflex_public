import { createImports, loadApplicationImports } from "./worker-imports.js?r9";
import { createGLImports } from "./gl.js?r9";

let instance;
let started = false;
let stopped = false;
let assertionMessage;
let pendingWindow;
let pendingWindowSize;
let pendingChanges = false;
let screenSize;
let notifiedScreenSize;
let displayChangeAt = 0;

function requireFunction(exports, name) {
    if (typeof exports[name] !== "function") throw new Error(`Missing Wasm export: ${name}`);
    return exports[name];
}

function reportFailure(error) {
    const description = String(error);
    const stack = String(error.stack || "");
    // Firefox stacks omit the error message; include it explicitly.
    const failure = stack.startsWith(description) ? stack : `${description}\n${stack}`;
    const message = assertionMessage ? `Assertion failed:\n${assertionMessage}\n\n${failure}` : failure;
    assertionMessage = undefined;
    self.postMessage({ type: "error", message });
}

self.onmessage = ({ data }) => {
    if (stopped) return;
    try {
        switch (data.type) {
            case "input":
                if (instance && typeof instance.exports.reflexInputEvent === "function")
                    instance.exports.reflexInputEvent(data.kind, data.a, data.b, data.modifiers, data.repeat ? 1 : 0);
                return;
            case "touch":
                requireFunction(instance.exports, "reflexTouchEvent")(data.kind, data.id, data.timestamp, data.x, data.y, data.modifiers);
                return;
            case "paste":
            case "finish-keyboard": {
                const { request, commit, text, start, count } = data;
                const { malloc, free, reflexFinishKeyboard } = instance.exports;
                const pointer = text.length ? malloc(text.length * 4) : 0;
                try {
                    if (text.length) new Uint32Array(self.reflexMemory.buffer, pointer, text.length).set(text);
                    if (data.type === "paste") instance.exports.reflexPaste(pointer, text.length);
                    else reflexFinishKeyboard(request, commit, pointer, text.length, start, count);
                } finally { if (pointer) free(pointer); }
                return;
            }
            case "midi-input":
                requireFunction(instance.exports, "reflexMidiInput")(data.token, data.packed);
                return;
            case "window-size":
                // Resize bursts must not queue expensive redraws for obsolete sizes.
                pendingWindowSize = data;
                pendingChanges = true;
                return;
            case "screen-size": {
                screenSize = data.screenSize;
                const { width, height, density } = screenSize;
                requireFunction(instance.exports, "reflexSetScreenSize")(width, height);
                if (density !== notifiedScreenSize.density) {
                    // Density changes already notify GLX with the new screen dimensions.
                    requireFunction(instance.exports, "reflexSetPixelDensity")(density);
                    notifiedScreenSize = screenSize;
                    displayChangeAt = 0;
                } else {
                    const changed = width !== notifiedScreenSize.width || height !== notifiedScreenSize.height;
                    displayChangeAt = changed ? performance.now() + 250 : 0;
                }
                return;
            }
            case "select-window":
                // Apply the latest selection alongside its redraw, not between frames.
                pendingWindow = data.id;
                pendingChanges = true;
                return;
            case "midi-ports": {
                const encoder = new TextEncoder();
                const names = data.ports.map(port => encoder.encode(port.name));
                const tableSize = names.length * 16;
                const size = tableSize + names.reduce((sum, name) => sum + name.length, 0);
                const pointer = size ? requireFunction(instance.exports, "malloc")(size) : 0;
                if (size && !pointer) throw new Error("MIDI port allocation failed");
                try {
                    const table = new Uint32Array(self.reflexMemory.buffer, pointer, names.length * 4);
                    const bytes = new Uint8Array(self.reflexMemory.buffer);
                    let offset = pointer + tableSize;
                    data.ports.forEach((port, i) => {
                        table.set([port.token, (port.output ? 1 : 0) | (port.enabled ? 2 : 0), offset, names[i].length], i * 4);
                        bytes.set(names[i], offset);
                        offset += names[i].length;
                    });
                    requireFunction(instance.exports, "reflexMidiPorts")(pointer, names.length);
                } finally { if (pointer) instance.exports.free(pointer); }
                return;
            }
            case "audio-configure": {
                const pointer = requireFunction(instance.exports, "reflexConfigureAudio")(data.sampleRate);
                self.postMessage({ type: "audio-configured", pointer });
                return;
            }
            case "stop":
                // The page may never get another animation frame.
                stopped = true;
                requireFunction(instance.exports, "reflexStopApplication")();
                self.postMessage({ type: "stopped" });
                return;
            case "start":
                void startApplication(data);
                return;
        }
    } catch (error) {
        stopped = true;
        reportFailure(error);
    }
};

async function startApplication(data) {
    try {
        if (started) throw new Error("Reflex application worker was already started");
        started = true;
        const imports = createImports(data.memory, data.ioPort, data.systemID, text => { assertionMessage = text; }, data.timeOrigin);
        imports.reflex_host.setClipboard = (pointer, length) => {
            if (!length) return;
            const bytes = new Uint8Array(data.memory.buffer, pointer, length).slice();
            self.postMessage({ type: "set-clipboard", text: new TextDecoder().decode(bytes) });
        };
        imports.reflex_host.showKeyboard = (request, inputType, pointer, length, start, count, labelPointer, labelLength) => {
            if (!data.coarsePointer) return false;
            const text = new Uint32Array(data.memory.buffer, pointer, length).slice();
            const label = labelLength ? Array.from(new Uint32Array(data.memory.buffer, labelPointer, labelLength),
                code => String.fromCodePoint(code)).join("") : "";
            self.postMessage({ type: "show-keyboard", request, inputType, text, start, count, label }, [text.buffer]);
            return true;
        };
        imports.reflex_host.dismissKeyboard = request => {
            self.postMessage({ type: "dismiss-keyboard", request });
        };
        imports.reflex_gl = createGLImports(data.memory, data.canvas, () => instance.exports);
        imports.reflex_host.setTitle = (p, n) => {
            const text = new TextDecoder().decode(new Uint8Array(data.memory.buffer, p, n).slice());
            self.postMessage({ type: "title", text });
        };
        // Order matches System::MouseCursor; invalid values fall back to arrow.
        const cursors = ["none", "default", "wait", "move", "ew-resize", "ns-resize",
            "nwse-resize", "nesw-resize", "pointer", "grabbing", "text", "not-allowed", "zoom-in"];
        imports.reflex_host.setCursor = value => {
            self.postMessage({ type: "cursor", cursor: cursors[value] ?? "default" });
        };
        let inFrame = false;
        let pendingSize;
        imports.reflex_host.resizeCanvas = (width, height, density, minWidth, minHeight, windowId) => {
            if (data.canvas.width !== width * density) data.canvas.width = width * density;
            if (data.canvas.height !== height * density) data.canvas.height = height * density;
            const size = { type: "size", width, height, minWidth, minHeight, windowId };
            if (inFrame) pendingSize = size;
            else self.postMessage(size);
        };
        imports.reflex_host.windowUpdate = (id, p, n, flags) => {
            const title = new TextDecoder().decode(new Uint8Array(data.memory.buffer, p, n).slice());
            self.postMessage({ type: "window", id, title, alive: Boolean(flags & 1), selected: Boolean(flags & 2) });
        };
        const onInstance = await loadApplicationImports(imports, data, "application");
        instance = await WebAssembly.instantiate(data.module, imports);
        if (stopped) return;
        const exports = instance.exports;
        const initialize = requireFunction(exports, "reflexRuntimeInitialize");
        const start = requireFunction(exports, "reflexStartApplication");
        const clock = requireFunction(exports, "reflexOnAnimationClock");
        if (initialize() !== 1) throw new Error("Reflex runtime was already initialized");

        // Retain the canvas for the forthcoming browser Renderer backend.
        self.reflexCanvas = data.canvas;
        self.reflexMemory = data.memory;
        screenSize = notifiedScreenSize = data.screenSize;
        requireFunction(exports, "reflexSetScreenSize")(screenSize.width, screenSize.height);
        requireFunction(exports, "reflexSetPixelDensity")(screenSize.density);
        const encoder = new TextEncoder();
        const argumentsUTF8 = data.commandLine.map(argument => encoder.encode(argument));
        const deepLink = encoder.encode(data.deepLink);
        const tableSize = argumentsUTF8.length * 8;
        const argumentsSize = tableSize + deepLink.byteLength + argumentsUTF8.reduce((size, argument) => size + argument.byteLength, 0);
        const argumentsPointer = argumentsSize ? requireFunction(exports, "malloc")(argumentsSize) : 0;
        if (argumentsSize && !argumentsPointer) throw new Error("Command-line argument allocation failed");
        try
        {
            // Each descriptor contains a wasm32 UTF-8 pointer and byte length.
            const table = new Uint32Array(data.memory.buffer, argumentsPointer, argumentsUTF8.length * 2);
            const bytes = new Uint8Array(data.memory.buffer, argumentsPointer, argumentsSize);
            let offset = tableSize;
            for (let index = 0; index < argumentsUTF8.length; ++index)
            {
                table[index * 2] = argumentsPointer + offset;
                table[index * 2 + 1] = argumentsUTF8[index].byteLength;
                bytes.set(argumentsUTF8[index], offset);
                offset += argumentsUTF8[index].byteLength;
            }
            bytes.set(deepLink, offset);
            start(argumentsPointer, argumentsUTF8.length, argumentsPointer + offset, deepLink.byteLength);
        }
        finally
        {
            if (argumentsPointer) requireFunction(exports, "free")(argumentsPointer);
        }
        if (typeof requestAnimationFrame !== "function") throw new Error("Worker animation frames are unavailable");
        const frame = () => {
            if (stopped) return;
            try {
                inFrame = true;
                if (pendingChanges) {
                    pendingChanges = false;
                    if (pendingWindow !== undefined) {
                        const id = pendingWindow;
                        pendingWindow = undefined;
                        requireFunction(exports, "reflexSelectWindow")(id);
                    }
                    if (pendingWindowSize) {
                        const { width, height } = pendingWindowSize;
                        pendingWindowSize = undefined;
                        requireFunction(exports, "reflexSetWindowSize")(width, height);
                    }
                }
                // A display notification reopens the editor on the next clock tick.
                if (displayChangeAt && performance.now() >= displayChangeAt) {
                    displayChangeAt = 0;
                    notifiedScreenSize = screenSize;
                    requireFunction(exports, "reflexNotifyDisplayChange")();
                }
                clock();
                // Publish only the final dimensions after the new window has drawn.
                if (pendingSize) {
                    self.postMessage(pendingSize);
                    pendingSize = undefined;
                }
                if (!stopped) requestAnimationFrame(frame);
            } catch (error) {
                stopped = true;
                reportFailure(error);
            } finally {
                inFrame = false;
            }
        };
        requestAnimationFrame(frame);
        await onInstance?.(instance);
        self.postMessage({ type: "ready" });
    } catch (error) {
        stopped = true;
        reportFailure(error);
    }
}

// Decisions about browser defaults stay in this main-thread handler. Reflex
// receives input asynchronously on its application worker, as on Android.
import { attachTouchInput } from "./touch.js?r8-dev";

export function attachInput(canvas, worker, timeOrigin, keyboard) {
    const removals = [];
    let activePointer;
    let pressedButtons = 0;
    let pointerX, pointerY;
    let lastPress;
    let pendingLeave;
    let pointerEntered = false;
    canvas.tabIndex = 0;
    // Keep the application surface keyboard-focusable without browser focus chrome.
    canvas.style.outline = "none";
    canvas.style.touchAction = "none";
    const touch = attachTouchInput(canvas, worker, timeOrigin, keyboard);
    const modifiers = event => (event.shiftKey ? 1 : 0) | (event.ctrlKey ? 2 : 0) | (event.altKey ? 4 : 0) | (event.metaKey ? 8 : 0);
    const send = (kind, a = 0, b = 0, event = {}) => worker.postMessage({ type: "input", kind, a, b, modifiers: modifiers(event), repeat: Boolean(event.repeat) });
    const listen = (target, name, fn, options) => { target.addEventListener(name, fn, options); removals.push(() => target.removeEventListener(name, fn, options)); };
    const enter = event =>
    {
        if (pointerEntered) return;
        pointerEntered = true;
        send(1, 0, 0, event);
    };
    const leave = event =>
    {
        if (!pointerEntered) return;
        pointerEntered = false;
        send(2, 0, 0, event);
    };
    const position = event => {
        // The pointer may already be over the canvas when listeners are attached.
        // Establish GLX's pointer window before forwarding any position.
        enter(event);
        const rect = canvas.getBoundingClientRect();
        // CSS dimensions can compensate fractional DPR; input stays in Reflex units.
        pointerX = (event.clientX - rect.left) * Number(canvas.dataset.logicalWidth || rect.width) / rect.width;
        pointerY = (event.clientY - rect.top) * Number(canvas.dataset.logicalHeight || rect.height) / rect.height;
        send(3, pointerX, pointerY, event);
    };
    listen(canvas, "pointerenter", event => { if (event.pointerType === "touch") return; pendingLeave = undefined; enter(event); });
    listen(canvas, "pointerleave", event => {
        if (event.pointerType === "touch") return;
        // A resize can move the canvas out from under a captured pointer.
        if (pressedButtons) pendingLeave = event;
        else leave(event);
    });
    // Additional button presses and releases arrive as pointermove during capture.
    const updateButtons = (event, buttons) => {
        const changed = pressedButtons ^ buttons;
        pressedButtons = buttons;
        for (let bit = 1; bit <= changed; bit <<= 1) {
            if (!(changed & bit)) continue;
            const right = bit === 2 ? 1 : 0;
            if (buttons & bit) {
                // Pointer events don't carry the mouse click count.
                const { pointerId, button, timeStamp } = event;
                const double = lastPress && lastPress.pointerId === pointerId &&
                    lastPress.button === button && timeStamp - lastPress.timeStamp < 400 &&
                    Math.abs(pointerX - lastPress.x) <= 4 && Math.abs(pointerY - lastPress.y) <= 4;
                lastPress = double ? undefined : { pointerId, button, timeStamp, x: pointerX, y: pointerY };
                send(4, right, double ? 1 : 0, event);
            }
            else send(5, right, 0, event);
        }
    };
    listen(canvas, "pointerdown", event => {
        if (event.pointerType === "touch" || activePointer !== undefined) return;
        event.preventDefault();
        canvas.focus();
        canvas.setPointerCapture(event.pointerId);
        activePointer = event.pointerId;
        position(event);
        updateButtons(event, event.buttons);
    });
    listen(canvas, "pointermove", event => {
        if (event.pointerType === "touch") return;
        position(event);
        if (event.pointerId === activePointer) updateButtons(event, event.buttons);
    });
    const finishPointer = event => {
        if (event.pointerId !== activePointer) return;
        activePointer = undefined;
        if (event.type === "pointercancel") lastPress = undefined;
        updateButtons(event, 0);
        if (pendingLeave) {
            leave(pendingLeave);
            pendingLeave = undefined;
        }
    };
    listen(canvas, "pointerup", finishPointer);
    listen(canvas, "pointercancel", finishPointer);
    listen(canvas, "contextmenu", event => event.preventDefault());
    listen(canvas, "wheel", event =>
    {
        event.preventDefault();
        position(event);
        // GLX consumes scroll distances, not wheel ticks. Native backends use 32 units per line.
        const mode = event.deltaMode;
        const scaleX = mode === WheelEvent.DOM_DELTA_PAGE ? Number(canvas.dataset.logicalWidth || canvas.clientWidth) : mode === WheelEvent.DOM_DELTA_LINE ? 32 : 1;
        const scaleY = mode === WheelEvent.DOM_DELTA_PAGE ? Number(canvas.dataset.logicalHeight || canvas.clientHeight) : mode === WheelEvent.DOM_DELTA_LINE ? 32 : 1;
        send(6, -event.deltaX * scaleX * 0.5, -event.deltaY * scaleY * 0.5, event);
    }, { passive: false });
    listen(canvas, "focus", event => { if (!keyboard.active) send(7, 0, 0, event); });
    listen(canvas, "blur", event => { if (!keyboard.active) send(8, 0, 0, event); });
    const keys = { Tab:13, Enter:14, Escape:15, Space:16, Backspace:17, Insert:18, Delete:19, Home:20, End:21,
        PageUp:22, PageDown:23, ArrowUp:24, ArrowDown:25, ArrowLeft:26, ArrowRight:27,
        NumpadDivide:28, NumpadMultiply:29, NumpadSubtract:30, NumpadAdd:31, Minus:42, Equal:43, Slash:44, BracketLeft:71, BracketRight:72 };
    for (let i = 1; i <= 12; ++i) keys[`F${i}`] = i;
    for (let i = 1; i <= 9; ++i) keys[`Digit${i}`] = 31 + i;
    keys.Digit0 = 41;
    for (let i = 0; i < 26; ++i) keys[`Key${String.fromCharCode(65 + i)}`] = 45 + i;
    listen(canvas, "paste", event => {
        event.preventDefault();
        const value = event.clipboardData.getData("text/plain").replace(/\r\n?/g, "\n");
        // GLX indexes text with 16 bits. A code point takes at most two UTF-16 units.
        if (!value || value.length > 2 * 65535) return;
        const text = Uint32Array.from(value, c => c.codePointAt(0));
        worker.postMessage({ type: "paste", text }, [text.buffer]);
    });
    listen(canvas, "keydown", event => {
        if (event.ctrlKey || event.metaKey) {
            // Let the browser deliver paste data instead of dispatching an empty Ctrl+V.
            if (event.code === "KeyV") return;
            if (event.code === "KeyC" || event.code === "KeyX") {
                event.preventDefault();
                // Web GLX uses Ctrl as the primary modifier, including for Cmd+C.
                if (event.code === "KeyC" && !event.repeat) send(9, keys.KeyC, 0, { ctrlKey: true });
                return; // Cut would remove text before the browser confirms the write.
            }
        }
        event.preventDefault();
        send(9, keys[event.code] || 0, 0, event);
        if (Array.from(event.key).length === 1 && !event.ctrlKey && !event.metaKey) send(11, event.key.codePointAt(0), 0, event);
    });
    listen(canvas, "keyup", event => { event.preventDefault(); send(10, keys[event.code] || 0, 0, event); });
    return {
        cancelTouches: touch.cancelTouches,
        detach: () =>
        {
            touch.detach();
            for (const remove of removals) remove();
        },
    };
}

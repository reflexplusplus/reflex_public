export function attachTouchInput(canvas, worker, timeOrigin, keyboard)
{
    const contacts = new Map();
    const removals = [];
    const listen = (target, name, callback) =>
    {
        target.addEventListener(name, callback, { passive: false });
        removals.push(() => target.removeEventListener(name, callback));
    };
    const send = (kind, event, timeStamp = event.timeStamp) =>
    {
        const rect = canvas.getBoundingClientRect();
        const x = (event.clientX - rect.left) * Number(canvas.dataset.logicalWidth || rect.width) / rect.width;
        const y = (event.clientY - rect.top) * Number(canvas.dataset.logicalHeight || rect.height) / rect.height;
        const modifiers = (event.shiftKey ? 1 : 0) | (event.ctrlKey ? 2 : 0) | (event.altKey ? 4 : 0) | (event.metaKey ? 8 : 0);
        const timestamp = (performance.timeOrigin + timeStamp - timeOrigin) / 1000;
        worker.postMessage({ type: "touch", kind, id: event.pointerId, x, y, timestamp, modifiers });
    };
    const cancelTouches = () =>
    {
        const now = performance.now();
        for (const contact of contacts.values()) {
            send(3, contact, now);
            keyboard.endTouch(contact.pointerId, true);
        }
        contacts.clear();
    };
    listen(canvas, "pointerdown", event =>
    {
        if (event.pointerType !== "touch") return;
        // Suppress compatibility mouse events: touch has its own native bridge.
        event.preventDefault();
        canvas.focus({ preventScroll: true });
        canvas.setPointerCapture(event.pointerId);
        contacts.set(event.pointerId, event);
        if (event.isPrimary) keyboard.beginTouch(event.pointerId);
        send(0, event);
    });
    listen(canvas, "pointermove", event =>
    {
        if (!contacts.has(event.pointerId)) return;
        event.preventDefault();
        contacts.set(event.pointerId, event);
        send(1, event);
    });
    const finish = (event, cancelled) =>
    {
        if (!contacts.delete(event.pointerId)) return;
        if (!cancelled) send(1, event);
        send(cancelled ? 3 : 2, event);
        // Opening the dialog blurs the canvas. Deliver the release first.
        keyboard.endTouch(event.pointerId, cancelled);
    };
    listen(canvas, "pointerup", event => finish(event, false));
    listen(canvas, "pointercancel", event => finish(event, true));
    listen(canvas, "lostpointercapture", event => finish(event, true));
    listen(window, "blur", cancelTouches);
    listen(canvas, "blur", cancelTouches);
    listen(document, "visibilitychange", () =>
    {
        if (document.visibilityState === "hidden") cancelTouches();
    });
    return {
        cancelTouches,
        detach: () =>
        {
            cancelTouches();
            for (const remove of removals) remove();
        },
    };
}

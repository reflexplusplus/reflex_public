export function measureViewport(stage) {
    const style = getComputedStyle(stage);
    const padding = parseFloat(style.getPropertyValue("--viewport-padding")) || 0;
    const thickness = parseFloat(style.getPropertyValue("--scrollbar-size")) || 32;
    const width = Math.max(0, stage.clientWidth - 2 * padding);
    const height = Math.max(0, stage.clientHeight - 2 * padding);
    return { width, height, padding, thickness };
}

// Optional presentation for the stock launcher. Keep layout scaling on the
// surface and touch zoom on the canvas so each can change independently.
export function attachViewport(app, stage, { fit, overflow, windowSelector, touchMode = "raw", maxWidth = Infinity, maxHeight = Infinity }) {
    const canvas = stage.querySelector("canvas");
    const viewport = document.createElement("div");
    viewport.id = stage.id + "-viewport";
    const surface = document.createElement("div");
    viewport.className = "reflex-viewport";
    surface.className = "reflex-surface";
    stage.append(viewport);
    viewport.append(surface);
    surface.append(canvas);
    const scale = overflow === "scale";
    const originalSizes = new Map();
    let layoutScale = 1;

    const originalTouchAction = stage.style.touchAction;
    const originalTransform = canvas.style.transform;
    const originalOrigin = canvas.style.transformOrigin;
    const contacts = new Map();
    let requestedMode;
    let gesturing = false;
    let switchingMode = false;
    let previous;
    let zoom = 1, panX = 0, panY = 0;

    function resetZoom() {
        zoom = 1;
        panX = panY = 0;
        canvas.style.transform = originalTransform;
        canvas.style.transformOrigin = originalOrigin;
    }

    function applyMode() {
        gesturing = switchingMode = false;
        previous = undefined;
        touchMode = requestedMode;
        stage.style.touchAction = touchMode === "viewport" ? "none" : originalTouchAction;
        // A scrollable viewport can handle browser gestures before the stage.
        viewport.style.touchAction = touchMode === "viewport" ? "none" : "";
    }

    function setTouchMode(mode) {
        if (mode !== "raw" && mode !== "viewport") throw new Error('touchMode must be "raw" or "viewport"');
        if (mode === requestedMode) return;
        requestedMode = mode;
        if (!contacts.size) return applyMode();
        app.cancelTouches();
        switchingMode = true;
        previous = undefined;
    }
    setTouchMode(touchMode);

    function gesture() {
        if (contacts.size < 2) return;
        const [a, b] = contacts.values();
        return {
            x: (a.clientX + b.clientX) / 2, y: (a.clientY + b.clientY) / 2,
            distance: Math.hypot(a.clientX - b.clientX, a.clientY - b.clientY),
        };
    }

    // Observe canvas contacts before the runtime, including in raw mode so a
    // mode switch can wait for all fingers to lift. Leave scrollbars alone.
    stage.addEventListener("pointerdown", event => {
        if (event.pointerType !== "touch") return;
        const background = event.target === stage || event.target === viewport || event.target === surface;
        if (event.target !== canvas && !(background && touchMode === "viewport")) return;
        contacts.set(event.pointerId, event);
        if (!switchingMode && touchMode === "viewport" && contacts.size === 2) {
            if (!gesturing) app.cancelTouches();
            gesturing = true;
            previous = gesture();
        }
        if (event.target === canvas && !gesturing && !switchingMode) return;
        event.preventDefault();
        event.stopPropagation();
        event.target.setPointerCapture(event.pointerId);
    }, true);

    stage.addEventListener("pointermove", event => {
        if (!contacts.has(event.pointerId)) return;
        contacts.set(event.pointerId, event);
        if (!previous || !layoutScale) return;
        const current = gesture();
        const ratio = previous.distance ? current.distance / previous.distance : 1;
        const next = Math.max(0.25, Math.min(8, zoom * ratio));
        const rect = canvas.getBoundingClientRect();
        // Convert screen deltas to the surface's local coordinates.
        panX += (current.x - rect.left - (previous.x - rect.left) * next / zoom) / layoutScale;
        panY += (current.y - rect.top - (previous.y - rect.top) * next / zoom) / layoutScale;
        zoom = next;
        canvas.style.transformOrigin = "0 0";
        canvas.style.transform = `translate(${panX}px, ${panY}px) scale(${zoom})`;
        previous = current;
    }, true);

    function finish(event) {
        if (!contacts.delete(event.pointerId)) return;
        if (!contacts.size) applyMode();
        else if (previous) previous = gesture();
    }
    for (const name of ["pointerup", "pointercancel", "lostpointercapture"]) {
        stage.addEventListener(name, finish, true);
    }
    function clearContacts() {
        contacts.clear();
        applyMode();
    }
    canvas.addEventListener("blur", clearContacts);
    window.addEventListener("blur", clearContacts);
    document.addEventListener("visibilitychange", () => {
        if (document.visibilityState === "hidden") clearContacts();
    });

    app.onWindowsChanged(windows => {
        for (const id of originalSizes.keys()) {
            if (!windows.some(window => window.id === id)) originalSizes.delete(id);
        }
        if (windowSelector) {
            windowSelector.replaceChildren(...windows.map(({ id, title, selected }) =>
                new Option(title || `Window ${id}`, String(id), false, selected)));
            windowSelector.hidden = windows.length < 2;
        }
    });
    if (windowSelector) {
        windowSelector.onchange = () => {
            app.selectWindow(Number(windowSelector.value));
            canvas.focus();
        };
    }

    const styles = document.createElement("style");
    styles.textContent = `
        .reflex-viewport {
            position: absolute; inset: 0; display: flex; overflow: auto; scrollbar-width: none;
        }
        .reflex-viewport::-webkit-scrollbar { display: none; }
        .reflex-surface { flex: none; margin: auto; }
        .reflex-track {
            position: absolute; touch-action: none; user-select: none; cursor: pointer;
            display: flex; align-items: center;
        }
        .reflex-track[hidden] { display: none; }
        .reflex-track > div { position: absolute; pointer-events: none; background: var(--scrollbar-colour, #555b63); border-radius: 6px; }
        .reflex-track:active > div { background: #818995; }
        .reflex-track:focus-visible { outline: 2px solid #79e1c4; outline-offset: -2px; }
        .reflex-x { left: var(--viewport-padding, 0px); bottom: 0; height: var(--scrollbar-size, 32px); }
        .reflex-y { top: var(--viewport-padding, 0px); right: 0; width: var(--scrollbar-size, 32px); flex-direction: column; }
        .reflex-x > div { height: var(--scrollbar-thumb, 10px); }
        .reflex-y > div { width: var(--scrollbar-thumb, 10px); }
    `;
    document.head.append(styles);

    function scrollbar(horizontal) {
        const track = document.createElement("div");
        const thumb = document.createElement("div");
        const position = horizontal ? "scrollLeft" : "scrollTop";
        const start = horizontal ? "left" : "top";
        const axis = horizontal ? "horizontal" : "vertical";
        track.className = horizontal ? "reflex-track reflex-x" : "reflex-track reflex-y";
        track.tabIndex = 0;
        track.setAttribute("role", "scrollbar");
        track.setAttribute("aria-controls", viewport.id);
        track.setAttribute("aria-orientation", axis);
        track.setAttribute("aria-label", "Scroll " + axis + "ly");
        track.append(thumb);
        stage.append(track);

        let limit, length, travel, grab;
        function paint() {
            const value = viewport[position];
            thumb.style[start] = value * travel / limit + "px";
            track.setAttribute("aria-valuenow", Math.round(value));
        }
        viewport.addEventListener("scroll", () => { if (!track.hidden) paint(); });
        function coordinate(event) {
            return (horizontal ? event.clientX : event.clientY) - track.getBoundingClientRect()[start];
        }
        function move(event) {
            viewport[position] = (coordinate(event) - grab) * limit / travel;
        }
        track.onpointerdown = event => {
            if (!event.isPrimary || event.button !== 0) return;
            track.setPointerCapture(event.pointerId);
            const offset = coordinate(event) - viewport[position] * travel / limit;
            // The entire track thickness is grabbable, including beside the thumb.
            grab = offset >= 0 && offset <= length ? offset : length / 2;
            move(event);
        };
        track.onpointermove = event => {
            if (event.isPrimary && track.hasPointerCapture(event.pointerId)) move(event);
        };
        track.onkeydown = event => {
            const step = horizontal ? viewport.clientWidth : viewport.clientHeight;
            switch (event.key) {
                case "ArrowLeft": case "ArrowUp": viewport[position] -= 32; break;
                case "ArrowRight": case "ArrowDown": viewport[position] += 32; break;
                case "PageUp": viewport[position] -= step; break;
                case "PageDown": viewport[position] += step; break;
                case "Home": viewport[position] = 0; break;
                case "End": viewport[position] = limit; break;
                default: return;
            }
            event.preventDefault();
        };
        return (visible, inset) => {
            track.style[horizontal ? "right" : "bottom"] = inset + "px";
            const extent = horizontal ? viewport.clientWidth : viewport.clientHeight;
            const total = horizontal ? viewport.scrollWidth : viewport.scrollHeight;
            limit = total - extent;
            track.hidden = !visible || limit <= 0 || extent <= 1;
            if (track.hidden) return;
            length = Math.min(extent - 1, Math.max(48, extent * extent / total));
            travel = extent - length;
            thumb.style[horizontal ? "width" : "height"] = length + "px";
            track.setAttribute("aria-valuemax", limit);
            paint();
        };
    }

    const horizontal = scrollbar(true);
    const vertical = scrollbar(false);
    let lastRequest;
    function layout() {
        const { width, height, padding, thickness } = measureViewport(stage);
        app.setScreenSize(width, height);
        const { logicalWidth, logicalHeight, minWidth, minHeight, windowId } = canvas.dataset;
        if (!logicalWidth || !logicalHeight) return;
        // Only the part of a track outside the gutter consumes extra space.
        const extra = Math.max(0, thickness - padding);
        const unit = app.cssScale;
        // Use the window minimum to reserve tracks before asking for a fit.
        // Basing this on the previous fitted size would cause spurious overflow.
        const w = (fit ? minWidth : logicalWidth) * unit;
        const h = (fit ? minHeight : logicalHeight) * unit;
        const showY = !scale && h > height - (w > width ? extra : 0);
        const showX = !scale && w > width - (showY ? extra : 0);
        const right = showY ? extra : 0;
        const bottom = showX ? extra : 0;
        viewport.style.inset = `${padding}px ${padding + right}px ${padding + bottom}px ${padding}px`;
        // Let the canvas shadow extend into unused gutters.
        viewport.style.overflow = scale ? "clip" : showX || showY ? "auto" : "visible";
        const id = Number(windowId);
        if (fit) {
            if (!originalSizes.has(id)) originalSizes.set(id, [Number(logicalWidth), Number(logicalHeight)]);
            const requestedWidth = Math.min(maxWidth, Math.floor((width - right) / unit));
            const requestedHeight = Math.min(maxHeight, Math.floor((height - bottom) / unit));
            const request = [windowId, requestedWidth, requestedHeight, minWidth, minHeight].join(":");
            if (request !== lastRequest) {
                lastRequest = request;
                app.setWindowSize(requestedWidth, requestedHeight);
            }
        } else if (originalSizes.has(id)) {
            app.setWindowSize(...originalSizes.get(id));
            originalSizes.delete(id);
        }
        if (scale) {
            layoutScale = Math.min(1, width / (logicalWidth * unit), height / (logicalHeight * unit));
            surface.style.position = "absolute";
            surface.style.left = surface.style.top = "50%";
            surface.style.transform = `translate(-50%, -50%) scale(${layoutScale})`;
        }
        horizontal(showX, padding + right);
        vertical(showY, padding + bottom);
    }
    const resize = new ResizeObserver(layout);
    resize.observe(stage);
    resize.observe(canvas);
    new MutationObserver(layout).observe(canvas, { attributes: true,
        attributeFilter: ["data-window-id", "data-min-width", "data-min-height"] });
    layout();
    return {
        setTouchMode,
        resetZoom,
        setFit(enabled) {
            fit = enabled;
            lastRequest = undefined;
            layout();
        },
    };
}

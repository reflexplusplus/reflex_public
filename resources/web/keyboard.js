// Match System::VirtualKeyboardInputType. Use inputMode for email and numbers
// so the browser still exposes selectionStart and selectionEnd.
const modes = ["text", "email", "text", "numeric", "tel", "url", "text"];

export function createKeyboard(canvas, worker) {
    let dialog, field, request, touchId, pending;
    const viewport = window.visualViewport;
    const layout = () => {
        dialog.style.top = (viewport?.offsetTop ?? 0) + "px";
        dialog.style.height = (viewport?.height ?? window.innerHeight) + "px";
    };
    const dismiss = (id = request) => {
        if (pending && (id === undefined || id === pending.request)) pending = undefined;
        if (!dialog || id !== request) return;
        viewport?.removeEventListener("resize", layout);
        viewport?.removeEventListener("scroll", layout);
        dialog.close();
        dialog.remove();
        canvas.focus({ preventScroll: true });
        dialog = field = request = undefined;
    };
    const finish = (id, commit) => {
        if (id !== request) return;
        // DOM offsets count UTF-16 units. Reflex Web uses 32-bit characters.
        const value = commit ? field.value : "";
        const text = Uint32Array.from(value, c => c.codePointAt(0));
        const start = Array.from(value.slice(0, field.selectionStart)).length;
        const count = Array.from(value.slice(field.selectionStart, field.selectionEnd)).length;
        worker.postMessage({ type: "finish-keyboard", request, commit, text, start, count }, [text.buffer]);
        dismiss();
    };
    const cancel = request => {
        worker.postMessage({ type: "finish-keyboard", request, commit: false,
            text: new Uint32Array(), start: 0, count: 0 });
    };
    const open = (data, trigger) => {
        if (dialog) dismiss();
        const id = data.request;
        const multiline = data.inputType === 6;
        const template = document.querySelector("template#reflex-keyboard");
        const editor = template?.content.querySelector("dialog")?.cloneNode(true);
        const required = ["input", "textarea", 'button[data-action="cancel"]', 'button[data-action="done"]'];
        const missing = !template ? "template#reflex-keyboard" : !editor ? "dialog" :
            required.find(selector => !editor.querySelector(selector));
        if (missing) {
            console.error(`Reflex: Missing ${missing} in the launcher's keyboard template.`);
            cancel(id);
            return;
        }
        request = id;
        dialog = editor;
        dialog.classList.toggle("multiline", multiline);
        dialog.querySelector(multiline ? "input" : "textarea").remove();
        field = dialog.querySelector(multiline ? "textarea" : "input");
        const label = dialog.querySelector("label");
        if (label && data.label) {
            field.id ||= "reflex-keyboard-field";
            field.removeAttribute("aria-label");
            label.htmlFor = field.id;
            label.textContent = data.label;
            label.hidden = false;
        }
        let press;
        dialog.onpointerdown = event => {
            if (!event.isPrimary) return;
            press = event;
            if (event.target === field) return;
            // Keep the keyboard up while interacting with the rest of the editor.
            event.preventDefault();
            if (!event.target.closest("button")) field.focus({ preventScroll: true });
        };
        dialog.onpointercancel = event => {
            if (event.pointerId === press?.pointerId) press = undefined;
        };
        for (const commit of [false, true]) {
            const button = dialog.querySelector(commit ? 'button[data-action="done"]' : 'button[data-action="cancel"]');
            button.onclick = event => {
                // The tap that opened the editor may end over a button. Keyboard
                // and accessibility clicks have no corresponding pointer press.
                if (event.detail || event.pointerType) {
                    if (press?.target.closest("button") !== button) return;
                    if (event.pointerType && event.pointerId !== press.pointerId) return;
                }
                finish(id, commit);
            };
        }
        if (data.inputType === 2) field.type = "password";
        field.inputMode = modes[data.inputType];
        field.enterKeyHint = multiline ? "enter" : "done";
        field.autofocus = true;
        field.maxLength = 65535;
        field.onkeydown = event => {
            if (!multiline && event.key === "Enter" && !event.isComposing) {
                event.preventDefault();
                finish(id, true);
            }
        };
        dialog.oncancel = event => { event.preventDefault(); finish(id, false); };
        document.body.append(dialog);
        viewport?.addEventListener("resize", layout);
        viewport?.addEventListener("scroll", layout);
        layout();
        const chars = Array.from(data.text, code => String.fromCodePoint(code));
        field.value = chars.join("");
        dialog.showModal();
        field.focus({ preventScroll: true });
        field.setSelectionRange(chars.slice(0, data.start).join("").length,
            chars.slice(0, data.start + data.count).join("").length);
        dialog.dataset.keyboardTrigger = trigger;
        dialog.dataset.initialFocus = document.activeElement === field ? "yes" : "no";
    };
    return {
        beginTouch(id) { touchId = id; },
        show(data) {
            if (touchId === undefined) open(data, "async");
            else pending = data;
        },
        endTouch(id, cancelled) {
            if (id !== touchId) return;
            touchId = undefined;
            if (!pending) return;
            const data = pending;
            pending = undefined;
            if (cancelled) {
                cancel(data.request);
            } else {
                // Keep focus() on the trusted pointerup call stack for iOS.
                open(data, "pointerup");
            }
        },
        dismiss,
        get active() { return !!dialog; }
    };
}

// Async browser APIs live here; the calling Reflex worker waits on the reply.
// Operation codes match ioRequest and PathRequest in web/file.cpp and web/http.cpp.
const FILE_OPEN = 0;
const FILE_CLOSE = 1;
const FILE_SIZE = 2;
const FILE_READ = 3;
const FILE_WRITE = 4;
const FILE_TRUNCATE = 5;
const FILE_FLUSH = 6;

const MAKE_DIRECTORY = 7;
const PATH_EXISTS = 8;
const IS_DIRECTORY = 9;
const DELETE_ENTRY = 10;
const PATH_SIZE = 12;
const PATH_MODIFIED_TIME = 13;
const RENAME_FILE = 14;
const DIRECTORY_OPEN = 15;
const DIRECTORY_NEXT = 16;
const DIRECTORY_CLOSE = 17;

const HTTP_REQUEST = 20;
const HTTP_STATUS = 21;
const HTTP_READ_HEADERS = 22;
const HTTP_HEADERS_SIZE = 23;
const HTTP_READ_BODY = 24;
const HTTP_CLOSE = 25;

let memory;
let nextHandle = 1;
const ports = new Map();
const files = new Map();
const directories = new Map();
const responses = new Map();
const decoder = new TextDecoder();
const text = (p, n) => decoder.decode(new Uint8Array(memory.buffer, p, n).slice());
const bytes = (p, n) => new Uint8Array(memory.buffer, p, n);
// Chromium limits a single sync access handle write to a signed 32-bit size.
const maxTransferSize = 0x7fffffff;
// Include the path for diagnosis without exposing URL credentials/query values.
const diagnosticURL = value => {
    const url = new URL(value);
    return url.origin + url.pathname + (url.search ? "?[query omitted]" : "");
};
async function parent(path, create = false) {
    const parts = path.split("/").filter(Boolean);
    if (parts.some(part => part === "." || part === "..")) throw new Error("Invalid OPFS path");
    let directory = await navigator.storage.getDirectory();
    const name = parts.pop();
    for (const part of parts) directory = await directory.getDirectoryHandle(part, { create });
    return { directory, name };
}
async function directory(path, create = false) {
    let result = await navigator.storage.getDirectory();
    for (const part of path.split("/").filter(Boolean)) {
        if (part === "." || part === "..") throw new Error("Invalid OPFS path");
        result = await result.getDirectoryHandle(part, { create });
    }
    return result;
}
async function execute(data) {
    const { operation: op, handle, pointer: p, length: n, offset } = data;
    const file = files.get(handle);
    const at = Number(offset);
    if (!Number.isSafeInteger(at) || at < 0) throw new Error("Invalid file offset");
    switch (op) {
        case FILE_OPEN: {
            const { directory, name } = await parent(text(p, n));
            const entry = await directory.getFileHandle(name, { create: handle !== 0 });
            const access = await entry.createSyncAccessHandle({ mode: handle === 0 ? "read-only" : "readwrite" });
            if (handle === 1) access.truncate(0);
            const id = nextHandle++;
            files.set(id, { access, writable: handle !== 0 });
            return id;
        }
        case FILE_CLOSE: { try { if (file.writable) file.access.flush(); } finally { file.access.close(); files.delete(handle); } return 0; }
        case FILE_SIZE: return file.access.getSize();
        case FILE_READ:
        case FILE_WRITE: {
            if (op === FILE_WRITE && !file.writable) return -1;
            const transfer = op === FILE_READ ? "read" : "write";
            let total = 0;
            while (total < n) {
                const size = Math.min(maxTransferSize, n - total);
                const done = file.access[transfer](bytes(p + total, size), { at: at + total });
                total += done;
                if (done < size) break;
            }
            return total;
        }
        case FILE_TRUNCATE: { if (!file.writable) return -1; file.access.truncate(at); return 0; }
        case FILE_FLUSH: { file.access.flush(); return 0; }
        case MAKE_DIRECTORY: { await directory(text(p, n), true); return 0; }
        case PATH_EXISTS:
        case IS_DIRECTORY: {
            try {
                const path = text(p, n);
                if (!path.split("/").filter(Boolean).length) return 1;
                const { directory, name } = await parent(path);
                if (op === IS_DIRECTORY) await directory.getDirectoryHandle(name);
                else { try { await directory.getFileHandle(name); } catch { await directory.getDirectoryHandle(name); } }
                return 1;
            } catch { return 0; }
        }
        case DELETE_ENTRY: { const { directory, name } = await parent(text(p, n)); await directory.removeEntry(name); return 0; }
        case PATH_SIZE:
        case PATH_MODIFIED_TIME: {
            const { directory, name } = await parent(text(p, n));
            const entry = await directory.getFileHandle(name);
            const value = await entry.getFile();
            return op === PATH_SIZE ? value.size : Math.floor(value.lastModified / 1000);
        }
        case RENAME_FILE: {
            const [from, to] = text(p, n).split("\0");
            const source = await parent(from);
            const target = await parent(to);
            const entry = await source.directory.getFileHandle(source.name);
            if (typeof entry.move !== "function") return -1;
            await entry.move(target.directory, target.name);
            return 0;
        }
        case DIRECTORY_OPEN: {
            const entries = [];
            for await (const [name, entry] of (await directory(text(p, n))).entries())
                if (handle || !name.startsWith(".")) entries.push({ name, directory: entry.kind === "directory" });
            const id = nextHandle++;
            directories.set(id, entries[Symbol.iterator]());
            return id;
        }
        case DIRECTORY_NEXT: {
            const item = directories.get(handle).next();
            if (item.done) return 0;
            const encoded = new TextEncoder().encode(item.value.name);
            if (encoded.length > n) return -1;
            bytes(p, encoded.length).set(encoded);
            return BigInt(encoded.length) | (item.value.directory ? 1n << 32n : 0n);
        }
        case DIRECTORY_CLOSE: { directories.delete(handle); return 0; }
        case HTTP_REQUEST: {
            const fields = new Uint32Array(memory.buffer, p, 10);
            const method = text(fields[0], fields[1]);
            const url = text(fields[2], fields[3]);
            const headers = new Headers();
            for (const line of text(fields[4], fields[5]).split("\r\n")) {
                const colon = line.indexOf(":");
                if (colon > 0) headers.append(line.slice(0, colon), line.slice(colon + 1).trim());
            }
            const body = fields[7] ? bytes(fields[6], fields[7]).slice() : undefined;
            const connectTimeout = fields[8], readTimeout = fields[9];
            const controller = new AbortController();
            const timer = connectTimeout ? setTimeout(() => controller.abort(), connectTimeout) : undefined;
            try {
                const response = await fetch(url, { method, headers, body, signal: controller.signal });
                const responseHeaders = new TextEncoder().encode(Array.from(response.headers, ([key, value]) => `${key}: ${value}\r\n`).join(""));
                const id = nextHandle++;
                responses.set(id, { status: response.status, headers: responseHeaders, reader: response.body?.getReader(), controller, readTimeout, remainder: new Uint8Array() });
                return id;
            } catch (error) {
                controller.abort();
                const reason = error.name === "AbortError" ? "connection timed out or was aborted" :
                    `${error.message}; check server CORS headers, TLS and connectivity`;
                throw new Error(`${method} ${diagnosticURL(url)} failed: ${reason}`);
            }
            finally { clearTimeout(timer); }
        }

        case HTTP_STATUS: return responses.get(handle).status;
        case HTTP_READ_HEADERS: {
            const part = responses.get(handle).headers.subarray(at, at + n);
            bytes(p, part.length).set(part);
            return part.length;
        }
        case HTTP_HEADERS_SIZE: return responses.get(handle).headers.length;
        case HTTP_READ_BODY: {
            const response = responses.get(handle);
            if (!n || !response.reader) return 0;
            if (!response.remainder.length) {
                let timer;
                try {
                    const item = await (response.readTimeout ? Promise.race([
                        response.reader.read(),
                        new Promise((resolve, reject) => { timer = setTimeout(() => { response.controller.abort(); reject(new Error("HTTP read timeout")); }, response.readTimeout); }),
                    ]) : response.reader.read());
                    if (item.done) return 0;
                    response.remainder = item.value;
                } finally { clearTimeout(timer); }
            }
            const size = Math.min(n, response.remainder.length);
            bytes(p, size).set(response.remainder.subarray(0, size));
            response.remainder = response.remainder.subarray(size);
            return size;
        }
        case HTTP_CLOSE:
            responses.get(handle).controller.abort();
            responses.delete(handle);
            return 0;
        default: return -1;
    }
}
async function completeRequest(data) {
    let result = -1n;
    try { result = BigInt(await execute(data)); }
    catch (error) {
        if (data.operation >= HTTP_REQUEST && data.operation <= HTTP_CLOSE)
            self.postMessage({ type: "http-diagnostic", message: error.message });
        else console.debug("Reflex I/O:", error.message);
    }
    const reply = new DataView(memory.buffer, data.reply, 16);
    reply.setBigInt64(8, result, true);
    const state = new Int32Array(reply.buffer, reply.byteOffset, 1);
    // Publishing ready lets the caller return and reuse this stack slot.
    Atomics.store(state, 0, 1);
    Atomics.notify(state, 0);
}

function reportFailure(error) {
    self.postMessage({ type: "io-fatal", message: error.message });
}

self.onmessageerror = () => reportFailure(new Error("Could not decode an I/O worker control message"));
self.onmessage = ({ data }) => {
    switch (data.type) {
        case "initialize":
            memory = data.memory;
            break;
        case "connect":
            ports.set(data.id, data.port);
            data.port.onmessage = ({ data: request }) => completeRequest(request).catch(reportFailure);
            data.port.onmessageerror = () => reportFailure(new Error("Could not decode an I/O request"));
            break;
        case "disconnect":
            ports.get(data.id).close();
            ports.delete(data.id);
            break;
    }
};

/* xdesk web client: host info, apk banner, authentication and connection */
"use strict";

// ---------------------------------------------------------------- //
// Host info, apk banner

async function fetchInfo() {
    try {
        const res = await fetch("/api/info", {cache: "no-store"});
        if (!res.ok) return;
        state.info = await res.json();
        $("hostName").textContent = state.info.name || "";
        if (state.info.name) document.title = "xdesk - " + state.info.name;
        if (state.info.fingerprint) {
            $("fpText").textContent = state.info.fingerprint;
            $("fpBox").hidden = false;
        }
        const android = /Android/i.test(UA);
        const dismissed = load("apk-dismissed") === (state.info.apk || "");
        if (android && !IN_APP && state.info.apk && !dismissed) {
            $("apkLink").textContent = $("apkLink").textContent.replace(/ \(.*\)$/, "") + " (" + state.info.apk + ")";
            $("apkBanner").hidden = false;
        }
    } catch (e) { /* offline: the websocket error tells it */ }
}

$("apkClose").addEventListener("click", () => {
    $("apkBanner").hidden = true;
    save("apk-dismissed", (state.info && state.info.apk) || "");
});

// ---------------------------------------------------------------- //
// Auth

/*
 * transcript = UTF-8("xdesk-auth-v1|" + role) + serverNonce (32) + clientNonce (32) + fingerprint (32)
 * The browser cannot read the TLS certificate: the fingerprint part is the one announced by /api/info (hex of
 * "AB:CD:..."). For a web client it does not bind the channel (the native clients use the real certificate); the
 * device secret itself is only sent once, inside TLS, in the welcome of the first approved auth
*/
function transcript(role) {
    const fp = hexdecode(state.info && state.info.fingerprint);
    return concat(new TextEncoder().encode("xdesk-auth-v1|" + role), state.serverNonce, state.clientNonce, fp);
}

async function hmac(secret, data) {
    const key = await crypto.subtle.importKey("raw", secret, {name: "HMAC", hash: "SHA-256"}, false, ["sign"]);
    return new Uint8Array(await crypto.subtle.sign("HMAC", key, data));
}

async function onChallenge(msg) {
    state.serverNonce = b64decode(msg.nonce);
    if (msg.host) $("hostName").textContent = msg.host;
    const device = getDevice();
    const code = normalizeCode($("codeInput").value);
    const remember = $("rememberInput").checked;
    if (msg.known && device && crypto.subtle) {
        state.method = "device";
        state.secret = hexdecode(device.secret);
        const proof = await hmac(state.secret, transcript("client"));
        sendJson({t: "auth", method: "device", proof: hexencode(proof), remember: true});
        return;
    }
    if (!code) {
        closeSocket();
        showConnect(t("codeRequired"));
        $("codeInput").focus();
        return;
    }
    state.method = "code";
    state.secret = null;
    sendJson({t: "auth", method: "code", code: code, remember: remember});
}

async function onWelcome(msg) {
    qualitySent = ""; // a new session: the host knows nothing of the last one
    onCursorMode(!(msg.cursor && msg.cursor.embedded === false)); // old hosts: in the frames
    viewSent = {x: 0, y: 0, w: 1, h: 1};
    scheduleView();
    if (state.method === "device" && msg.proof && state.secret && crypto.subtle) {
        const expected = await hmac(state.secret, transcript("server"));
        if (!equalBytes(expected, hexdecode(msg.proof))) {
            closeSocket();
            showClosed(t("deniedTitle"), t("proofMismatch"), false);
            return;
        }
    }
    if (msg.device && msg.device.id && msg.device.secret) {
        save("device", JSON.stringify({id: msg.device.id, secret: msg.device.secret}));
        $("forgetBtn").hidden = false;
    }
    $("codeInput").value = "";
    state.session = msg.session || "";
    state.laneOffer = msg.lanes && msg.lanes.token ? msg.lanes : null;
    state.laneWanted = 1;
    state.laneRetries = 0;
    state.tileIds = new Uint32Array(0);
    state.retry = 0; // back: the next loss starts with a short wait
    state.frameW = 0;
    state.frameH = 0;
    h264Reset(false); // the stream of the new session starts with a key frame
    state.input = {state: "loading", error: ""}; // until the host says (its capture starts with the first viewer)
    state.hostW = msg.screen && msg.screen.w || 0;
    state.hostH = msg.screen && msg.screen.h || 0;
    if (msg.udp) bridgeSend({t: "start", offer: msg.udp});
    state.perms = Object.assign({view: false, control: false, terminal: false, clipboard: false}, msg.perms || {});
    setStatus("active");
    showView("sessionView");
    applyPerms();
    syncClip();
    setMode(state.perms.control ? "control" : "view", true);
    updateScreenState();
    sendQuality();
    state.paused = false; // a new session streams until told otherwise
    state.drawing = 0;
    syncPause();
    $("screen").focus();
}

// ---------------------------------------------------------------- //
// Connection

function connect() {
    // The app hands its udp port right after the load: waited for once
    if (IN_APP && !bridge.port && !bridge.waited) {
        bridge.waited = true;
        setTimeout(connect, 500);
        return;
    }
    closeSocket();
    state.closedByUs = false;
    state.gotBye = false;
    state.clientNonce = randomBytes(32);
    setStatus("connecting");
    showWait(t("connecting"), "", true);
    const name = ($("nameInput").value || "").trim() || guessName();
    save("name", name);

    const ws = new WebSocket("wss://" + location.host + "/ws");
    ws.binaryType = "arraybuffer";
    state.ws = ws;
    ws.onopen = () => {
        const device = getDevice();
        // The udp of the app (udp = 1 in the storage) only on demand: each of its frames crosses the ui thread of android as base64 text
        sendJson({t: "hello", v: PROTOCOL, kind: KIND, name: name, os: guessOs(), device: device ? device.id : "", nonce: b64encode(state.clientNonce), udp: !!bridge.port && load("udp") === "1", enc: (PALETTE ? ["palette", "copy", "zlib"] : ["copy"]).concat(VIDEO_CODECS.filter((c) => h264.decodes[c]))});
    };
    state.seen = Date.now();
    ws.onmessage = (e) => {
        state.seen = Date.now();
        if (typeof e.data === "string") onText(e.data);
        else onBinary(new Uint8Array(e.data));
    };
    ws.onclose = () => lostSocket(ws);
}

// The socket fell (or went silent): a trusted device tries again by itself, else the reason and the button
function lostSocket(ws) {
    if (state.ws !== ws) return;
    state.ws = null;
    closeLanes();
    bridgeSend({t: "stop"});
    releaseAll();
    restoreLines();
    if (state.closedByUs || state.gotBye) return;
    if (state.status !== "active" && state.status !== "pending" && state.status !== "connecting") return;
    if ((state.status === "active" || state.retry) && getDevice() && state.retry < RETRY_MAX) retryLater();
    else {
        state.retry = 0;
        showClosed(t("closedTitle"), t("lostText"), false);
    }
}

// Growing wait: 1, 2, 4, 8 then 15 s (the code is never sent again, only the secret of the device)
function retryLater() {
    const seconds = Math.min(1 << Math.min(state.retry, 4), RETRY_WAIT_MAX);
    state.retry++;
    showClosed(t("closedTitle"), t("retryIn").replace("{n}", seconds), false);
    clearTimeout(state.retryTimer);
    state.retryTimer = setTimeout(connect, seconds * 1000);
}

// The network or the page is back: no reason to wait
function retryNow() {
    if (!state.retryTimer || state.ws) return;
    connect();
}

// The host pings every second: nothing for long on a visible page is a dead link the browser did not see yet
setInterval(() => {
    const ws = state.ws;
    if (!ws || state.status !== "active" || document.hidden || Date.now() - state.seen < SILENCE_MS) return;
    ws.onmessage = null;
    ws.onclose = null;
    try {ws.close();} catch (e) { /* already closed */ }
    lostSocket(ws);
}, 2000);

window.addEventListener("online", retryNow);
document.addEventListener("visibilitychange", () => {
    if (document.hidden) return;
    state.seen = Date.now(); // the timers of a hidden page sleep: a new wait before judging the link
    retryNow();
});

function closeSocket() {
    clearTimeout(state.retryTimer);
    state.retryTimer = 0;
    closeLanes();
    bridgeSend({t: "stop"});
    if (!state.ws) return;
    state.closedByUs = true;
    try {state.ws.close(1000);} catch (e) { /* already closed */ }
    state.ws = null;
}

// false: not connected, nothing left this page (the caller keeps what it had to send)
function sendJson(obj) {
    if (!state.ws || state.ws.readyState !== WebSocket.OPEN) return false;
    state.ws.send(JSON.stringify(obj));
    return true;
}

function sendBin(bytes) {
    if (!state.ws || state.ws.readyState !== WebSocket.OPEN) return false;
    state.ws.send(bytes);
    return true;
}

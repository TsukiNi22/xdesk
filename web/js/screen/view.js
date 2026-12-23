/* xdesk web client: layout, zoom, fullscreen, rights, mode and quality */
"use strict";

// ---------------------------------------------------------------- //
// Layout, zoom, fullscreen

function layoutCanvas() {
    const fit = $("fitSelect").value === "fit";
    $("viewport").classList.toggle("fit", fit);
    if (fit) {
        canvas.style.width = "";
        canvas.style.height = "";
    } else {
        const ratio = window.devicePixelRatio || 1;
        canvas.style.width = (state.frameW / ratio) + "px";
        canvas.style.height = (state.frameH / ratio) + "px";
    }
    requestAnimationFrame(applyZoom);
}

$("fitSelect").addEventListener("change", () => {save("fit", $("fitSelect").value); layoutCanvas();});
$("viewport").addEventListener("scroll", scheduleView, {passive: true}); // 1:1 larger than the window
window.addEventListener("resize", () => {layoutCanvas(); fitActiveTerm();});

$("fullBtn").addEventListener("click", () => {
    const el = $("sessionView");
    if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
    else if (el.requestFullscreen) el.requestFullscreen({navigationUI: "hide"}).catch(() => toast(t("fullscreenFail")));
    else toast(t("fullscreenFail"));
});
document.addEventListener("fullscreenchange", () => {layoutCanvas(); fitActiveTerm();});

// ---------------------------------------------------------------- //
// Rights, mode, quality

function applyPerms() {
    $("modeControl").disabled = !state.perms.control;
    $("cadBtn").disabled = !state.perms.control;
    $("kbdBtn").disabled = !state.perms.control;
    $("newTermBtn").hidden = !state.perms.terminal;
    $("clipTools").hidden = !state.perms.clipboard;
    $("noView").hidden = !!state.perms.view;
    $("viewport").hidden = !state.perms.view;
    if (!state.perms.control && state.mode === "control") setMode("view", false);
    if (!state.perms.terminal) destroyTerms();
    updateKeybar();
    updateScreenState();
}

/* State of the screen and of the controls, over the screen:
 * no frame yet -> spinner "Loading the screen", control asked while the host opens its input -> "Getting the controls ready",
 * no input backend on the host -> its reason (kept on screen), ready -> "Controls ready" for a moment
*/
let readyTimer = 0;

function onInputState(msg) {
    const before = state.input ? state.input.state : "";
    state.input = {state: msg.state || "none", error: msg.error || "", until: msg.wait > 0 ? performance.now() + msg.wait : 0, asked: !!msg.asked, canAsk: msg.canAsk !== false, delay: msg.delay || 60};
    updateScreenState();
    if (state.input.state === "ready" && before !== "ready" && state.mode === "control") {
        const el = $("screenState");
        el.hidden = false;
        el.className = "screen-state ok";
        $("screenStateText").textContent = t("controlReady");
        $("screenStateBtn").hidden = true;
        clearTimeout(readyTimer);
        readyTimer = setTimeout(updateScreenState, 1500);
    }
}

function updateScreenState() {
    const el = $("screenState");
    const input = state.input || {state: "loading", error: ""};
    let kind = "";
    let text = "";
    let ask = false;

    clearTimeout(readyTimer);
    if (state.status !== "active" || !state.perms.view) kind = "";
    else if (!state.frameW) {kind = "loading"; text = t("screenLoading");}
    else if (state.mode === "control" && input.state === "loading") {kind = "loading"; text = t("controlLoading");}
    else if (state.mode === "control" && input.state === "paused") {
        // Paused by the focus of the host panel: the viewer may ask its control back (granted after 1 min unless refused)
        const left = input.until ? Math.max(0, Math.ceil((input.until - performance.now()) / 1000)) : 0;
        kind = "warn";
        text = left ? t("focusWait").replace("{n}", left) : t("controlPaused") + (input.asked ? " · " + t("focusOther") : "");
        ask = !left && !input.asked && input.canAsk;
        $("screenStateBtn").textContent = t("focusAsk").replace("{d}", input.delay);
        if (left) readyTimer = setTimeout(updateScreenState, 1000); // countdown
    }
    else if (state.mode === "control" && input.state === "none") {kind = "warn"; text = t("controlNone") + (input.error ? ": " + input.error : "");}
    el.hidden = !kind;
    el.className = "screen-state " + kind;
    $("screenStateText").textContent = text;
    $("screenStateBtn").hidden = !ask;
}

$("screenStateBtn").addEventListener("click", () => sendJson({t: "focus_request"}));

function setMode(mode, send) {
    if (mode === "control" && !state.perms.control) {
        toast(t("controlDenied"));
        return;
    }
    if (mode !== "control") releaseAll();
    state.mode = mode;
    if (typeof updateScreenState === "function" && state.status === "active") updateScreenState();
    $("modeView").classList.toggle("on", mode === "view");
    $("modeControl").classList.toggle("on", mode === "control");
    $("screenPane").classList.toggle("control", mode === "control");
    if (send) sendJson({t: "mode", mode: mode});
    applyCursor();
    placeCursor();
}

$("modeView").addEventListener("click", () => setMode("view", true));
$("modeControl").addEventListener("click", () => setMode("control", true));

/* Resolution asked: the chosen one (never above the host), and in fit mode no more than the pixels the screen of this
 * device shows of it: a 4K host on a phone gets about the phone resolution, a pinch zoom asks more (the zoomed part,
 * the only one sent, in more detail); steps of x1.25 so that a pinch does not ask a new resolution at every move
*/
function displayScale(chosen) {
    if (!$("viewport").classList.contains("fit") || !state.hostW) return chosen;
    const box = drawnBox(); // the frame as drawn (letterboxed inside the canvas element, zoom included)
    if (!box) return chosen;
    const shown = state.frameW * box.ratio * (window.devicePixelRatio || 1) / state.hostW;
    if (!(shown > 0)) return chosen;
    const step = Math.min(1, Math.pow(1.25, Math.ceil(Math.log(shown) / Math.log(1.25))));
    return Math.min(chosen, Math.max(0.1, step));
}

let qualitySent = "";

function sendQuality() {
    const quality = parseInt($("qualityInput").value, 10);
    const fps = parseInt($("fpsSelect").value, 10);
    const height = parseInt($("resSelect").value, 10) || 0;
    // Scale of the captured screen of the host (never above its own resolution)
    const chosen = height > 0 && state.hostH > 0 ? Math.min(1, height / state.hostH) : 1;
    const scale = Math.round(displayScale(chosen) * 1000) / 1000;
    save("quality", String(quality));
    save("fps", String(fps));
    save("res", String(height));
    const msg = JSON.stringify({t: "quality", quality: quality, scale: scale, fps: fps});
    if (msg === qualitySent && state.status === "active") return;
    qualitySent = msg;
    sendJson({t: "quality", quality: quality, scale: scale, fps: fps});
}

/* Part of the screen shown (pinch zoom, 1:1 larger than the window): only its tiles are sent, the rest once shown;
 * sent once the view settles (a pinch / pan moves it at every frame)
*/
let viewSent = {x: 0, y: 0, w: 1, h: 1};
let viewTimer = 0;

// Shares of the frame seen through the viewport: the frame as drawn (object-fit letterboxes it inside the canvas
// element in fit mode, the zoom scales both), never the element box
function visibleView() {
    const box = drawnBox();
    const vp = $("viewport").getBoundingClientRect();
    const full = {x: 0, y: 0, w: 1, h: 1};
    if (!box) return full;
    const r = {left: box.left, top: box.top, width: state.frameW * box.ratio, height: state.frameH * box.ratio};
    r.right = r.left + r.width;
    r.bottom = r.top + r.height;
    if (!(r.width > 0) || !(r.height > 0)) return full;
    const left = Math.max(r.left, vp.left);
    const top = Math.max(r.top, vp.top);
    const right = Math.min(r.right, vp.right);
    const bottom = Math.min(r.bottom, vp.bottom);
    if (right <= left || bottom <= top) return full;
    return {x: (left - r.left) / r.width, y: (top - r.top) / r.height, w: (right - left) / r.width, h: (bottom - top) / r.height};
}

function sendView() {
    if (state.status !== "active") return;
    const v = visibleView();
    const moved = Math.abs(v.x - viewSent.x) + Math.abs(v.y - viewSent.y) + Math.abs(v.w - viewSent.w) + Math.abs(v.h - viewSent.h);
    if (moved > 0.01 || (v.w >= 0.999 && v.h >= 0.999) !== (viewSent.w >= 0.999 && viewSent.h >= 0.999)) {
        viewSent = v;
        const r = (n) => Math.round(n * 10000) / 10000;
        sendJson({t: "view", x: r(v.x), y: r(v.y), w: r(v.w), h: r(v.h)});
    }
    sendQuality(); // the zoom may ask another resolution
}

function scheduleView() {
    clearTimeout(viewTimer);
    viewTimer = setTimeout(sendView, 200);
}

$("qualityInput").addEventListener("change", sendQuality);
$("fpsSelect").addEventListener("change", sendQuality);
$("resSelect").addEventListener("change", sendQuality);

// Resolution of the frames received, next to the quality
function showResolution() {
    $("resNow").textContent = state.frameW ? state.frameH + "p" : "-";
    $("resNow").title = state.frameW ? state.frameW + "×" + state.frameH : "";
}

// Stats + ping every second
setInterval(() => {
    if (state.status === "active") sendJson({t: "ping", ts: performance.now()});
    if (state.status === "active" && bridge.active && state.latency >= 0) bridgeSend({t: "rtt", ms: state.latency}); // pace of its nacks
    $("statLatency").textContent = (state.latency >= 0 ? state.latency : "--") + " ms";
    $("statFps").textContent = state.frames + " fps";
    $("statKbps").textContent = Math.round(state.bytes * 8 / 1000) + " kb/s";
    state.frames = 0;
    state.bytes = 0;
}, 1000);

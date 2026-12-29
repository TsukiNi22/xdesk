/* xdesk web client: state and theme */
"use strict";

// ---------------------------------------------------------------- //
// State

const state = {
    status: "idle",
    info: null, // /api/info
    ws: null,
    serverNonce: null,
    clientNonce: null,
    method: "",
    secret: null, // device secret used for this auth
    perms: {view: false, control: false, terminal: false, clipboard: false},
    mode: "view",
    frameW: 0,
    frameH: 0,
    drawQueue: Promise.resolve(),
    drawing: 0, // frames received, not drawn yet
    paused: false, // video stream paused (terminal tab, hidden page)
    frames: 0,
    bytes: 0,
    latency: -1,
    closedByUs: false,
    gotBye: false,
    retry: 0, // tries since the connection was lost (0 = not lost)
    retryTimer: 0,
    seen: 0, // last message of the host (ms): a long silence is a dead link
    terms: new Map(), // id -> {term, fit, el, tab, exited}
    activeTab: "screen",
    pressed: new Set(), // key codes down (released on blur)
    buttons: new Set(), // mouse buttons down
    session: "", // id given in the welcome
    lanes: [], // index -> extra websocket of the video (0 = the main one, never stored)
    laneOffer: null, // {token, max} of the welcome
    laneWanted: 1, // sockets the host asked for
    laneRetries: 0,
    tileIds: new Uint32Array(0), // frame id that drew each tile
    tileCols: 0,
    sizeId: 0, // frame that set the current size (an older one of another size is dropped)
};

// Android app: its own udp socket (same encrypted protocol as the native viewers), frames handed over a message port
const bridge = {port: null, active: false, waited: false};

function setStatus(status) {
    state.status = status;
    const el = $("status");
    el.dataset.state = status;
    const table = (I18N[lang] || {}).states || EN_STATES;
    el.textContent = table[status] || status;
}

function showView(name) {
    for (const v of ["connectView", "waitView", "sessionView"]) $(v).hidden = v !== name;
}

function getDevice() {
    try {
        const d = JSON.parse(load("device") || "null");
        if (d && d.id && d.secret) return d;
    } catch (e) { /* corrupted: ignored */ }
    return null;
}

// ---------------------------------------------------------------- //
// Theme

// auto (follows the system) -> light -> dark -> auto
const THEME_NEXT = {auto: "light", light: "dark", dark: "auto"};
const THEME_LABEL = {auto: "Theme: auto (follows the system)", light: "Theme: light", dark: "Theme: dark"};

function applyTheme(theme) {
    const choice = (theme === "light" || theme === "dark") ? theme : "auto";
    if (choice === "auto") delete document.documentElement.dataset.theme;
    else document.documentElement.dataset.theme = choice;
    document.documentElement.dataset.choice = choice;
    setTip($("themeBtn"), THEME_LABEL[choice]);
}

$("themeBtn").addEventListener("click", () => {
    const next = THEME_NEXT[document.documentElement.dataset.choice || "auto"];
    applyTheme(next);
    save("theme", next);
});

$("langBtn").addEventListener("click", () => {
    lang = lang === "fr" ? "en" : "fr";
    save("lang", lang);
    applyLanguage();
});

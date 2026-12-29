/* xdesk web client: special keys and text line */
"use strict";

// ---------------------------------------------------------------- //
// Special keys (phones and tablets, or asked with the keys button)
//  a modifier: one tap = the next key only, a second tap = locked, one more = off

const MODIFIERS = {ctrl: "ControlLeft", alt: "AltLeft", shift: "ShiftLeft", meta: "MetaLeft"};
const mods = {ctrl: 0, alt: 0, shift: 0, meta: 0}; // 0 off, 1 next key, 2 locked
const modTaps = {};
const repeat = {timer: 0, interval: 0, fired: false};
const KBD_ICON = '<svg viewBox="0 0 24 24" aria-hidden="true"><rect x="2.5" y="6" width="19" height="12" rx="2" fill="none" stroke="currentColor" stroke-width="2"/><path d="M6 10h1M10 10h1M14 10h1M18 10h0M7 14h10" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>';
const MAIN_KEYS = [
    {act: "input", screen: true},
    {act: "kbd", html: KBD_ICON, title: "keyboard"},
    {code: "Escape", label: "Esc"},
    {code: "Tab", label: "Tab"},
    {mod: "ctrl", label: "Ctrl", gap: true},
    {mod: "alt", label: "Alt"},
    {mod: "shift", label: "Shift"},
    {mod: "meta", label: "Win", press: "MetaLeft"}, // tap = the key at once (menu / activities), hold = sticky for a combination
    {code: "ArrowLeft", label: "←", repeat: true, gap: true},
    {code: "ArrowUp", label: "↑", repeat: true},
    {code: "ArrowDown", label: "↓", repeat: true},
    {code: "ArrowRight", label: "→", repeat: true},
    {code: "Home", label: "Home", gap: true},
    {code: "End", label: "End"},
    {code: "PageUp", label: "PgUp", repeat: true},
    {code: "PageDown", label: "PgDn", repeat: true},
    {code: "Backspace", label: "⌫", repeat: true, gap: true},
    {code: "Delete", label: "Del", repeat: true},
    {code: "Enter", label: "⏎"},
    {act: "fn", label: "Fn", gap: true},
    {act: "paste", label: "paste"},
    {act: "cad", label: "Ctrl+Alt+Del", screen: true},
];
const FN_KEYS = ["F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"].map((f) => ({code: f, label: f}))
    .concat([{code: "Insert", label: "Ins", gap: true}, {code: "PrintScreen", label: "PrtSc", screen: true}]);
// Terminal bytes: letter = CSI / SS3 final byte (cursor keys, F1-F4), else the whole sequence
const TERM_KEYS = {
    ArrowUp: "A", ArrowDown: "B", ArrowRight: "C", ArrowLeft: "D", Home: "H", End: "F", F1: "P", F2: "Q", F3: "R", F4: "S",
    Escape: "\x1b", Tab: "\t", Enter: "\r", Backspace: "\x7f", Insert: "\x1b[2~", Delete: "\x1b[3~", PageUp: "\x1b[5~", PageDown: "\x1b[6~",
    F5: "\x1b[15~", F6: "\x1b[17~", F7: "\x1b[18~", F8: "\x1b[19~", F9: "\x1b[20~", F10: "\x1b[21~", F11: "\x1b[23~", F12: "\x1b[24~",
};
const CHAR_CODES = {" ": "Space", "-": "Minus", "=": "Equal", "[": "BracketLeft", "]": "BracketRight", ";": "Semicolon", "'": "Quote", ",": "Comma", ".": "Period", "/": "Slash", "\\": "Backslash", "`": "Backquote"};

function activeTerm() {
    return state.activeTab.startsWith("term") ? state.terms.get(parseInt(state.activeTab.slice(4), 10)) : null;
}

function ensureControl() {
    if (canControl()) return true;
    if (!state.perms.control) {toast(t("controlDenied")); return false;}
    setMode("control", true);
    return canControl();
}

function termSequence(code, tm) {
    const seq = TERM_KEYS[code];
    const m = 1 + (mods.shift ? 1 : 0) + (mods.alt ? 2 : 0) + (mods.ctrl ? 4 : 0);
    if (!seq) return "";
    if (seq.length === 1 && /[A-DHFP-S]/.test(seq)) {
        if (m > 1) return "\x1b[1;" + m + seq;
        const app = /[A-DHF]/.test(seq) && tm.term.modes && tm.term.modes.applicationCursorKeysMode;
        return (app || /[P-S]/.test(seq) ? "\x1bO" : "\x1b[") + seq;
    }
    if (seq.endsWith("~") && m > 1) return seq.slice(0, -1) + ";" + m + "~";
    if (code === "Tab" && mods.shift) return "\x1b[Z";
    if (code === "Backspace" && mods.ctrl) return (mods.alt ? "\x1b" : "") + "\x08";
    return (mods.alt ? "\x1b" : "") + seq;
}

function sendTermBytes(tm, text) {
    if (!text || tm.exited) return false;
    return sendBin(concat(new Uint8Array([BIN.TermData, tm.id]), new TextEncoder().encode(text)));
}

// A key with the modifiers that are on (the screen: key events, a terminal: its bytes)
function pressKey(code) {
    if (state.activeTab === "screen") {
        if (!ensureControl()) return;
        const held = Object.keys(mods).filter((name) => mods[name]).map((name) => MODIFIERS[name]);
        for (const m of held) sendKey(m, true);
        sendKey(code, true);
        sendKey(code, false);
        for (const m of held.reverse()) sendKey(m, false);
    } else {
        const tm = activeTerm();
        if (tm) sendTermBytes(tm, termSequence(code, tm));
    }
    releaseOneShot();
}

function sendCad() {
    if (!ensureControl()) return;
    sendKey("ControlLeft", true);
    sendKey("AltLeft", true);
    sendKey("Delete", true);
    sendKey("Delete", false);
    sendKey("AltLeft", false);
    sendKey("ControlLeft", false);
}

function tapModifier(name) {
    const now = performance.now();
    if (mods[name] === 1 && now - (modTaps[name] || 0) < 400) mods[name] = 2;
    else mods[name] = mods[name] ? 0 : 1;
    modTaps[name] = now;
    renderMods();
}

function releaseOneShot() {
    let changed = false;
    for (const name of Object.keys(mods)) if (mods[name] === 1) {mods[name] = 0; changed = true;}
    if (changed) renderMods();
}

function renderMods() {
    for (const b of document.querySelectorAll("#keybar .key[data-mod]")) {
        b.classList.toggle("on", mods[b.dataset.mod] === 1);
        b.classList.toggle("lock", mods[b.dataset.mod] === 2);
        b.setAttribute("aria-pressed", String(mods[b.dataset.mod] > 0));
    }
}

// Soft keyboard text while ctrl / alt / win is on: sent as the key (ctrl+c, alt+f...)
function typedWithMods(text) {
    if (!(mods.ctrl || mods.alt || mods.meta) || Array.from(text).length !== 1) return false;
    const code = /^[a-z]$/i.test(text) ? "Key" + text.toUpperCase() : (/^[0-9]$/.test(text) ? "Digit" + text : (CHAR_CODES[text] || ""));
    if (!code) return false;
    pressKey(code);
    return true;
}

// Same for a terminal: control characters, alt = escape first
function termWithMods(data) {
    if (!(mods.ctrl || mods.alt) || Array.from(data).length !== 1) return data;
    let out = data;
    if (mods.ctrl) {
        const c = data.toUpperCase().charCodeAt(0);
        if (data === " ") out = "\x00";
        else if (data === "?") out = "\x7f";
        else if (c >= 64 && c <= 95) out = String.fromCharCode(c - 64);
    }
    if (mods.alt) out = "\x1b" + out;
    releaseOneShot();
    return out;
}

function toggleKeyboard() {
    if (state.activeTab === "screen") {
        if (document.activeElement === kbdInput) {kbdInput.blur(); return;}
        if (!ensureControl()) return;
        kbdInput.value = "";
        kbdInput.focus();
        return;
    }
    const tm = activeTerm();
    if (!tm) return;
    const area = tm.el.querySelector("textarea");
    if (document.activeElement === kbdInput || (area && document.activeElement === area)) document.activeElement.blur();
    else if (touchMode) kbdInput.focus({preventScroll: true});
    else tm.term.focus();
}

function toggleInput() {
    save("touch", touchInput() === "trackpad" ? "direct" : "trackpad");
    pad.x = -1;
    if (touchInput() === "trackpad") padStart();
    renderKeys();
    placeCursor();
    toast(t(touchInput() === "trackpad" ? "helpTrackpad" : "helpDirect"), 7000);
}

async function pasteClipboard() {
    let text = "";
    try {
        text = await navigator.clipboard.readText();
    } catch (e) {
        text = window.prompt(t("pastePrompt"), "") || ""; // clipboard refused (permission, app): typed or pasted by hand
    }
    if (!text) return;
    if (state.activeTab === "screen") {
        if (ensureControl()) sendText(text);
        return;
    }
    const tm = activeTerm();
    if (tm && !tm.exited) tm.term.paste(text); // bracketed when the program asked for it
}

function keyButton(k) {
    const b = document.createElement("button");
    b.type = "button";
    b.className = "key" + (k.gap ? " gap" : "");
    if (k.code) b.dataset.code = k.code;
    if (k.mod) {b.dataset.mod = k.mod; b.setAttribute("aria-pressed", "false");}
    if (k.press) b.dataset.press = k.press;
    if (k.act) b.dataset.act = k.act;
    if (k.repeat) b.dataset.repeat = "1";
    if (k.screen) b.dataset.screen = "1";
    if (k.html) b.innerHTML = k.html;
    else b.textContent = k.label || "";
    if (k.title) b.dataset.title = k.title;
    return b;
}

function renderKeys() {
    const screen = state.activeTab === "screen";
    for (const b of document.querySelectorAll("#keybar .key")) {
        if (b.dataset.screen) b.hidden = !screen;
        if (b.dataset.act === "input") b.textContent = t(touchInput() === "trackpad" ? "trackpad" : "direct");
        if (b.dataset.act === "paste") b.textContent = t("paste");
        if (b.dataset.act === "fn") b.classList.toggle("on", !$("keysFn").hidden);
        if (b.dataset.title) setTip(b, t(b.dataset.title));
    }
    renderMods();
}

function keysWanted() {
    const v = load("keys");
    return v === null ? touchMode || window.matchMedia("(pointer: coarse)").matches : v === "1";
}

function updateKeybar() {
    const want = keysWanted();
    const show = want && state.status === "active" && (state.activeTab !== "screen" || state.perms.control);
    $("keysBtn").classList.toggle("on", want);
    $("keysBtn").setAttribute("aria-pressed", String(want));
    if ($("keybar").hidden === !show) {renderKeys(); return;}
    $("keybar").hidden = !show;
    renderKeys();
    requestAnimationFrame(() => {layoutCanvas(); fitActiveTerm();});
}

function activate(b) {
    const d = b.dataset;
    if (d.press && mods[d.mod]) {mods[d.mod] = 0; renderMods();} // sticky (held before): a tap turns it off
    else if (d.press) pressKey(d.press); // a tap sends the key itself (with the other sticky modifiers)
    else if (d.mod) tapModifier(d.mod);
    else if (d.code) pressKey(d.code);
    else if (d.act === "fn") {$("keysFn").hidden = !$("keysFn").hidden; renderKeys(); requestAnimationFrame(() => {layoutCanvas(); fitActiveTerm();});}
    else if (d.act === "kbd") toggleKeyboard();
    else if (d.act === "input") toggleInput();
    else if (d.act === "cad") sendCad();
    else if (d.act === "paste") pasteClipboard();
    else if (d.act === "send") sendLine();
}

/* Text line above the keys (like Chrome Remote Desktop): the text is sent as it is (nothing added at its end),
 * Send with an empty line sends Enter alone; the erase key next to it sends Backspace (held: repeats)
*/
const lineInput = $("lineInput");

/* A line sent is kept until the computer confirms it: a ping follows it, its pong comes back once everything before it
 * was handled. The connection lost in between: the text is back in the field, never lost silently
*/
let sentLines = []; // {ts, text}

function confirmLines(ts) {
    sentLines = sentLines.filter((line) => line.ts > ts);
}

function restoreLines() {
    if (!sentLines.length) return;
    lineInput.value = sentLines.map((line) => line.text).join("") + lineInput.value;
    sentLines = [];
    toast(t("lineNotConfirmed"), 6000);
}

function sendLine() {
    const text = lineInput.value;
    if (!text) {pressKey("Enter"); return;}
    let sent = false;
    if (state.activeTab === "screen") {
        if (!ensureControl()) return;
        sent = sendText(text);
    } else {
        const tm = activeTerm();
        if (!tm || tm.exited) return;
        sent = sendTermBytes(tm, text);
    }
    if (!sent) {toast(t("lineNotSent"), 6000); return;} // the text stays in the field
    const ts = performance.now();
    sentLines.push({ts: ts, text: text});
    sendJson({t: "ping", ts: ts});
    releaseOneShot();
    lineInput.value = "";
}

$("textLine").addEventListener("submit", (e) => {e.preventDefault(); sendLine();});

function stopRepeat() {
    clearTimeout(repeat.timer);
    clearInterval(repeat.interval);
}

for (const k of MAIN_KEYS) $("keysMain").appendChild(keyButton(k));
for (const k of FN_KEYS) $("keysFn").appendChild(keyButton(k));

// The focus (and the soft keyboard) stays where it is: the keys never take it
$("keybar").addEventListener("mousedown", (e) => {if (e.target.closest(".key")) e.preventDefault();});
$("keybar").addEventListener("click", (e) => {
    const b = e.target.closest(".key");
    if (!b) return;
    if (repeat.fired) {repeat.fired = false; return;} // held: already sent
    activate(b);
});
// Held arrows / erase keys repeat (a slide of the row cancels it)
$("keybar").addEventListener("pointerdown", (e) => {
    const b = e.target.closest(".key");
    stopRepeat();
    repeat.fired = false;
    if (b && b.dataset.press) {
        // Held: sticky for the next key (win + e...), a second hold locks it
        repeat.timer = setTimeout(() => {
            repeat.fired = true;
            if (mods[b.dataset.mod] === 1) mods[b.dataset.mod] = 2;
            else mods[b.dataset.mod] = mods[b.dataset.mod] ? 0 : 1;
            renderMods();
            if (navigator.vibrate) navigator.vibrate(15);
        }, LONG_PRESS);
        return;
    }
    if (!b || !b.dataset.repeat) return;
    repeat.timer = setTimeout(() => {
        repeat.fired = true;
        activate(b);
        repeat.interval = setInterval(() => activate(b), 60);
    }, 450);
});
for (const name of ["pointerup", "pointercancel", "pointerleave"]) $("keybar").addEventListener(name, stopRepeat);

$("keysBtn").addEventListener("click", () => {
    save("keys", keysWanted() ? "0" : "1");
    updateKeybar();
});

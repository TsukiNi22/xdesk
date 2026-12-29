/* xdesk web client: keyboard and soft keyboard */
"use strict";

// ---------------------------------------------------------------- //
// Keyboard

const kbdInput = $("kbdInput");

/* Keyboard focus:
 *  the screen (or nothing) focused while controlling: every key goes to the remote computer, Tab included
 *  Ctrl+Alt+Shift (left Alt): the keys come back to the page (focus on the tabs), Tab / arrows / Enter then move in it
 *  any other control focused (buttons, menus, fields, special keys): its keys stay on the page
*/
const MOD_CODES = ["ControlLeft", "ControlRight", "ShiftLeft", "ShiftRight", "AltLeft"];
const heldMods = new Set();
let focusHint = false; // the shortcut said once per session

function uiFocused() {
    const el = document.activeElement;
    return !!el && el !== document.body && el !== canvas && el !== kbdInput && el !== document.documentElement;
}

function firstControl() {
    return document.querySelector("#tabs .tab.active") || document.querySelector("#tabs .tab");
}

window.addEventListener("keydown", (e) => {
    if (MOD_CODES.includes(e.code)) heldMods.add(e.code);
    if (!e.ctrlKey || !e.altKey || !e.shiftKey || !MOD_CODES.includes(e.code) || !heldMods.has("AltLeft") || state.status !== "active") return;
    if (!document.activeElement || (document.activeElement !== canvas && document.activeElement !== document.body && !document.activeElement.closest(".term"))) return;
    e.preventDefault();
    e.stopImmediatePropagation(); // not for the terminal either
    releaseAll();
    heldMods.clear();
    const el = firstControl();
    if (el) el.focus();
    toast(t("focusBack"), 4000);
}, true);
window.addEventListener("keyup", (e) => heldMods.delete(e.code), true);
window.addEventListener("blur", () => heldMods.clear());

canvas.addEventListener("focus", () => {
    if (focusHint || !canControl() || touchMode) return;
    focusHint = true;
    if (!noTips) toast(t("focusScreen"), 5000); // a touch screen has no such keys
});

window.addEventListener("keydown", (e) => {
    if (!canControl() || e.target === kbdInput || e.target === $("lineInput")) return;
    if (uiFocused()) return;
    if (!e.code) return; // soft keyboards: handled by the hidden input
    if (pasteShortcut(e)) return; // the paste event of the browser carries the text, the keys follow it
    e.preventDefault();
    sendKey(e.code, true);
});

window.addEventListener("keyup", (e) => {
    if (!canControl() || e.target === kbdInput || e.target === $("lineInput")) return;
    if (!e.code || !state.pressed.has(e.code)) return;
    e.preventDefault();
    sendKey(e.code, false);
});

window.addEventListener("blur", () => {releaseAll(); pointerLeave();});
document.addEventListener("visibilitychange", () => {
    if (document.hidden) releaseAll();
    syncPause();
});

// No video while it cannot be seen (terminal tab, hidden page): the terminal bytes never wait behind frames
function syncPause() {
    const paused = document.hidden || state.activeTab !== "screen";
    if (paused === state.paused) return;
    state.paused = paused;
    if (paused) pointerLeave();
    sendJson({t: "pause", paused: paused});
}

$("cadBtn").addEventListener("click", sendCad);

// On-screen keyboard: a hidden input opens the soft keyboard, its text is sent as Text messages
$("kbdBtn").addEventListener("click", toggleKeyboard);

/* Soft keyboard: the input keeps what was typed and only the difference with what the host already got is sent
 * (prediction, autocorrection, a suggestion tapped: the keyboard rewrites its word, the host gets the backspaces and
 * the new letters, never the whole text again); the screen gets text / keys, a terminal its bytes
*/
const KBD_KEEP = 200; // characters kept before the input is emptied (between two words)
let kbdSent = ""; // what the host has of the input text
let kbdComposing = false;

// Where the typed text goes: "screen", the active terminal, or nowhere
function kbdTarget() {
    if (state.activeTab === "screen") return canControl() ? "screen" : null;
    const tm = activeTerm();
    return tm && !tm.exited ? tm : null;
}

function kbdReset() {
    kbdInput.value = "";
    kbdSent = "";
}

function kbdBackspaces(target, n) {
    if (n <= 0) return;
    if (target !== "screen") {sendTermBytes(target, "\x7f".repeat(n)); return;}
    for (let i = 0; i < n; ++i) {sendKey("Backspace", true); sendKey("Backspace", false);}
}

function kbdText(target, text) {
    if (!text) return;
    if (target !== "screen") {sendTermBytes(target, termWithMods(text)); return;}
    if (!typedWithMods(text)) {sendText(text); releaseOneShot();}
}

function kbdSync() {
    const target = kbdTarget();
    const value = kbdInput.value;
    if (!target) {kbdSent = value; return;}
    if (value === kbdSent) return;
    const before = Array.from(kbdSent);
    const now = Array.from(value);
    let same = 0;
    while (same < before.length && same < now.length && before[same] === now[same]) ++same;
    kbdSent = value;
    kbdBackspaces(target, before.length - same);
    kbdText(target, now.slice(same).join(""));
    if (!kbdComposing && now.length > KBD_KEEP && value.endsWith(" ")) kbdReset();
}

kbdInput.addEventListener("beforeinput", (e) => {
    const target = kbdTarget();
    if (!target) return;
    // Nothing left in the input: the deletion is for the text typed before (the host side)
    if ((e.inputType === "deleteContentBackward" || e.inputType === "deleteWordBackward") && !kbdInput.value) {e.preventDefault(); kbdBackspaces(target, 1);}
    else if (e.inputType === "insertLineBreak" || e.inputType === "insertParagraph") {e.preventDefault(); pressKey("Enter"); kbdReset();}
});

kbdInput.addEventListener("input", kbdSync); // composing too: every letter reaches the host at once
kbdInput.addEventListener("compositionstart", () => {kbdComposing = true;});
kbdInput.addEventListener("compositionend", () => {kbdComposing = false; kbdSync();});
kbdInput.addEventListener("focus", kbdReset);
kbdInput.addEventListener("blur", kbdReset);

kbdInput.addEventListener("keydown", (e) => {
    const target = kbdTarget();
    if (!target || e.isComposing || e.keyCode === 229) return; // soft keyboard: the input events carry it
    // Hardware keys while the hidden input has the focus (a keyboard plugged in the phone)
    const special = ["Enter", "Escape", "Tab", "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "Home", "End", "PageUp", "PageDown", "Delete", "Insert"];
    if (e.key === "Backspace" && !kbdInput.value) {e.preventDefault(); kbdBackspaces(target, 1); return;}
    if ((e.ctrlKey || e.altKey || e.metaKey) && e.key.length === 1) {
        e.preventDefault();
        const saved = Object.assign({}, mods);
        if (e.ctrlKey) mods.ctrl = 1;
        if (e.altKey) mods.alt = 1;
        if (e.metaKey) mods.meta = 1;
        if (target === "screen") typedWithMods(e.key.toLowerCase()) || pressKey(e.code);
        else sendTermBytes(target, termWithMods(e.key));
        Object.assign(mods, saved);
        renderMods();
        return;
    }
    if (!special.includes(e.key)) return;
    e.preventDefault();
    pressKey(e.code || e.key);
    kbdReset(); // the keyboard's word is no longer before the remote caret
});

/* xdesk web client: encoding of the input messages */
"use strict";

// ---------------------------------------------------------------- //
// Input encoding

function canControl() {
    return state.status === "active" && state.mode === "control" && state.perms.control && state.activeTab === "screen";
}

function toFrame(clientX, clientY) {
    const box = drawnBox();
    if (!box) return null;
    const x = Math.round((clientX - box.left) / box.ratio);
    const y = Math.round((clientY - box.top) / box.ratio);
    return {x: Math.max(0, Math.min(state.frameW - 1, x)), y: Math.max(0, Math.min(state.frameH - 1, y))};
}

/* The pointer of the host stays where it was left: the item under it keeps its tooltip for ever. Told once the mouse
 * leaves the screen (or the finger is lifted for a while in direct touch), the host parks its pointer
*/
const TOUCH_LEAVE = 5000; // ms after the last finger (direct touch)
let pointerIn = false;
let touchLeave = 0;

function pointerLeave() {
    clearTimeout(touchLeave);
    if (!pointerIn || state.buttons.size || state.status !== "active") return;
    pointerIn = false;
    sendJson({t: "pointer_leave"});
}

function sendMove(p) {
    clearTimeout(touchLeave);
    pointerIn = true;
    const m = new Uint8Array(5);
    const v = new DataView(m.buffer);
    m[0] = BIN.MouseMove;
    v.setUint16(1, p.x);
    v.setUint16(3, p.y);
    sendBin(m);
}

function sendButton(button, down) {
    if (down) state.buttons.add(button);
    else state.buttons.delete(button);
    sendBin(new Uint8Array([BIN.MouseButton, button, down ? 1 : 0]));
}

function sendWheel(dx, dy) {
    const m = new Uint8Array(5);
    const v = new DataView(m.buffer);
    m[0] = BIN.MouseWheel;
    v.setInt16(1, Math.max(-32768, Math.min(32767, Math.round(dx))));
    v.setInt16(3, Math.max(-32768, Math.min(32767, Math.round(dy))));
    sendBin(m);
}

function sendKey(code, down) {
    if (!code || code.length > 64) return;
    if (down) state.pressed.add(code);
    else state.pressed.delete(code);
    const bytes = new TextEncoder().encode(code);
    sendBin(concat(new Uint8Array([BIN.Key, down ? 1 : 0, bytes.length]), bytes));
}

const TEXT_CHUNK = 1024; // characters of one Text message
const TEXT_TOTAL = 16384; // characters of a whole text (more would type for minutes)

function sendText(text) {
    // In pieces: the host types 4096 characters of a message at most (Array.from: never in the middle of an emoji)
    const chars = Array.from(text || "");
    let sent = chars.length > 0;
    const total = Math.min(chars.length, TEXT_TOTAL);
    if (chars.length > TEXT_TOTAL) toast(t("textCut"), 6000);
    for (let i = 0, end = 0; i < total; i = end) {
        end = Math.min(i + TEXT_CHUNK, total);
        if (end < total && chars[end - 1] === "\r" && chars[end] === "\n") end--; // "\r\n" cut in two = two Enters
        sent = sendBin(concat(new Uint8Array([BIN.Text]), new TextEncoder().encode(chars.slice(i, end).join("")))) && sent;
    }
    return sent;
}

function releaseAll() {
    for (const code of Array.from(state.pressed)) sendKey(code, false);
    for (const b of Array.from(state.buttons)) sendButton(b, false);
}

// DOM button -> protocol button (0 left, 1 middle, 2 right, 3 back, 4 forward): the same numbers
function mapButton(b) {return b >= 0 && b <= 4 ? b : -1;}

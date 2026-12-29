/* xdesk web client: shared clipboard */
"use strict";

// ---------------------------------------------------------------- //
// Shared clipboard (the clipboard right of the host)
//  auto (default, can be turned off): a copy on the computer lands in this clipboard, a copy here lands on the computer
//  (read when the page gets the focus back, at a Ctrl+V on the screen, or by the app); the buttons force one way

const CLIP_MAX = 1048576; // characters (the computer refuses more)
const clip = {auto: load("clipAuto") !== "0", shared: "", waiting: null, pasteTimer: 0};

function clipAllowed() {return state.status === "active" && !!state.perms.clipboard;}

function syncClip() {
    $("clipAuto").checked = clip.auto;
    if (state.status === "active") sendJson({t: "clip_sync", on: clip.auto && !!state.perms.clipboard});
}

// The clipboard of this device: the app (android clipboard) or the browser (asks its permission)
async function writeLocal(text) {
    if (bridge.port) {bridgeSend({t: "clip_set", text: text}); return true;}
    try {
        await navigator.clipboard.writeText(text);
        return true;
    } catch (e) {
        return false;
    }
}

async function readLocal() {
    if (bridge.port) {
        return new Promise((resolve) => {
            clip.waiting = resolve;
            bridgeSend({t: "clip_get"});
            setTimeout(() => {if (clip.waiting === resolve) {clip.waiting = null; resolve(null);}}, 1000);
        });
    }
    try {
        return await navigator.clipboard.readText();
    } catch (e) {
        return null;
    }
}

function sendClip(text) {
    if (!clipAllowed() || !text || text === clip.shared) return false;
    if (text.length > CLIP_MAX) {toast(t("clipTooBig"), 6000); return false;}
    if (!sendJson({t: "clip", text: text})) return false;
    clip.shared = text;
    return true;
}

async function onHostClip(msg) {
    if (typeof msg.text !== "string") return;
    if (!msg.text) {if (msg.asked) toast(t("clipEmpty")); return;}
    clip.shared = msg.text;
    if (!clip.auto && !msg.asked) return;
    const ok = await writeLocal(msg.text);
    if (msg.asked && ok) toast(t("clipGot"));
    else if (msg.asked) window.prompt(t("clipCopyPrompt"), msg.text); // the browser refused: copied by hand
}

function onLocalClip(text) {
    if (clip.auto) sendClip(text);
}

// Back on the page: what was copied meanwhile goes to the computer (only when the browser lets it read without asking)
async function pullLocal() {
    if (!clip.auto || !clipAllowed() || !document.hasFocus()) return;
    if (!bridge.port) {
        try {
            const status = await navigator.permissions.query({name: "clipboard-read"});
            if (status.state !== "granted") return;
        } catch (e) {
            return; // no such permission (firefox, safari): the paste event of Ctrl+V does it
        }
    }
    const text = await readLocal();
    if (text) sendClip(text);
}

window.addEventListener("focus", pullLocal);
document.addEventListener("visibilitychange", () => {if (!document.hidden) pullLocal();});

/* Ctrl+V (Cmd+V) on the screen: the browser gives the text of its paste event (no permission), sent first, then the
 * keys; without a paste event in 150 ms the keys go alone
*/
function pasteShortcut(e) {
    if (!clip.auto || !clipAllowed() || e.code !== "KeyV" || !(e.ctrlKey || e.metaKey) || e.altKey) return false;
    clearTimeout(clip.pasteTimer);
    clip.pasteTimer = setTimeout(() => {clip.pasteTimer = 0; sendKey("KeyV", true); sendKey("KeyV", false);}, 150);
    return true;
}

document.addEventListener("paste", (e) => {
    if (!clip.pasteTimer) return;
    clearTimeout(clip.pasteTimer);
    clip.pasteTimer = 0;
    const text = e.clipboardData ? e.clipboardData.getData("text/plain") : "";
    e.preventDefault();
    if (text) sendClip(text);
    sendKey("KeyV", true);
    sendKey("KeyV", false);
});

$("clipAuto").addEventListener("change", () => {
    clip.auto = $("clipAuto").checked;
    save("clipAuto", clip.auto ? "1" : "0");
    syncClip();
    if (clip.auto) pullLocal();
});
$("clipGetBtn").addEventListener("click", () => {
    if (!clipAllowed()) {toast(t("clipDenied")); return;}
    sendJson({t: "clip_get"});
});
$("clipSendBtn").addEventListener("click", async () => {
    if (!clipAllowed()) {toast(t("clipDenied")); return;}
    let text = await readLocal();
    if (text === null) text = window.prompt(t("pastePrompt"), "") || ""; // the browser refused: pasted by hand
    if (!text) {toast(t("clipEmpty")); return;}
    clip.shared = "";
    if (sendClip(text)) toast(t("clipSent"));
});

/* xdesk web client: extra sockets of the video */
"use strict";

// ---------------------------------------------------------------- //
// Extra sockets of the video (asked by the host while one connection holds the frames back)

function setLanes(n) {
    state.laneWanted = Math.max(1, Math.min(LANE_MAX, n | 0));
    for (let i = 1; i < LANE_MAX; ++i) {
        if (i < state.laneWanted) {
            if (!state.lanes[i]) openLane(i);
        } else if (state.lanes[i]) {
            const ws = state.lanes[i];
            state.lanes[i] = null;
            setTimeout(() => {try {ws.close(1000);} catch (e) { /* closed */ }}, LANE_RETIRE); // its last frames arrive
        }
    }
}

function openLane(index) {
    if (!state.laneOffer || state.status !== "active") return;
    const ws = new WebSocket("wss://" + location.host + "/lane");
    ws.binaryType = "arraybuffer";
    state.lanes[index] = ws;
    ws.onopen = () => ws.send(JSON.stringify({t: "lane", session: state.session, token: state.laneOffer.token, index: index}));
    ws.onmessage = (e) => {
        if (typeof e.data === "string") return;
        const data = new Uint8Array(e.data);
        state.bytes += data.length;
        if (data.length > 0 && data[0] === BIN.Frame) onFrame(data, ws);
        else if (data.length > 0 && data[0] === BIN.Video) onVideo(data, ws);
    };
    ws.onclose = () => {
        if (state.lanes[index] !== ws) return;
        state.lanes[index] = null;
        // Still wanted: again a bit later (a few tries only)
        if (index < state.laneWanted && state.status === "active" && state.laneRetries < 5) {
            state.laneRetries += 1;
            setTimeout(() => {if (!state.lanes[index] && index < state.laneWanted) openLane(index);}, 1000);
        }
    };
}

function closeLanes() {
    const lanes = state.lanes;
    state.lanes = [];
    state.laneWanted = 1;
    for (const ws of lanes)
        if (ws) try {ws.close(1000);} catch (e) { /* closed */ }
}

function bridgeSend(obj) {
    if (bridge.port) bridge.port.postMessage(JSON.stringify(obj));
}

function base64Bytes(text) {
    if (Uint8Array.fromBase64) return Uint8Array.fromBase64(text);
    const bin = atob(text);
    const out = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; ++i)
        out[i] = bin.charCodeAt(i);
    return out;
}

// "F" + base64 frame (acked by the app over udp), "S" + json status
function onBridge(text) {
    if (typeof text !== "string" || text.length < 2) return;
    if (text[0] === "F") {
        const data = base64Bytes(text.slice(1));
        state.bytes += data.length;
        if (state.status === "active" && data[0] === BIN.Frame) onFrame(data, null);
        else if (state.status === "active" && data[0] === BIN.Video) onVideo(data, null);
        return;
    }
    let msg;
    try {msg = JSON.parse(text.slice(1));} catch (e) {return;}
    if (typeof msg.active === "boolean") {
        bridge.active = msg.active;
        if (!msg.active && state.status === "active") sendJson({t: "udp_off"}); // unreachable or silent: the video stays on tcp
    }
    if (msg.gaveUp && state.status === "active") sendJson({t: "refresh"}); // a frame lost for good
    if (typeof msg.clip === "string" && clip.waiting) {const done = clip.waiting; clip.waiting = null; done(msg.clip);}
    if (typeof msg.localClip === "string") onLocalClip(msg.localClip); // copied on the phone (the app sees it while in front)
}

if (IN_APP) {
    window.addEventListener("message", (e) => {
        if (e.data !== "xdesk-udp" || !e.ports || !e.ports[0] || bridge.port) return;
        bridge.port = e.ports[0];
        bridge.port.onmessage = (m) => onBridge(m.data);
    });
}

function onText(text) {
    let msg;
    try {msg = JSON.parse(text);} catch (e) {return;}
    switch (msg.t) {
        case "challenge": onChallenge(msg); break;
        case "pending": setStatus("pending"); showWait(t("pendingTitle"), t("pendingText"), true); break;
        case "welcome": onWelcome(msg); break;
        case "denied": state.retry = 0; state.gotBye = true; closeSocket(); showClosed(t("deniedTitle"), msg.reason || "", false); break;
        case "bye":
            // The host is closing or restarting: tried again like a lost link
            if (msg.again && state.status === "active" && getDevice()) {state.gotBye = true; closeSocket(); restoreLines(); retryLater(); break;}
            state.retry = 0; state.gotBye = true; closeSocket(); showClosed(msg.banned ? t("bannedTitle") : t("closedTitle"), msg.banned ? (msg.reason ? msg.reason + " - " : "") + t("bannedText") : (msg.reason || ""), !!msg.banned); break;
        case "ping": sendJson({t: "pong", ts: msg.ts}); break;
        case "pong": state.latency = Math.max(0, Math.round(performance.now() - msg.ts)); confirmLines(msg.ts); break;
        case "perms": state.perms = Object.assign(state.perms, msg.perms || {}); applyPerms(); syncClip(); break;
        case "screen": state.hostW = msg.w || 0; state.hostH = msg.h || 0; sendQuality(); break; // the frames follow with the size asked
        case "info": toast(msg.text || ""); break;
        case "input": onInputState(msg); break;
        case "lanes": setLanes(msg.n); break;
        case "cursor": onCursorMode(msg.embedded); break;
        case "term_exit": onTermExit(msg.id, msg.code); break;
        case "clip": onHostClip(msg); break;
        default: break;
    }
}

function onBinary(data) {
    state.bytes += data.length;
    if (data.length < 1) return;
    switch (data[0]) {
        case BIN.Frame: onFrame(data, state.ws); break;
        case BIN.Video: onVideo(data, state.ws); break;
        case BIN.Cursor: onCursor(data); break;
        case BIN.CursorShape: onCursorShape(data); break;
        case BIN.TermData: onTermData(data); break;
        case BIN.TermPacked: onTermPacked(data); break;
        default: break;
    }
}

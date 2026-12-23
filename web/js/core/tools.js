/* xdesk web client: tools */
"use strict";

// ---------------------------------------------------------------- //
// Tools

function $(id) {return document.getElementById(id);}

function load(name) {
    try {return localStorage.getItem(STORAGE + "-" + name);} catch (e) {return null;}
}

function save(name, value) {
    try {
        if (value === null || value === undefined) localStorage.removeItem(STORAGE + "-" + name);
        else localStorage.setItem(STORAGE + "-" + name, value);
    } catch (e) { /* private mode: nothing kept */ }
}

function b64encode(bytes) {
    let s = "";
    for (let i = 0; i < bytes.length; ++i) s += String.fromCharCode(bytes[i]);
    return btoa(s);
}

function b64decode(text) {
    const s = atob(text || "");
    const out = new Uint8Array(s.length);
    for (let i = 0; i < s.length; ++i) out[i] = s.charCodeAt(i);
    return out;
}

function hexdecode(text) {
    const clean = (text || "").replace(/[^0-9a-fA-F]/g, "");
    const out = new Uint8Array(clean.length >> 1);
    for (let i = 0; i < out.length; ++i) out[i] = parseInt(clean.substr(i * 2, 2), 16);
    return out;
}

function hexencode(bytes) {
    return Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join("");
}

function concat(...parts) {
    let size = 0;
    for (const p of parts) size += p.length;
    const out = new Uint8Array(size);
    let pos = 0;
    for (const p of parts) {out.set(p, pos); pos += p.length;}
    return out;
}

function randomBytes(size) {
    const out = new Uint8Array(size);
    crypto.getRandomValues(out);
    return out;
}

function equalBytes(a, b) {
    if (a.length !== b.length) return false;
    let diff = 0;
    for (let i = 0; i < a.length; ++i) diff |= a[i] ^ b[i];
    return diff === 0;
}

// Code normalization of the host: upper case, separators removed, O -> 0, I / L -> 1
function normalizeCode(code) {
    return (code || "").toUpperCase().replace(/[\s-]/g, "").replace(/O/g, "0").replace(/[IL]/g, "1");
}

function formatCode(code) {
    const clean = (code || "").toUpperCase().replace(/[^0-9A-Z]/g, "").slice(0, 12);
    return clean.replace(/(.{3})(?=.)/g, "$1-");
}

function guessName() {
    let os = "Device";
    if (/Android/i.test(UA)) os = /Mobile/i.test(UA) ? "Phone - Android" : "Tablet - Android";
    else if (/iPhone/i.test(UA)) os = "Phone - iOS";
    else if (/iPad/i.test(UA)) os = "Tablet - iPadOS";
    else if (/Windows/i.test(UA)) os = "Windows";
    else if (/Mac OS X/i.test(UA)) os = "macOS";
    else if (/CrOS/i.test(UA)) os = "ChromeOS";
    else if (/Linux/i.test(UA)) os = "Linux";
    let browser = "browser";
    if (/Firefox\//.test(UA)) browser = "Firefox";
    else if (/Edg\//.test(UA)) browser = "Edge";
    else if (/Chrome\//.test(UA)) browser = "Chrome";
    else if (/Safari\//.test(UA)) browser = "Safari";
    return os + (IN_APP ? " (apk)" : " - " + browser);
}

function guessOs() {
    const m = UA.match(/Android [\d.]+|Windows NT [\d.]+|Mac OS X [\d_]+|iPhone OS [\d_]+|CrOS|Linux/);
    return m ? m[0].replace(/_/g, ".") : "unknown";
}

let toastTimer = 0;
function toast(text, ms) {
    const el = $("toast");
    el.textContent = text;
    el.hidden = false;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => {el.hidden = true;}, ms || 3200);
}

/* xdesk web client: terminals (xterm.js) */
"use strict";

// ---------------------------------------------------------------- //
// Terminals (xterm.js)

function selectTab(name) {
    state.activeTab = name;
    for (const b of document.querySelectorAll("#tabs .tab[data-tab]")) b.classList.toggle("active", b.dataset.tab === name);
    $("screenPane").hidden = name !== "screen";
    $("termPane").hidden = name === "screen";
    $("screenTools").hidden = name !== "screen";
    if (name !== "screen") releaseAll();
    syncPause();
    for (const [id, tm] of state.terms) tm.el.hidden = "term" + id !== name;
    updateKeybar();
    if (name !== "screen") {
        const tm = state.terms.get(parseInt(name.slice(4), 10));
        if (tm) {fitTerm(tm); tm.term.focus();}
    } else {
        canvas.focus({preventScroll: true});
    }
}

$("tabs").addEventListener("click", (e) => {
    const close = e.target.closest(".close");
    if (close) {
        e.stopPropagation();
        closeTerm(parseInt(close.dataset.id, 10), true);
        return;
    }
    const tab = e.target.closest(".tab[data-tab]");
    if (tab) selectTab(tab.dataset.tab);
});

$("newTermBtn").addEventListener("click", openTerm);

function openTerm() {
    if (!state.perms.terminal) {toast(t("terminalDenied")); return;}
    if (typeof Terminal === "undefined") return;
    // Smallest free id: 1 again once the terminals are closed or after a reconnection
    let id = 1;
    while (id < 255 && state.terms.has(id)) ++id;

    const el = document.createElement("div");
    el.className = "term";
    $("termPane").appendChild(el);
    const term = new Terminal({
        cursorBlink: true,
        // Nerd / powerline fonts first when the device has one (prompt icons), then the system monospace ones
        fontFamily: "'JetBrainsMono Nerd Font', 'MesloLGS NF', 'FiraCode Nerd Font', 'Hack Nerd Font', 'CaskaydiaCove Nerd Font', 'Symbols Nerd Font Mono', ui-monospace, SFMono-Regular, Menlo, Consolas, 'DejaVu Sans Mono', 'Noto Sans Mono', monospace",
        fontSize: window.innerWidth < 600 ? 12 : 14,
        scrollback: 5000,
        allowProposedApi: true, // unicode 11 widths
        customGlyphs: true, // box drawing and block characters drawn by the renderer (no gap, no missing glyph)
        drawBoldTextInBrightColors: true,
        minimumContrastRatio: 1,
        theme: {background: "#0b0d0f", foreground: "#e4e7e9", cursor: "#3ddc97", selectionBackground: "#3ddc9755"},
    });
    const fit = new FitAddon.FitAddon();
    term.loadAddon(fit);
    if (window.Unicode11Addon) {
        term.loadAddon(new Unicode11Addon.Unicode11Addon());
        term.unicode.activeVersion = "11"; // emoji and wide symbols take 2 cells like in the real terminal
    }
    term.open(el);
    // GPU renderer (much faster than the DOM one on big outputs), the DOM one when WebGL is missing or lost
    if (window.WebglAddon) {
        try {
            const webgl = new WebglAddon.WebglAddon();
            webgl.onContextLoss(() => webgl.dispose());
            term.loadAddon(webgl);
        } catch (e) {
            /* DOM renderer */
        }
    }

    // Touch: the soft keyboard types through the hidden input (xterm's own one sends a whole word again when a suggestion is tapped)
    el.addEventListener("pointerdown", (e) => {if (e.pointerType === "touch") markTouch();}, true);
    if (term.textarea) term.textarea.addEventListener("focus", () => {if (touchMode) kbdInput.focus({preventScroll: true});});

    const tab = document.createElement("button");
    tab.type = "button";
    tab.className = "tab";
    tab.dataset.tab = "term" + id;
    tab.textContent = t("terminal") + " " + id + " ";
    const close = document.createElement("span");
    close.className = "close";
    close.dataset.id = String(id);
    close.setAttribute("role", "button");
    close.setAttribute("aria-label", "Close");
    close.textContent = "×";
    tab.appendChild(close);
    $("tabs").insertBefore(tab, $("newTermBtn"));

    const tm = {id: id, term: term, fit: fit, el: el, tab: tab, exited: false, cols: 0, rows: 0};
    state.terms.set(id, tm);
    const encoder = new TextEncoder();
    term.onData((d) => {
        if (tm.exited) return;
        sendBin(concat(new Uint8Array([BIN.TermData, id]), encoder.encode(termWithMods(d))));
    });
    term.onBinary((d) => {
        if (tm.exited) return;
        const bytes = new Uint8Array(d.length);
        for (let i = 0; i < d.length; ++i) bytes[i] = d.charCodeAt(i) & 0xff;
        sendBin(concat(new Uint8Array([BIN.TermData, id]), bytes));
    });
    selectTab("term" + id);
    fitTerm(tm);
    sendJson({t: "term_open", id: id, cols: tm.cols || 80, rows: tm.rows || 24});
    new ResizeObserver(() => fitTerm(tm)).observe(el);
}

function fitTerm(tm) {
    if (tm.el.hidden || !tm.el.clientWidth) return;
    try {tm.fit.fit();} catch (e) {return;}
    if (tm.term.cols !== tm.cols || tm.term.rows !== tm.rows) {
        const first = tm.cols === 0;
        tm.cols = tm.term.cols;
        tm.rows = tm.term.rows;
        if (!first && !tm.exited) sendJson({t: "term_resize", id: tm.id, cols: tm.cols, rows: tm.rows});
    }
}

function fitActiveTerm() {
    if (state.activeTab === "screen") return;
    const tm = state.terms.get(parseInt(state.activeTab.slice(4), 10));
    if (tm) fitTerm(tm);
}

/* Output of a terminal: raw (TermData) or zlib (TermPacked, inflated by the browser): written in the order it came,
 * the raw chunks at once while nothing packed is being inflated before them
*/
function onTermData(data) {
    if (data.length < 2) return;
    const tm = state.terms.get(data[1]);
    if (!tm) return;
    const bytes = data.slice(2);
    if (!tm.inflating) {tm.term.write(bytes); return;}
    tm.queue = tm.queue.then(() => tm.term.write(bytes));
}

// zlib stream inflated, never past its announced size (a host cannot make this page inflate a bomb)
async function inflateBounded(packed, size) {
    const reader = new Blob([packed]).stream().pipeThrough(new DecompressionStream("deflate")).getReader();
    const out = new Uint8Array(size);
    let at = 0;
    for (;;) {
        const {done, value} = await reader.read();
        if (done) break;
        if (at + value.length > size) {reader.cancel().catch(() => {}); return null;}
        out.set(value, at);
        at += value.length;
    }
    return at === size ? out : null;
}

function onTermPacked(data) {
    if (data.length < 6 || !PALETTE) return;
    const tm = state.terms.get(data[1]);
    if (!tm) return;
    const packed = data.slice(6);
    const size = new DataView(data.buffer, data.byteOffset, data.byteLength).getUint32(2);
    if (size > 16 * 1024 * 1024) return;
    tm.inflating = (tm.inflating || 0) + 1;
    tm.queue = (tm.queue || Promise.resolve()).then(() => inflateBounded(packed, size))
        .then((out) => {if (out) tm.term.write(out);}, () => {})
        .finally(() => {tm.inflating -= 1;});
}

function onTermExit(id, code) {
    const tm = state.terms.get(id);
    if (!tm) return;
    tm.exited = true;
    tm.tab.classList.add("exited");
    tm.term.write("\r\n\x1b[2m[" + t("exited") + (code !== undefined ? " (" + code + ")" : "") + "]\x1b[0m\r\n");
}

function closeTerm(id, send) {
    const tm = state.terms.get(id);
    if (!tm) return;
    if (send && !tm.exited) sendJson({t: "term_close", id: id});
    tm.term.dispose();
    tm.el.remove();
    tm.tab.remove();
    state.terms.delete(id);
    if (state.activeTab === "term" + id) selectTab("screen");
}

function destroyTerms() {
    for (const id of Array.from(state.terms.keys())) closeTerm(id, false);
    if (state.activeTab !== "screen") selectTab("screen");
}

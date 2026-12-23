/* xdesk web client: frames and video decoder */
"use strict";

// ---------------------------------------------------------------- //
// Frames

const canvas = $("screen");
const ctx = canvas.getContext("2d", {alpha: false, desynchronized: true});
const cursorEl = $("cursor");
let cursorPos = {x: -1, y: -1, visible: false};

function onFrame(data, via) {
    const view = new DataView(data.buffer, data.byteOffset, data.byteLength);
    if (data.length < 11) return;
    const id = view.getUint32(1);
    const w = view.getUint16(5);
    const h = view.getUint16(7);
    const count = view.getUint16(9);
    const tiles = [];
    let pos = 11;
    for (let i = 0; i < count; ++i) {
        if (pos + 9 > data.length) return;
        const tile = {x: view.getUint16(pos), y: view.getUint16(pos + 2), w: view.getUint16(pos + 4), h: view.getUint16(pos + 6), enc: data[pos + 8]};
        pos += 9;
        if (tile.enc === TILE.Jpeg) {
            if (pos + 4 > data.length) return;
            const len = view.getUint32(pos);
            pos += 4;
            if (pos + len > data.length) return;
            tile.blob = new Blob([data.subarray(pos, pos + len)], {type: "image/jpeg"});
            pos += len;
        } else if (tile.enc === TILE.Palette) {
            // Colors (as RGBA words of an ImageData), then the zlib stream of one index per pixel
            if (pos + 1 > data.length) return;
            const n = data[pos];
            pos += 1;
            if (pos + n * 3 + 4 > data.length) return;
            tile.pal = new Uint32Array(256);
            for (let c = 0; c < n; ++c, pos += 3)
                tile.pal[c] = 0xFF000000 | (data[pos + 2] << 16) | (data[pos + 1] << 8) | data[pos]; // little endian: r g b a in memory
            const len = view.getUint32(pos);
            pos += 4;
            if (pos + len > data.length) return;
            tile.z = data.slice(pos, pos + len);
            pos += len;
        } else if (tile.enc === TILE.Copy) {
            // Scroll: a rectangle of the frame as it was before this message
            if (pos + 4 > data.length) return;
            tile.sx = view.getUint16(pos);
            tile.sy = view.getUint16(pos + 2);
            pos += 4;
        } else if (tile.enc === TILE.Solid) {
            if (pos + 3 > data.length) return;
            tile.color = "rgb(" + data[pos] + "," + data[pos + 1] + "," + data[pos + 2] + ")";
            pos += 3;
        } else {
            return; // unknown encoding: the frame cannot be trusted
        }
        tiles.push(tile);
    }
    // Ack at once while the drawing keeps up (the host encodes the next frame meanwhile), else once drawn; on the
    // socket that brought it (the app acks its udp frames itself)
    const ack = new Uint8Array(5);
    ack[0] = BIN.FrameAck;
    new DataView(ack.buffer).setUint32(1, id);
    const sendAck = () => {if (via && via.readyState === WebSocket.OPEN) via.send(ack);};
    const early = state.drawing < 1;
    if (early) sendAck();
    state.drawing += 1;

    // Decode in parallel, draw in order of arrival; a tile already drawn by a newer frame is kept
    const decoded = Promise.all(tiles.map((tl) => tl.blob ? createImageBitmap(tl.blob).catch(() => null) : (tl.z ? decodePalette(tl).catch(() => null) : null)));
    state.drawQueue = state.drawQueue.then(() => decoded).then((bitmaps) => {
        if (!fitFrame(id, w, h)) bitmaps = [];
        copyTiles(id, tiles, bitmaps.length > 0);
        for (let i = 0; i < tiles.length && bitmaps.length; ++i) {
            const tl = tiles[i];
            if (tl.sx !== undefined) continue;
            const cells = newerCells(id, tl);
            if (tl.color) {
                ctx.fillStyle = tl.color;
                for (const c of cells.kept)
                    ctx.fillRect(c[0], c[1], c[2], c[3]);
            } else if (bitmaps[i]) {
                if (cells.all) ctx.drawImage(bitmaps[i], tl.x, tl.y, tl.w, tl.h);
                else for (const c of cells.kept)
                    ctx.drawImage(bitmaps[i], c[0] - tl.x, c[1] - tl.y, c[2], c[3], c[0], c[1], c[2], c[3]);
            }
        }
        for (const b of bitmaps)
            if (b) b.close();
        state.drawing -= 1;
        if (!early) sendAck();
        state.frames += 1;
        placeCursor();
    }).catch(() => {state.drawing = Math.max(0, state.drawing - 1); if (!early) sendAck();});
}

// Size of the frames: false for a late frame of the old size
function fitFrame(id, w, h) {
    if (w === state.frameW && h === state.frameH) return true;
    if (state.frameW && ((id - state.sizeId) | 0) < 0) return false;
    state.frameW = w;
    state.frameH = h;
    state.sizeId = id;
    updateScreenState();
    showResolution();
    state.tileCols = Math.ceil(w / TILE_SIZE);
    state.tileIds = new Uint32Array(state.tileCols * Math.ceil(h / TILE_SIZE));
    // The picture of the old size scaled into the new one: no black while the tiles of the new size come (a zoom
    // asks another resolution, only the shown part is sent at once)
    let old = null;
    if (canvas.width > 16 && canvas.height > 9) {
        old = document.createElement("canvas");
        old.width = canvas.width;
        old.height = canvas.height;
        old.getContext("2d").drawImage(canvas, 0, 0);
    }
    canvas.width = w;
    canvas.height = h;
    if (old) ctx.drawImage(old, 0, 0, old.width, old.height, 0, 0, w, h);
    layoutCanvas();
    return true;
}

// H.264 frame of the whole screen (large moves while the link is the bottleneck): submitted to the decoder at once (a
// decoder may hold a frame until the next one comes), drawn in the order of the frames
function onVideo(data, via) {
    if (data.length < 11) return;
    const view = new DataView(data.buffer, data.byteOffset, data.byteLength);
    const id = view.getUint32(1);
    const w = view.getUint16(5);
    const h = view.getUint16(7);
    const shown = h264Submit(id, (data[9] & 1) !== 0, data.subarray(10), VIDEO_CODECS[(data[9] >> 1) & 3] || "h264");
    const ack = new Uint8Array(5);
    ack[0] = BIN.FrameAck;
    new DataView(ack.buffer).setUint32(1, id);
    const sendAck = () => {if (via && via.readyState === WebSocket.OPEN) via.send(ack);};
    const early = state.drawing < 1;
    if (early) sendAck();
    state.drawing += 1;
    state.drawQueue = state.drawQueue.then(() => Promise.race([shown, new Promise((resolve) => setTimeout(resolve, VIDEO_WAIT))])).then((frame) => {
        if (frame !== undefined) return frame;
        // The decoder holds its frames: flushed out, the next move starts from a key frame (asked with a refresh)
        const decoder = h264.decoder;
        if (!decoder || decoder.state !== "configured") return shown;
        h264.needKey = true;
        if (state.status === "active") sendJson({t: "refresh"});
        return decoder.flush().then(() => shown, () => shown);
    }).then((frame) => {
        if (frame) {
            if (fitFrame(id, w, h)) {
                ctx.drawImage(frame, 0, 0, w, h, 0, 0, w, h);
                state.tileIds.fill(id); // the whole screen comes from this frame (ordered path)
            }
            frame.close();
        }
        state.drawing -= 1;
        if (!early) sendAck();
        state.frames += 1;
        placeCursor();
    }).catch(() => {state.drawing = Math.max(0, state.drawing - 1); if (!early) sendAck();});
}

/* Decoder of the video (WebCodecs): pending = the resolves of the chunks decoded, in their order (no B frame)
 * codecs (bits 1-2 of the flags of a Video message): h264 (annex B), hevc (annex B, Main), av1 (OBUs); a codec is listed
 * in the hello only when this browser decodes it (HEVC: a hardware decoder, AV1: most browsers since 2023)
*/
const VIDEO_CODECS = ["h264", "hevc", "av1"];
const VIDEO_CONFIG = {h264: "avc1.42E034", hevc: "hvc1.1.6.L153.B0", av1: "av01.0.13M.08"};
const h264 = {decoder: null, codec: "", needKey: true, pending: [], decodes: {h264: false, hevc: false, av1: false}};
if (typeof VideoDecoder === "function")
    for (const name of VIDEO_CODECS)
        VideoDecoder.isConfigSupported({codec: VIDEO_CONFIG[name], optimizeForLatency: true}).then((r) => {h264.decodes[name] = !!(r && r.supported);}).catch(() => {});

function h264Reset(refresh) {
    const pending = h264.pending;
    h264.pending = [];
    for (const done of pending)
        done(null);
    if (h264.decoder && h264.decoder.state !== "closed") {
        try {h264.decoder.close();} catch (e) {/* closed meanwhile */}
    }
    h264.decoder = null;
    h264.codec = "";
    h264.needKey = true;
    if (refresh && state.status === "active") sendJson({t: "refresh"}); // a complete frame, and a key frame for the next move
}

// Codec string from the SPS of a key frame (avc1.<profile><constraints><level>)
function avcCodec(unit) {
    const hex = (b) => (b < 16 ? "0" : "") + b.toString(16).toUpperCase();
    for (let i = 0; i + 6 < unit.length; ++i)
        if (unit[i] === 0 && unit[i + 1] === 0 && unit[i + 2] === 1 && (unit[i + 3] & 0x1F) === 7)
            return "avc1." + hex(unit[i + 4]) + hex(unit[i + 5]) + hex(unit[i + 6]);
    return "avc1.42E034";
}

// Promise of the picture of a chunk (null: not decodable, waits for a key frame)
function h264Submit(id, key, unit, kind) {
    if (key) {
        const codec = kind === "h264" ? avcCodec(unit) : VIDEO_CONFIG[kind];
        if (!h264.decoder || h264.decoder.state !== "configured" || h264.codec !== codec) {
            h264Reset(false);
            try {
                h264.decoder = new VideoDecoder({
                    output: (frame) => {const done = h264.pending.shift(); if (done) done(frame); else frame.close();},
                    error: () => h264Reset(true),
                });
                h264.decoder.configure({codec: codec, optimizeForLatency: true});
                h264.codec = codec;
            } catch (e) {
                h264Reset(true);
                return Promise.resolve(null);
            }
        }
        h264.needKey = false;
    }
    if (h264.needKey || !h264.decoder) return Promise.resolve(null);
    const shown = new Promise((resolve) => h264.pending.push(resolve));
    try {
        h264.decoder.decode(new EncodedVideoChunk({type: key ? "key" : "delta", timestamp: id * 1000, data: unit}));
    } catch (e) {
        h264Reset(true);
    }
    return shown;
}

// Copy tiles (scroll): their sources taken in one go into a spare canvas before any of them is drawn
const spare = document.createElement("canvas");
const spareCtx = spare.getContext("2d", {alpha: false});
function copyTiles(id, tiles, draw) {
    let left = Infinity, top = Infinity, right = 0, bottom = 0;
    for (const tl of tiles) {
        if (tl.sx === undefined) continue;
        left = Math.min(left, tl.sx);
        top = Math.min(top, tl.sy);
        right = Math.max(right, tl.sx + tl.w);
        bottom = Math.max(bottom, tl.sy + tl.h);
    }
    if (!draw || right <= left || bottom <= top) return;
    right = Math.min(right, state.frameW);
    bottom = Math.min(bottom, state.frameH);
    if (spare.width < right - left || spare.height < bottom - top) {
        spare.width = Math.max(spare.width, right - left);
        spare.height = Math.max(spare.height, bottom - top);
    }
    spareCtx.drawImage(canvas, left, top, right - left, bottom - top, 0, 0, right - left, bottom - top);
    for (const tl of tiles) {
        if (tl.sx === undefined) continue;
        for (const c of newerCells(id, tl).kept)
            ctx.drawImage(spare, tl.sx - left + (c[0] - tl.x), tl.sy - top + (c[1] - tl.y), c[2], c[3], c[0], c[1], c[2], c[3]);
    }
}

// Palette tile -> bitmap: inflate the indices, look the colors up
async function decodePalette(tl) {
    const stream = new Blob([tl.z]).stream().pipeThrough(new DecompressionStream("deflate"));
    const indices = new Uint8Array(await new Response(stream).arrayBuffer());
    const image = new ImageData(tl.w, tl.h);
    const pixels = new Uint32Array(image.data.buffer);
    const n = Math.min(indices.length, pixels.length);
    for (let i = 0; i < n; ++i)
        pixels[i] = tl.pal[indices[i]];
    return createImageBitmap(image);
}

// Tiles of a frame not drawn yet by a newer one (any order of arrival), marked as drawn by this frame
function newerCells(id, tl) {
    const kept = [];
    let all = true;
    const right = Math.min(tl.x + tl.w, state.frameW);
    const bottom = Math.min(tl.y + tl.h, state.frameH);
    for (let y = Math.floor(tl.y / TILE_SIZE) * TILE_SIZE; y < bottom; y += TILE_SIZE) {
        for (let x = Math.floor(tl.x / TILE_SIZE) * TILE_SIZE; x < right; x += TILE_SIZE) {
            const k = (y / TILE_SIZE) * state.tileCols + x / TILE_SIZE;
            const from = state.tileIds[k];
            if (from !== 0 && ((id - from) | 0) < 0) {all = false; continue;}
            state.tileIds[k] = id;
            const cx = Math.max(x, tl.x);
            const cy = Math.max(y, tl.y);
            kept.push([cx, cy, Math.min(x + TILE_SIZE, right) - cx, Math.min(y + TILE_SIZE, bottom) - cy]);
        }
    }
    return {all: all, kept: kept};
}

/* Cursor of the host: drawn in its frames (embedded: old hosts, portals without metadata), or by this viewer with
 * the shape the host sends when it changes; while controlling with a mouse it is the own cursor of this device with
 * that shape, at the local mouse (no round trip, like Chrome Remote Desktop), else drawn at the host position
*/
const hostCursor = {embedded: true, url: "", w: 0, h: 0, x: 0, y: 0};

function applyCursor() {
    const local = state.mode === "control" && !touchMode;
    if (!local) canvas.style.cursor = "";
    else if (hostCursor.embedded) canvas.style.cursor = "none";
    else canvas.style.cursor = hostCursor.url ? "url(\"" + hostCursor.url + "\") " + hostCursor.x + " " + hostCursor.y + ", default" : "default";
    cursorEl.classList.toggle("shape", !!hostCursor.url);
    cursorEl.style.backgroundImage = hostCursor.url ? "url(\"" + hostCursor.url + "\")" : "";
    cursorEl.style.width = hostCursor.url ? hostCursor.w + "px" : "";
    cursorEl.style.height = hostCursor.url ? hostCursor.h + "px" : "";
    cursorEl.style.marginLeft = hostCursor.url ? -hostCursor.x + "px" : "";
    cursorEl.style.marginTop = hostCursor.url ? -hostCursor.y + "px" : "";
}

function onCursorShape(data) {
    if (data.length < 6) return;
    const view = new DataView(data.buffer, data.byteOffset, data.byteLength);
    const png = data.subarray(5);
    hostCursor.x = view.getUint16(1);
    hostCursor.y = view.getUint16(3);
    hostCursor.embedded = false;
    hostCursor.url = "data:image/png;base64," + b64encode(png);
    // Size of the picture (PNG IHDR): the drawn cursor of the view mode
    if (png.length > 24) {
        const ihdr = new DataView(png.buffer, png.byteOffset, png.byteLength);
        hostCursor.w = ihdr.getUint32(16);
        hostCursor.h = ihdr.getUint32(20);
    }
    applyCursor();
    placeCursor();
}

function onCursorMode(embedded) {
    hostCursor.embedded = embedded !== false;
    if (hostCursor.embedded) hostCursor.url = "";
    applyCursor();
    placeCursor();
}

function onCursor(data) {
    if (data.length < 6) return;
    const view = new DataView(data.buffer, data.byteOffset, data.byteLength);
    cursorPos = {x: view.getInt16(1), y: view.getInt16(3), visible: data[5] !== 0};
    placeCursor();
}

// Box where the frame is really drawn inside the canvas element (object-fit: contain letterboxes it)
function drawnBox() {
    const r = canvas.getBoundingClientRect();
    if (!r.width || !r.height || !state.frameW || !state.frameH) return null;
    const ratio = Math.min(r.width / state.frameW, r.height / state.frameH);
    const w = state.frameW * ratio;
    const h = state.frameH * ratio;
    return {left: r.left + (r.width - w) / 2, top: r.top + (r.height - h) / 2, ratio: ratio};
}

function placeCursor() {
    // Own cursor while controlling with a mouse: the remote one would only lag behind it
    // Trackpad: the local pointer (no round trip), else the remote one
    const pos = trackpad() && state.mode === "control" && pad.x >= 0 ? {x: pad.x, y: pad.y, visible: true} : cursorPos;
    const hide = !pos.visible || pos.x < 0 || !state.frameW || (state.mode === "control" && !touchMode);
    const box = hide ? null : drawnBox();
    cursorEl.hidden = !box;
    if (!box) return;
    const stage = $("stage").getBoundingClientRect();
    cursorEl.style.transform = "translate(" + (box.left - stage.left + pos.x * box.ratio) + "px," + (box.top - stage.top + pos.y * box.ratio) + "px)";
}

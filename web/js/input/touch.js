/* xdesk web client: touch gestures */
"use strict";

// ---------------------------------------------------------------- //
// Touch
//  trackpad (default): one finger slides the pointer, tap = click, double tap = double click, tap then slide or hold then slide = drag
//  direct: the finger is the pointer, tap = click there, double tap = double click, slide = drag, hold then lift = right click, hold then slide = drag
//  both: the second tap of a double tap holds the button while the finger stays (double click + hold / slide, as with a mouse)
//  both (as Chrome Remote Desktop): two fingers tap = right click, three fingers tap = middle click, two fingers slide =
//  scroll (flung: it goes on and slows down), pinch = zoom, three fingers swipe up = keyboard, down = special keys
//  a hold shows a gray circle under the finger: from there the finger drags (trackpad) / lifted = right click (direct)

const view = {zoom: 1, panX: 0, panY: 0}; // zoom of the screen (fit mode), css pixels
const pad = {x: -1, y: -1}; // pointer moved by the trackpad (frame pixels)
let gesture = null;
let lastTap = null; // {t, x, y, p}: end of the last one finger tap (double taps)
const fling = {vx: 0, vy: 0, frame: 0, last: 0, x: 0, y: 0}; // scroll going on after the fingers left (px / ms)
const SWIPE3 = 60; // css pixels of a three finger swipe

// Gray circle of a hold (where the drag / right click starts)
function showRing(x, y) {
    const ring = $("pressRing");
    ring.style.left = x + "px";
    ring.style.top = y + "px";
    ring.hidden = false;
}

function hideRing() {$("pressRing").hidden = true;}

function stopFling() {
    if (fling.frame) cancelAnimationFrame(fling.frame);
    fling.frame = 0;
}

// The wheel of the host from a scroll in css pixels (4 px = one step of 12 / 120 of a notch)
function scrollBy(dx, dy, acc) {
    acc.x += dx;
    acc.y += dy;
    const sy = Math.trunc(acc.y / 4);
    const sx = Math.trunc(acc.x / 4);
    if (!sy && !sx) return;
    sendWheel(sx * 12, sy * 12);
    acc.y -= sy * 4;
    acc.x -= sx * 4;
}

function startFling(vx, vy) {
    stopFling();
    if (Math.hypot(vx, vy) < 0.35 || !canControl()) return;
    fling.vx = vx;
    fling.vy = vy;
    fling.x = 0;
    fling.y = 0;
    fling.last = performance.now();
    const step = (now) => {
        const dt = Math.min(48, Math.max(1, now - fling.last));
        const acc = {x: fling.x, y: fling.y};
        fling.last = now;
        scrollBy(fling.vx * dt, fling.vy * dt, acc);
        fling.x = acc.x;
        fling.y = acc.y;
        const decay = Math.pow(0.996, dt); // about 1.5 s for a fast fling
        fling.vx *= decay;
        fling.vy *= decay;
        fling.frame = Math.hypot(fling.vx, fling.vy) > 0.02 && canControl() ? requestAnimationFrame(step) : 0;
    };
    fling.frame = requestAnimationFrame(step);
}

function fingersCenter() {
    const list = Array.from(touches.values());
    return {x: list.reduce((a, t) => a + t.x, 0) / list.length, y: list.reduce((a, t) => a + t.y, 0) / list.length};
}

// Three fingers moving up / down: the keyboard / the special keys (once per gesture)
function threeFingerMove() {
    if (!gesture.three || gesture.kind) return;
    const c = fingersCenter();
    const dy = c.y - gesture.three.y;
    if (Math.abs(dy) < SWIPE3 || Math.abs(dy) < Math.abs(c.x - gesture.three.x)) return;
    gesture.kind = "swipe3";
    if (dy < 0) {
        if (document.activeElement !== kbdInput) toggleKeyboard();
    } else {
        save("keys", keysWanted() ? "0" : "1");
        updateKeybar();
    }
}

function touchInput() {return load("touch") === "direct" ? "direct" : "trackpad";}
function trackpad() {return touchMode && touchInput() === "trackpad";}

function markTouch() {
    if (touchMode && document.documentElement.classList.contains("touch")) return;
    touchMode = true;
    document.documentElement.classList.add("touch");
    applyCursor();
    updateKeybar();
}

function applyZoom() {
    if (view.zoom <= 1.01 || !$("viewport").classList.contains("fit")) {view.zoom = 1; view.panX = 0; view.panY = 0;}
    const w = canvas.clientWidth;
    const h = canvas.clientHeight;
    view.panX = Math.min(0, Math.max(w - w * view.zoom, view.panX));
    view.panY = Math.min(0, Math.max(h - h * view.zoom, view.panY));
    canvas.style.transformOrigin = "0 0";
    canvas.style.transform = view.zoom > 1 ? "translate(" + view.panX + "px," + view.panY + "px) scale(" + view.zoom + ")" : "";
    placeCursor();
    scheduleView();
}

// Zoomed: the screen follows the trackpad pointer
function followPad() {
    const box = drawnBox();
    if (view.zoom <= 1 || !box) return;
    const vp = $("viewport").getBoundingClientRect();
    const x = box.left + pad.x * box.ratio;
    const y = box.top + pad.y * box.ratio;
    const margin = Math.min(60, vp.width / 5, vp.height / 5);
    if (x < vp.left + margin) view.panX += vp.left + margin - x;
    else if (x > vp.right - margin) view.panX -= x - (vp.right - margin);
    if (y < vp.top + margin) view.panY += vp.top + margin - y;
    else if (y > vp.bottom - margin) view.panY -= y - (vp.bottom - margin);
    applyZoom();
}

// Trackpad pointer: from the remote one, else the middle of the screen
function padStart() {
    if (pad.x >= 0 && pad.x < state.frameW && pad.y >= 0 && pad.y < state.frameH) return;
    if (cursorPos.visible && cursorPos.x >= 0) {pad.x = cursorPos.x; pad.y = cursorPos.y;}
    else {pad.x = state.frameW / 2; pad.y = state.frameH / 2;}
}

function padPoint() {return {x: Math.round(pad.x), y: Math.round(pad.y)};}

function click(button, p) {
    if (p) sendMove(p);
    sendButton(button, true);
    sendButton(button, false);
}

function twoFingers() {
    const list = Array.from(touches.values());
    return {d: Math.hypot(list[0].x - list[1].x, list[0].y - list[1].y), x: (list[0].x + list[1].x) / 2, y: (list[0].y + list[1].y) / 2};
}

function onTouchDown(e) {
    markTouch();
    if (!state.perms.view) return;
    e.preventDefault();
    canvas.setPointerCapture(e.pointerId);
    const now = performance.now();
    touches.set(e.pointerId, {x: e.clientX, y: e.clientY, startX: e.clientX, startY: e.clientY});
    stopFling(); // a finger stops a flung scroll, like a touch screen
    if (touches.size === 1) {
        const chained = lastTap && now - lastTap.t < DOUBLE_TAP && Math.hypot(e.clientX - lastTap.x, e.clientY - lastTap.y) < DOUBLE_SLOP * 3;
        gesture = {t: now, last: now, fingers: 1, moved: false, long: false, dragging: false, timer: 0, kind: "", two: null, scrollX: 0, scrollY: 0, p: null, chained: chained};
        if (!canControl()) return;
        if (trackpad()) {
            padStart();
            placeCursor();
            if (chained) {
                // Second tap: the button follows the finger (real double click, tap then slide = drag)
                gesture.dragging = true;
                sendMove(padPoint());
                sendButton(0, true);
                return;
            }
            gesture.timer = setTimeout(() => {
                // Held still: the left button stays down, the finger drags
                gesture.long = true;
                gesture.dragging = true;
                sendMove(padPoint());
                sendButton(0, true);
                showRing(e.clientX, e.clientY);
                if (navigator.vibrate) navigator.vibrate(15);
            }, LONG_PRESS);
        } else {
            // Second tap close to the first one: the same point (a finger never lands twice on the same pixel of the host)
            const near = chained && Math.hypot(e.clientX - lastTap.x, e.clientY - lastTap.y) < DOUBLE_SLOP;
            gesture.p = near ? lastTap.p : toFrame(e.clientX, e.clientY);
            if (gesture.p) sendMove(gesture.p);
            if (near) {
                // Second tap: the button follows the finger like a mouse (double click, double click + hold / slide = select by words)
                gesture.dragging = true;
                sendButton(0, true);
                return;
            }
            gesture.timer = setTimeout(() => {
                // Held still: right click when lifted, drag when it slides
                gesture.long = true;
                showRing(e.clientX, e.clientY);
                if (navigator.vibrate) navigator.vibrate(15);
            }, LONG_PRESS);
        }
        return;
    }
    if (!gesture) return;
    clearTimeout(gesture.timer);
    hideRing();
    gesture.fingers = Math.max(gesture.fingers, touches.size);
    if (gesture.dragging) {sendButton(0, false); gesture.dragging = false;}
    if (touches.size === 3) {gesture.three = fingersCenter(); gesture.kind = "";}
    if (touches.size === 2) {
        // Untransformed position of the canvas: the pinch keeps the point under the fingers
        const two = twoFingers();
        const r = canvas.getBoundingClientRect();
        gesture.two = {d: two.d, x: two.x, y: two.y, zoom: view.zoom, left: r.left - view.panX, top: r.top - view.panY, panX: view.panX, panY: view.panY};
        gesture.kind = "";
    }
}

function onTouchMove(e) {
    const tp = touches.get(e.pointerId);
    if (!tp || !gesture) return;
    e.preventDefault();
    const dx = e.clientX - tp.x;
    const dy = e.clientY - tp.y;
    const now = performance.now();
    const dt = Math.max(1, now - gesture.last);
    tp.x = e.clientX;
    tp.y = e.clientY;
    gesture.last = now;
    if (Math.hypot(e.clientX - tp.startX, e.clientY - tp.startY) > TAP_SLOP) {
        gesture.moved = true;
        if (!gesture.long) clearTimeout(gesture.timer);
    }
    if (touches.size >= 3) {threeFingerMove(); return;}
    if (touches.size === 2 && gesture.fingers < 3) {twoFingerMove(dx, dy, dt); return;}
    if (touches.size >= 2) return;
    if (gesture.fingers > 1) return; // the fingers of a two-finger gesture leaving one by one
    if (!canControl()) {
        // View only: one finger moves the zoomed screen
        if (view.zoom > 1) {view.panX += dx; view.panY += dy; applyZoom();}
        return;
    }
    if (trackpad()) {
        const box = drawnBox();
        if (!box || !gesture.moved) return; // the jitter of a tap / hold never moves the pointer (double clicks stay on one point)
        const accel = 1 + Math.min(2.5, Math.hypot(dx, dy) / dt * 0.9); // a fast slide goes further
        pad.x = Math.max(0, Math.min(state.frameW - 1, pad.x + dx / box.ratio * accel));
        pad.y = Math.max(0, Math.min(state.frameH - 1, pad.y + dy / box.ratio * accel));
        sendMove(padPoint());
        followPad();
        placeCursor();
        return;
    }
    if (gesture.moved && !gesture.dragging) {
        gesture.dragging = true;
        const start = gesture.p || toFrame(tp.startX, tp.startY);
        if (start) sendMove(start);
        sendButton(0, true);
    }
    if (gesture.dragging && gesture.moved) {
        const p = toFrame(e.clientX, e.clientY);
        if (p) sendMove(p);
    }
}

function twoFingerMove(dx, dy, dt) {
    const g = gesture.two;
    if (!g) return;
    const two = twoFingers();
    if (!gesture.kind) {
        // Fingers spreading = zoom, moving together = scroll
        const spread = Math.abs(two.d - g.d);
        const shift = Math.hypot(two.x - g.x, two.y - g.y);
        if (spread > 14 && spread > shift * 0.6 && $("viewport").classList.contains("fit")) gesture.kind = "pinch";
        else if (shift > 10) gesture.kind = "scroll";
        else return;
    }
    if (gesture.kind === "pinch") {
        const zoom = Math.max(1, Math.min(MAX_ZOOM, g.zoom * two.d / Math.max(1, g.d)));
        const localX = (g.x - g.left - g.panX) / g.zoom;
        const localY = (g.y - g.top - g.panY) / g.zoom;
        view.zoom = zoom;
        view.panX = two.x - g.left - localX * zoom;
        view.panY = two.y - g.top - localY * zoom;
        applyZoom();
        return;
    }
    // Scroll: the remote wheel when controlling, else the zoomed screen moves
    if (!canControl()) {
        if (view.zoom > 1) {view.panX += dx / touches.size; view.panY += dy / touches.size; applyZoom();}
        return;
    }
    const acc = {x: gesture.scrollX, y: gesture.scrollY};
    scrollBy(dx / touches.size, dy / touches.size, acc);
    gesture.scrollX = acc.x;
    gesture.scrollY = acc.y;
    // Speed of the fingers (smoothed, per finger event): the fling starts from it
    gesture.vx = (gesture.vx || 0) * 0.6 + dx / touches.size / dt * 0.4;
    gesture.vy = (gesture.vy || 0) * 0.6 + dy / touches.size / dt * 0.4;
    gesture.vt = performance.now();
}

function onTouchUp(e) {
    const tp = touches.get(e.pointerId);
    touches.delete(e.pointerId);
    if (!tp || !gesture) return;
    e.preventDefault();
    clearTimeout(gesture.timer);
    if (touches.size > 0) return; // the gesture ends with its last finger
    const g = gesture;
    const now = performance.now();
    const quick = now - g.t < TAP_TIME;
    gesture = null;
    lastTap = null;
    hideRing();
    if (g.dragging) {sendButton(0, false); return;}
    if (g.kind === "scroll" && now - (g.vt || 0) < 80) startFling(g.vx || 0, g.vy || 0); // still moving when lifted
    if (g.kind) return;
    if (!canControl()) return;
    if (g.fingers >= 3) {if (quick) click(1, trackpad() ? padPoint() : toFrame(tp.startX, tp.startY)); return;}
    if (g.fingers === 2) {if (quick) click(2, trackpad() ? padPoint() : toFrame(tp.startX, tp.startY)); return;}
    if (g.moved) return;
    const p = trackpad() ? padPoint() : (g.p || toFrame(tp.startX, tp.startY));
    if (g.long) {if (!trackpad()) click(2, p); return;} // direct: held still then lifted = right click
    click(0, p);
    if (!g.chained) lastTap = {t: now, x: tp.startX, y: tp.startY, p: p}; // a third tap starts again
}

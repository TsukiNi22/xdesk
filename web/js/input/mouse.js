/* xdesk web client: mouse (pointer events) */
"use strict";

// ---------------------------------------------------------------- //
// Mouse (pointer events)

let touchMode = false;
const touches = new Map(); // pointerId -> {x, y, startX, startY}

canvas.addEventListener("contextmenu", (e) => e.preventDefault());

canvas.addEventListener("pointerdown", (e) => {
    canvas.focus({preventScroll: true});
    if (e.pointerType === "touch") {onTouchDown(e); return;}
    if (touchMode) {touchMode = false; applyCursor();} // a mouse again: its own cursor
    if (!canControl()) return;
    e.preventDefault();
    canvas.setPointerCapture(e.pointerId);
    const p = toFrame(e.clientX, e.clientY);
    const b = mapButton(e.button);
    if (!p || b < 0) return;
    sendMove(p);
    sendButton(b, true);
});

canvas.addEventListener("pointermove", (e) => {
    if (e.pointerType === "touch") {onTouchMove(e); return;}
    if (!canControl()) return;
    const events = e.getCoalescedEvents ? e.getCoalescedEvents() : [];
    const last = events.length ? events[events.length - 1] : e;
    const p = toFrame(last.clientX, last.clientY);
    if (p) sendMove(p);
});

canvas.addEventListener("pointerup", (e) => {
    if (e.pointerType === "touch") {
        onTouchUp(e);
        clearTimeout(touchLeave);
        if (!trackpad() && touches.size === 0) touchLeave = setTimeout(pointerLeave, TOUCH_LEAVE);
        return;
    }
    if (!canControl()) return;
    e.preventDefault();
    const b = mapButton(e.button);
    if (b >= 0) sendButton(b, false);
});

canvas.addEventListener("pointerleave", (e) => {if (e.pointerType !== "touch") pointerLeave();});

canvas.addEventListener("pointercancel", (e) => {
    if (e.pointerType === "touch") {
        touches.delete(e.pointerId);
        hideRing();
        if (gesture) clearTimeout(gesture.timer);
        if (touches.size === 0) gesture = null;
    }
    releaseAll();
});

canvas.addEventListener("wheel", (e) => {
    if (!canControl()) return;
    e.preventDefault();
    // 120 per notch, positive = up (-deltaY); pixels: ~100 px per notch, lines: 3 lines per notch
    const unit = e.deltaMode === 1 ? 40 : (e.deltaMode === 2 ? 1200 : 1.2);
    sendWheel(-e.deltaX * unit, -e.deltaY * unit);
}, {passive: false});

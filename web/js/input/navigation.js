/* xdesk web client: keyboard navigation of the page */
"use strict";

// ---------------------------------------------------------------- //
// Keyboard navigation of the page: arrows move along a row of buttons (tabs, toolbar, special keys, menu),
// Home / End to its ends; Enter / Space activate (buttons), Escape closes the menu / goes back

function focusables(root) {
    return Array.from(root.querySelectorAll("button, select, input, a[href], [tabindex]:not([tabindex='-1'])"))
        .filter((el) => !el.disabled && !el.closest("[hidden]") && el.offsetParent !== null && el !== canvas && el !== kbdInput);
}

function moveFocus(list, el, step) {
    const i = list.indexOf(el);
    if (i < 0 || !list.length) return false;
    const next = step === Infinity ? list.length - 1 : (step === -Infinity ? 0 : (i + step + list.length) % list.length);
    list[next].focus();
    return true;
}

document.addEventListener("keydown", (e) => {
    if (e.ctrlKey || e.altKey || e.metaKey || e.defaultPrevented) return;
    const el = document.activeElement;
    if (!el || el === canvas || el === kbdInput || el.closest(".term")) return;
    const menuOpen = $("toolsMenu").classList.contains("open");
    // Fields keep their arrows (text, range, select); buttons and checkboxes move
    const own = el.tagName === "SELECT" || (el.tagName === "INPUT" && el.type !== "checkbox");
    const row = el.closest("#tabs") || (menuOpen && el.closest("#toolsMenu")) || el.closest(".toolbar") || el.closest(".keys") || el.closest(".textline") || el.closest(".row");
    if (!row || own) {
        if (e.key === "Escape" && !$("waitView").hidden && document.activeElement === $("backBtn")) $("backBtn").click();
        return;
    }
    const vertical = menuOpen && row.id === "toolsMenu";
    const steps = vertical ? {ArrowDown: 1, ArrowUp: -1, Home: -Infinity, End: Infinity} : {ArrowRight: 1, ArrowLeft: -1, Home: -Infinity, End: Infinity};
    if (!(e.key in steps)) {
        if (e.key === "Escape" && menuOpen) {setMenu(false); $("menuBtn").focus(); e.preventDefault();}
        return;
    }
    if (moveFocus(focusables(row), el, steps[e.key])) e.preventDefault();
});

// Tools menu (small screens)

function setMenu(open) {
    $("toolsMenu").classList.toggle("open", open);
    $("menuBtn").setAttribute("aria-expanded", String(open));
    if (open) requestAnimationFrame(() => {const list = focusables($("toolsMenu")); if (list.length && document.activeElement === $("menuBtn")) list[0].focus();});
}

$("menuBtn").addEventListener("click", () => setMenu(!$("toolsMenu").classList.contains("open")));
document.addEventListener("pointerdown", (e) => {
    if ($("toolsMenu").classList.contains("open") && !e.target.closest("#toolsMenu, #menuBtn")) setMenu(false);
});
document.addEventListener("keydown", (e) => {if (e.key === "Escape" && $("toolsMenu").classList.contains("open")) setMenu(false);});

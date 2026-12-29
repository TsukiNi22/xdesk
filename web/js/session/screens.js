/* xdesk web client: screens of the host */
"use strict";

// ---------------------------------------------------------------- //
// Screens

function showConnect(error) {
    setStatus("idle");
    showView("connectView");
    const box = $("connectError");
    box.hidden = !error;
    box.textContent = error || "";
}

function showWait(title, text, spinning) {
    showView("waitView");
    $("waitTitle").textContent = title;
    $("waitText").textContent = text;
    $("waitSpinner").hidden = !spinning;
    $("reconnectBtn").hidden = true;
    $("waitView").querySelector(".card").classList.remove("banned");
    $("backBtn").focus({preventScroll: true}); // Enter / Escape = back
}

function showClosed(title, text, banned) {
    releaseAll();
    destroyTerms();
    if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
    setStatus(banned ? "banned" : "closed");
    showView("waitView");
    $("waitTitle").textContent = title;
    $("waitText").textContent = text;
    $("waitSpinner").hidden = true;
    $("reconnectBtn").hidden = banned;
    $("waitView").querySelector(".card").classList.toggle("banned", banned);
    (banned ? $("backBtn") : $("reconnectBtn")).focus({preventScroll: true}); // Enter = the next step
}

$("reconnectBtn").addEventListener("click", connect);
$("backBtn").addEventListener("click", () => {state.retry = 0; closeSocket(); showConnect("");});
$("disconnectBtn").addEventListener("click", () => {
    setMenu(false);
    state.retry = 0;
    closeSocket();
    showClosed(t("closedTitle"), "", false);
});
$("forgetBtn").addEventListener("click", () => {
    save("device", null);
    $("forgetBtn").hidden = true;
});

$("codeInput").addEventListener("input", (e) => {
    const el = e.target;
    const atEnd = el.selectionStart === el.value.length;
    el.value = formatCode(el.value);
    if (atEnd) el.setSelectionRange(el.value.length, el.value.length);
});

$("connectForm").addEventListener("submit", (e) => {
    e.preventDefault();
    if (!getDevice() && !normalizeCode($("codeInput").value)) {
        showConnect(t("codeRequired"));
        return;
    }
    state.retry = 0; // asked by hand: an error is shown, not retried
    connect();
});

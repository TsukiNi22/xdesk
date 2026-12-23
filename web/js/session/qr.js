/* xdesk web client: QR code scanner */
"use strict";

// ---------------------------------------------------------------- //
// QR code scanner (BarcodeDetector when the browser has it, else jsQR loaded on demand)

const scan = {stream: null, timer: 0, detector: null, canvas: null};

function loadJsQR() {
    if (window.jsQR) return Promise.resolve();
    return new Promise((resolve, reject) => {
        const script = document.createElement("script");
        script.src = "/vendor/jsQR.js";
        script.onload = resolve;
        script.onerror = reject;
        document.head.appendChild(script);
    });
}

function stopScan() {
    clearTimeout(scan.timer);
    if (scan.stream) for (const track of scan.stream.getTracks()) track.stop();
    scan.stream = null;
    $("scanVideo").srcObject = null;
    $("scanView").hidden = true;
}

// xdesk://host:port?fp=..&code=.. (app link) or https://host:port/?code=.. (browser link)
function onScanned(text) {
    let url = null;
    try {
        url = new URL(text.trim().replace(/^xdesk:\/\//i, "https://"));
    } catch (e) {
        url = null;
    }
    const code = url && url.protocol === "https:" ? url.searchParams.get("code") : null;
    stopScan();
    if (!code) {
        showConnect(t("scanNotXdesk"));
        return;
    }
    if (url.host !== location.host) {
        if (confirm(t("scanOther") + url.host)) location.href = "https://" + url.host + "/?code=" + encodeURIComponent(normalizeCode(code));
        return;
    }
    $("codeInput").value = formatCode(code);
    showConnect("");
    connect();
}

async function scanFrame() {
    const video = $("scanVideo");
    if (!scan.stream) return;
    if (video.readyState >= 2 && video.videoWidth > 0) {
        try {
            if (scan.detector) {
                const found = await scan.detector.detect(video);
                if (found.length) return onScanned(found[0].rawValue);
            } else {
                const w = Math.min(640, video.videoWidth);
                const h = Math.round(video.videoHeight * w / video.videoWidth);
                const c = scan.canvas || (scan.canvas = document.createElement("canvas"));
                c.width = w;
                c.height = h;
                const g = c.getContext("2d", {willReadFrequently: true});
                g.drawImage(video, 0, 0, w, h);
                const found = window.jsQR(g.getImageData(0, 0, w, h).data, w, h, {inversionAttempts: "dontInvert"});
                if (found) return onScanned(found.data);
            }
        } catch (e) { /* next frame */ }
    }
    scan.timer = setTimeout(scanFrame, 150);
}

async function startScan() {
    if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {
        showConnect(t("scanNoCamera"));
        return;
    }
    try {
        scan.detector = null;
        if ("BarcodeDetector" in window && (await window.BarcodeDetector.getSupportedFormats()).includes("qr_code")) scan.detector = new window.BarcodeDetector({formats: ["qr_code"]});
        else await loadJsQR();
        scan.stream = await navigator.mediaDevices.getUserMedia({video: {facingMode: {ideal: "environment"}}, audio: false});
    } catch (e) {
        stopScan();
        showConnect(t("scanNoCamera"));
        return;
    }
    $("scanView").hidden = false;
    $("scanVideo").srcObject = scan.stream;
    await $("scanVideo").play().catch(() => {});
    scanFrame();
}

$("scanBtn").addEventListener("click", startScan);
$("scanClose").addEventListener("click", stopScan);
document.addEventListener("keydown", (e) => {if (e.key === "Escape" && scan.stream) stopScan();});

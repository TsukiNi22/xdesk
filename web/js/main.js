/* xdesk web client: start of the page */
"use strict";

// ---------------------------------------------------------------- //
// Start

applyTheme(load("theme"));
applyLanguage();
$("nameInput").value = load("name") || guessName();
$("qualityInput").value = load("quality") || "70";
$("resSelect").value = load("res") || "0";
if ($("resSelect").selectedIndex < 0) $("resSelect").value = "0";
$("fpsSelect").value = load("fps") || "60"; // the flow control lowers it by itself when the link cannot follow
$("fitSelect").value = load("fit") || "fit";
$("forgetBtn").hidden = !getDevice();
const params = new URLSearchParams(location.search);
if (params.get("code")) $("codeInput").value = formatCode(params.get("code"));
layoutCanvas();
showConnect("");
fetchInfo().then(() => {
    // A trusted device (or a code in the link) connects right away
    if (getDevice() || params.get("code")) connect();
});

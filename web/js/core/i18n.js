/* xdesk web client: translations */
"use strict";

// ---------------------------------------------------------------- //
// Translations

const I18N = {
    en: {},
    fr: {
        skip: "Aller au contenu", apkText: "Installez l'application xdesk pour Android : plein écran, clavier, mises à jour automatiques.",
        apkInstall: "Installer l'application", dismiss: "Plus tard", connectEyebrow: "Accès à distance",
        connectTitle: "Se connecter à cet ordinateur",
        connectLead: "Entrez le code affiché sur l'écran de l'hôte. La connexion est chiffrée de bout en bout (TLS 1.3, échange de clés post-quantique).",
        codeLabel: "Code de connexion", codeHelp: "Inutile pour un appareil de confiance.", nameLabel: "Nom de cet appareil",
        remember: "Se souvenir de cet appareil (de confiance après accord)", fpLabel: "Empreinte de l'hôte (à comparer avec l'écran de l'hôte)",
        connect: "Se connecter", forget: "Oublier cet appareil", reconnect: "Se reconnecter", back: "Retour", screen: "Écran",
        terminal: "Terminal", newTerminal: "Nouveau terminal", view: "Voir", control: "Contrôler", fit: "Ajuster", actual: "1:1",
        quality: "Qualité", resNative: "Auto (natif max)", disconnect: "Déconnecter", noView: "L'hôte n'a pas donné le droit de voir l'écran à cette session.",
        waiting: "En attente", pendingTitle: "En attente de l'hôte", pendingText: "La personne devant l'ordinateur doit accepter la connexion.",
        connecting: "Connexion...", closedTitle: "Session terminée", retryTitle: "Reconnexion", bannedTitle: "Appareil banni", deniedTitle: "Connexion refusée",
        bannedText: "Cet appareil a été banni par l'hôte. Seule une action locale sur l'ordinateur peut le débannir.",
        lostText: "La connexion a été perdue.", retryIn: "La connexion a été perdue. Nouvel essai dans {n} s.", codeRequired: "Entrez le code affiché sur l'hôte.",
        screenLoading: "Chargement de l'écran...", controlLoading: "Contrôles en préparation...", controlReady: "Contrôles prêts",
        focusAsk: "Demander le contrôle (accordé dans {d} s sauf refus)", focusWait: "Contrôle rendu dans {n} s, sauf refus sur l'ordinateur", focusOther: "Un autre appareil a déjà demandé le contrôle",
        controlNone: "Contrôle indisponible sur l'hôte", controlPaused: "Contrôle en pause : le panneau xdesk est utilisé sur l'ordinateur (il reprend quand il n'a plus le focus)", controlViewOnly: "Lecture seule : l'hôte n'a pas donné le contrôle",
        controlDenied: "L'hôte n'a pas donné le droit de contrôle.", terminalDenied: "L'hôte n'a pas donné le droit d'ouvrir un terminal.",
        proofMismatch: "L'hôte n'a pas prouvé qu'il connaît le secret de cet appareil : connexion fermée.",
        exited: "processus terminé", copied: "Copié", fullscreenFail: "Plein écran indisponible",
        scan: "Scanner le QR code de l'hôte", scanTitle: "Visez le QR code avec la caméra", scanHint: "Affiché par le panneau de l'hôte : Vue d'ensemble, QR code",
        scanClose: "Annuler", scanNoCamera: "Caméra indisponible : autorisez-la, ou entrez le code à la main.",
        scanNotXdesk: "Ce QR code n'est pas un lien xdesk.", scanOther: "Ce QR code mène à un autre ordinateur : ",
        keysTitle: "Touches spéciales", menu: "Menu", keyboard: "Clavier", paste: "Coller", trackpad: "Pavé", direct: "Direct",
        helpTrackpad: "Pavé tactile (comme Chrome Remote Desktop) : glissez pour bouger le pointeur, touchez = clic, deux doigts = clic droit, trois doigts = clic du milieu, maintenez jusqu'au cercle gris puis glissez = déplacer, glisser à deux doigts = défiler, pincer = zoomer, trois doigts vers le haut = clavier, vers le bas = touches spéciales",
        helpDirect: "Toucher direct : touchez là où cliquer, touchez deux fois = double clic (maintenu au second : sélection par mots), glisser = déplacer, maintenir jusqu'au cercle gris puis lâcher = clic droit, deux doigts = clic droit, trois doigts = clic du milieu, glisser à deux doigts = défiler, pincer = zoomer, trois doigts vers le haut = clavier, vers le bas = touches spéciales",
        pastePrompt: "Texte à coller sur l'ordinateur distant",
        clipGet: "Copier du PC", clipSend: "Envoyer le presse-papier", clipAuto: "Presse-papier auto",
        clipGetTitle: "Copier ici le presse-papier de l'ordinateur", clipSendTitle: "Envoyer le presse-papier de cet appareil à l'ordinateur",
        clipAutoTitle: "Copier d'un côté, coller de l'autre", clipGot: "Presse-papier de l'ordinateur copié", clipSent: "Presse-papier envoyé à l'ordinateur",
        clipEmpty: "Presse-papier vide", clipCopyPrompt: "Presse-papier de l'ordinateur (copiez-le)", clipDenied: "L'hôte n'a pas donné le droit au presse-papier.",
        textCut: "Texte trop long : seuls ses 16384 premiers caractères sont tapés",
        lineNotSent: "Pas connecté : le texte reste dans le champ",
        lineNotConfirmed: "Connexion coupée : texte remis dans le champ, vérifiez ce qui est arrivé",
        clipTooBig: "Presse-papiers trop grand (plus de 1048576 caractères) : non envoyé",
        focusBack: "Clavier rendu à la page : Tab / flèches pour naviguer, Entrée pour activer, revenez sur l'écran pour contrôler",
        focusScreen: "Les touches vont à l'ordinateur distant (Tab compris) : Ctrl+Alt+Maj pour les récupérer",
        send: "Envoyer", erase: "Effacer", linePlaceholder: "Texte (vide = Entrée)",
        states: {idle: "hors ligne", connecting: "connexion", pending: "en attente", active: "connecté", closed: "fermé", banned: "banni"},
    },
};
const EN_STATES = {idle: "offline", connecting: "connecting", pending: "pending", active: "connected", closed: "closed", banned: "banned"};
const EN_TEXT = {
    waiting: "Waiting", pendingTitle: "Waiting for the host", pendingText: "The person in front of the computer has to accept the connection.",
    connecting: "Connecting...", closedTitle: "Session ended", retryTitle: "Reconnecting", bannedTitle: "Device banned", deniedTitle: "Connection refused",
    bannedText: "This device was banned by the host. Only a local action on the computer can unban it.",
    lostText: "The connection was lost.", retryIn: "The connection was lost. Trying again in {n} s.", codeRequired: "Enter the code shown on the host.",
    screenLoading: "Loading the screen...", controlLoading: "Getting the controls ready...", controlReady: "Controls ready",
    focusAsk: "Ask the control back (given in {d} s unless refused)", focusWait: "Control back in {n} s unless refused on the computer", focusOther: "Another device already asked the control back",
    controlNone: "Remote control unavailable on the host", controlPaused: "Control paused: the xdesk panel is in use on the computer (back when it loses the focus)", controlViewOnly: "View only: the host did not give the control",
    controlDenied: "The host did not give the control right.", terminalDenied: "The host did not give the terminal right.",
    proofMismatch: "The host did not prove it knows the secret of this device: connection closed.",
    exited: "process exited", copied: "Copied", fullscreenFail: "Fullscreen unavailable",
    scanNoCamera: "Camera unavailable: allow it, or type the code.", scanNotXdesk: "This QR code is not an xdesk link.",
    scanOther: "This QR code leads to another computer: ",
    keyboard: "Keyboard", paste: "Paste", trackpad: "Trackpad", direct: "Direct",
    helpTrackpad: "Trackpad (as Chrome Remote Desktop): slide to move the pointer, tap = click, two fingers tap = right click, three fingers tap = middle click, hold until the gray circle then slide = drag, two fingers slide = scroll, pinch = zoom, three fingers swipe up = keyboard, down = special keys",
    helpDirect: "Direct touch: tap where to click, double tap = double click (held on the second: select by words), slide = drag, hold until the gray circle then lift = right click, two fingers tap = right click, three fingers tap = middle click, two fingers slide = scroll, pinch = zoom, three fingers swipe up = keyboard, down = special keys",
    pastePrompt: "Text to paste on the remote computer",
    clipGet: "Copy from PC", clipSend: "Send clipboard", clipAuto: "Auto clipboard",
    clipGetTitle: "Copy the clipboard of the computer here", clipSendTitle: "Send the clipboard of this device to the computer",
    clipAutoTitle: "Copy on one side, paste on the other", clipGot: "Clipboard of the computer copied", clipSent: "Clipboard sent to the computer",
    clipEmpty: "Clipboard empty", clipCopyPrompt: "Clipboard of the computer (copy it)", clipDenied: "The host did not give the clipboard right.",
    textCut: "Text too long: only its first 16384 characters are typed",
    lineNotSent: "Not connected: the text stays in the field",
    lineNotConfirmed: "Connection lost: your text is back in the field, check what arrived",
    clipTooBig: "Clipboard too big (more than 1048576 characters): not sent",
    focusBack: "Keyboard back to the page: Tab / arrows to move, Enter to activate, back on the screen to control",
    focusScreen: "Keys go to the remote computer (Tab too): Ctrl+Alt+Shift to get them back",
    send: "Send", erase: "Erase", linePlaceholder: "Text (empty = Enter)",
};
let lang = load("lang") || ((navigator.language || "en").toLowerCase().startsWith("fr") ? "fr" : "en");

function t(key) {
    const table = I18N[lang] || {};
    if (key in table) return table[key];
    if (key in EN_TEXT) return EN_TEXT[key];
    return key;
}

// Touch screens: no native tooltip (a long press shows it and it stays on screen after the finger left), only the label
/* No native tooltip on a touch screen (it shows on a tap and stays): some phones report a hover (stylus, HyperOS
 * WebView), so the app, a coarse pointer and the first touch turn them off too; every title is then kept as the
 * aria-label only, the ones added later included
*/
let noTips = IN_APP || !!(window.matchMedia && (window.matchMedia("(hover: none)").matches || window.matchMedia("(any-pointer: coarse)").matches));

function dropTips(root) {
    for (const el of root.querySelectorAll("[title]")) {
        if (!el.getAttribute("aria-label")) el.setAttribute("aria-label", el.title);
        el.removeAttribute("title");
    }
}

function tipsOff() {
    noTips = true;
    dropTips(document);
    new MutationObserver((list) => {
        for (const m of list) {
            if (m.type === "attributes" && m.target.hasAttribute("title")) dropTips(m.target.parentNode || document);
            else for (const n of m.addedNodes) if (n.nodeType === 1) {if (n.hasAttribute("title")) dropTips(n.parentNode || document); dropTips(n);}
        }
    }).observe(document.documentElement, {subtree: true, childList: true, attributes: true, attributeFilter: ["title"]});
}

function setTip(el, text) {
    el.setAttribute("aria-label", text);
    if (noTips) el.removeAttribute("title");
    else el.title = text;
}

document.addEventListener("pointerdown", (e) => {if (e.pointerType === "touch" && !noTips) tipsOff();}, true);
if (noTips) tipsOff();

function applyLanguage() {
    document.documentElement.lang = lang;
    $("langBtn").textContent = lang.toUpperCase();
    for (const el of document.querySelectorAll("[data-i18n]")) {
        if (!el.dataset.i18nEn) el.dataset.i18nEn = el.textContent;
        const tr = (I18N[lang] || {})[el.dataset.i18n];
        el.textContent = tr !== undefined ? tr : el.dataset.i18nEn;
    }
    for (const el of document.querySelectorAll("[data-i18n-placeholder]")) {
        if (!el.dataset.i18nPlaceholderEn) el.dataset.i18nPlaceholderEn = el.placeholder;
        const tr = (I18N[lang] || {})[el.dataset.i18nPlaceholder];
        el.placeholder = tr !== undefined ? tr : el.dataset.i18nPlaceholderEn;
    }
    for (const el of document.querySelectorAll("[data-i18n-title]")) {
        const tr = (I18N[lang] || {})[el.dataset.i18nTitle];
        if (!el.dataset.i18nTitleEn) el.dataset.i18nTitleEn = el.title;
        setTip(el, tr !== undefined ? tr : el.dataset.i18nTitleEn);
    }
    if (noTips) dropTips(document);
    setStatus(state.status);
    if (typeof renderKeys === "function" && $("keysMain").childElementCount) renderKeys();
}

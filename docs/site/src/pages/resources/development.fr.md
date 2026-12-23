+++
title = "Développement"
summary = "Modes de compilation, options CMake, organisation des sources, tests, workflows et ce site."
section = "resources"
order = 2
keywords = "développement compilation debug asan optimized options cmake sources organisation tests ctest gtest workflows release docs site"
+++

## Compiler {#build}

```bash "Terminal"
make                                                 # configurer et compiler dans build/
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug         # build debug (-g -ggdb3)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Asan          # build AddressSanitizer
cmake --build build --target release                 # builds Debug, Asan et Optimized
cmake --build build --target package_release         # paquets RPM / DEB / Arch de chaque variante
cmake --build build --target get_unregistered_files  # .cpp absents de SRC / SRC_SHARED
```

| Option | Défaut | Contenu |
|---|---|---|
| `XDESK_PACKAGE_BIN` | `ON` | compiler et empaqueter l'exécutable |
| `XDESK_PACKAGE_LIB` | `OFF` | compiler et empaqueter la bibliothèque |
| `XDESK_PACKAGE_DEV` | `OFF` | empaqueter les headers et la config CMake |
| `XDESK_STABLE_RELEASE` | `OFF` | canal des paquets : stable ou `-pre` |
| `BUILD_TESTS` | `OFF` | compiler les tests unitaires |

Les backends optionnels sont détectés par CMake (`xdesk backends: dbus=... pipewire=... xtest=...`).

## Sources {#layout}

| Chemin | Contenu |
|---|---|
| `src/xdesk/core/` | `Config` (réglages, dossiers), `AuditLog` |
| `src/xdesk/security/` | `Crypto` (Argon2id, HMAC, TLS), `Certificate`, `PairingCode`, `DeviceRegistry`, `IntegrityGuard` |
| `src/xdesk/net/` | `Protocol`, `WebSocket` (RFC 6455 sur TLS), `Server` (https + api + upgrade), `Exposure` (LAN, tunnels, découverte), `Datagram` |
| `src/xdesk/host/` | `hub/` (`Host` : authentification, droits, bannissements, terminaux, réaction à l'altération), `stream/` (fil de capture, voies, contrôle de flux), `Session`, `UdpServer` |
| `src/xdesk/client/` | `Client` (épinglage, preuve, images, saisies, terminaux) |
| `src/xdesk/video/` | `frame/` (`FrameEncoder`, JPEG, tuiles), `H264`, `AvCodec`, `VideoEncoder` |
| `src/xdesk/desktop/` | `capture/` (écran), `input/` (injection, `Keymap`), `terminal/`, `Clipboard` |
| `src/xdesk/platform/` | `linux/` (capture par portail, uinput, XTest), `windows/` (DXGI, SendInput, ConPTY), `unix/` (pseudo-terminaux) |
| `src/xdesk/ui/gui/` | `host/` (panneau Qt, un fichier par page), `viewer/`, `theme/`, `TerminalWidget` + émulateur `VtScreen` |
| `src/xdesk/ui/tty/` | `host/` (panneau du terminal), `client/` (visionneuse du terminal), `ansi/` (séquences, canevas, terminal) |
| `web/`, `android/` | client web (embarqué dans le binaire), appli Android |
| `docs/site/` | sources de ce site (Markdown + générateurs `gen/`) |

## Tests {#tests}

```bash "Terminal"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
cmake --build build --parallel $(nproc)
(cd build && QT_QPA_PLATFORM=offscreen ctest --output-on-failure)
```

Un fichier de test par module dans `tests/xdesk/` : crypto (HMAC RFC 4231, Argon2id, liaison du transcript), codes d'appairage, registre, lecture / écriture du protocole, encodeur d'images (tuiles, défilement, H.264), ligne de commande, textes tapés (plan des touches, rythme, découpe), pointeur garé, infobulles.

## Ce site {#docs}

```bash "Terminal"
python3 ~/.claude/skills/better-html-doc/scripts/build_site.py --site docs/site --out docs
```

Les pages sont écrites dans `docs/` et publiées par `Docs - Pages (CD)` ; les pages des commandes et des réglages sont générées depuis `src/xdesk/Desktop-init.cpp` et `include/xdesk/core/Config.hpp`.

## Workflows et releases {#workflows}

| Workflow | Fait |
|---|---|
| `Dispatch (CI/CD)` | à chaque push de `main` ou d'un tag `v*` (pas pour `*.md` / `*.txt` / `docs/` seuls ; `CMakeLists.txt` et `cmake/` la lancent) : décide de ce qui tourne |
| `Unit Tests (CI)` | tests Linux et Windows (sous `wine`), toujours en premier |
| `Build (CI)` | vérification du build quand aucun paquet n'est construit |
| `Build - Packages (CI/CD)` | paquets Linux et `mingw64-`, signés et publiés sur `gh-pages` |
| `Release - GitHub (CD)` | la release GitHub d'un tag, depuis sa section du `CHANGELOG.md` |
| `Docs - Pages (CD)` | copie `docs/` sur `gh-pages` |

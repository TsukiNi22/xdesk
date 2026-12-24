+++
title = "Development"
summary = "Build modes, CMake options, the layout of the sources, the tests, the workflows and this site."
section = "resources"
order = 2
keywords = "development build debug asan optimized cmake options sources layout tests ctest gtest workflows release docs site"
+++

## Build {#build}

```bash "Terminal"
make                                                 # configure & build into build/
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug         # debug build (-g -ggdb3)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Asan          # AddressSanitizer build
cmake --build build --target release                 # Debug, Asan & Optimized builds
cmake --build build --target package_release         # RPM / DEB / Arch packages of every variant
cmake --build build --target get_unregistered_files  # .cpp files missing from SRC / SRC_SHARED
```

| Option | Default | Content |
|---|---|---|
| `XDESK_PACKAGE_BIN` | `ON` | build and package the executable |
| `XDESK_PACKAGE_LIB` | `OFF` | build and package the library |
| `XDESK_PACKAGE_DEV` | `OFF` | package the headers and the CMake config |
| `XDESK_STABLE_RELEASE` | `OFF` | package channel: stable or `-pre` |
| `BUILD_TESTS` | `OFF` | build the unit tests |

The optional backends are detected by CMake (`xdesk backends: dbus=... pipewire=... xtest=...`).

## Sources {#layout}

| Path | Content |
|---|---|
| `src/xdesk/core/` | `Config` (settings, folders), `AuditLog` |
| `src/xdesk/security/` | `Crypto` (Argon2id, HMAC, TLS), `Certificate`, `PairingCode`, `DeviceRegistry`, `IntegrityGuard` |
| `src/xdesk/net/` | `Protocol`, `WebSocket` (RFC 6455 over TLS), `Server` (https + api + upgrade), `Exposure` (LAN, tunnels, discovery), `Datagram` |
| `src/xdesk/host/` | `hub/` (`Host`: auth, rights, bans, terminals, tamper reaction), `stream/` (capture thread, lanes, flow control), `Session`, `UdpServer` |
| `src/xdesk/client/` | `Client` (pinning, proof, frames, inputs, terminals) |
| `src/xdesk/video/` | `frame/` (`FrameEncoder`, JPEG, tiles), `H264`, `AvCodec`, `VideoEncoder` |
| `src/xdesk/desktop/` | `capture/` (screen), `input/` (injection, `Keymap`), `terminal/`, `Clipboard` |
| `src/xdesk/platform/` | `linux/` (portal capture, uinput, XTest), `windows/` (DXGI, SendInput, ConPTY), `unix/` (pseudo terminals) |
| `src/xdesk/ui/gui/` | `host/` (Qt panel, one file per page), `viewer/`, `theme/`, `TerminalWidget` + `VtScreen` emulator |
| `src/xdesk/ui/tty/` | `host/` (terminal panel), `client/` (terminal viewer), `ansi/` (escapes, canvas, terminal device) |
| `web/`, `android/` | web client (embedded in the binary), Android app |
| `docs/site/` | sources of this site (Markdown + `gen/` generators) |

## Tests {#tests}

```bash "Terminal"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
cmake --build build --parallel $(nproc)
(cd build && QT_QPA_PLATFORM=offscreen ctest --output-on-failure)
```

One test file per module in `tests/xdesk/`: crypto (RFC 4231 HMAC, Argon2id, transcript binding), pairing codes, registry, protocol reader / writer, frame encoder (tiles, scroll, H.264), command line, texts typed (key plan, pacing, split), parked pointer, tooltips.

## This site {#docs}

```bash "Terminal"
python3 ~/.claude/skills/better-html-doc/scripts/build_site.py --site docs/site --out docs
```

The pages are written in `docs/` and published by `Docs - Pages (CD)`; the commands and settings pages are generated from `src/xdesk/Desktop-init.cpp` and `include/xdesk/core/Config.hpp`.

## Workflows and releases {#workflows}

| Workflow | Does |
|---|---|
| `Dispatch (CI/CD)` | on every push of `main` or a tag `v*` (not `*.md` / `*.txt` / `docs/` only; `CMakeLists.txt` and `cmake/` run it): decides what runs |
| `Unit Tests (CI)` | Linux and Windows (under `wine`) tests, always first |
| `Build (CI)` | build check when no package is built |
| `Build - Packages (CI/CD)` | Linux and `mingw64-` packages, signed and published on `gh-pages` |
| `Release - GitHub (CD)` | the GitHub release of a tag, from its section of `CHANGELOG.md` |
| `Docs - Pages (CD)` | copies `docs/` on `gh-pages` |

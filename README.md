<div align="center">

<img src="resources/icons/app_logo.svg" alt="Moodboost logo" width="112" height="112" />

# Moodboost

### A private desktop space for mood tracking, journaling, and quiet reflection. Built with Qt 6 and C++23.

[![Build & Package](https://img.shields.io/github/actions/workflow/status/thisisarnabdas/Moodboost/build-and-release.yml?style=for-the-badge&logo=github&label=Builds&color=41CD52)](https://github.com/thisisarnabdas/Moodboost/actions/workflows/build-and-release.yml)
[![GPL-3.0-or-later](https://img.shields.io/badge/License-GPLv3-2EA043?style=for-the-badge&logo=gnu)](LICENSE)
[![Qt 6.12](https://img.shields.io/badge/Qt-6.12.0-41CD52?style=for-the-badge&logo=qt&logoColor=white)](https://www.qt.io/)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](#build-from-source)
[![ChatGuard](https://img.shields.io/badge/Local_Moderation-ChatGuard-0F766E?style=for-the-badge&logo=shield&logoColor=white)](https://github.com/thisisarnabdas/chatguard)

**No accounts. No ads. No tracking. Everything stays on your computer.**

[What changed](#what-changed-in-the-overhaul) &middot; [Screenshots](#screenshots) &middot; [Features](#everything-inside) &middot; [ChatGuard](#chatguard) &middot; [Download](#download-and-run) &middot; [Build](#build-from-source)

</div>

## Screenshots

| Light theme | Dark theme |
| :---: | :---: |
| <img src="docs/screenshots/light-home.png" width="480" alt="Moodboost Home in light theme" /> | <img src="docs/screenshots/dark-home.png" width="480" alt="Moodboost Home in dark theme" /> |
| <img src="docs/screenshots/light-journal.png" width="480" alt="Mood Journal in light theme" /> | <img src="docs/screenshots/dark-journal.png" width="480" alt="Mood Journal in dark theme" /> |
| <img src="docs/screenshots/light-analytics.png" width="480" alt="Analytics in light theme" /> | <img src="docs/screenshots/dark-analytics.png" width="480" alt="Analytics in dark theme" /> |
| <img src="docs/screenshots/light-library.png" width="480" alt="Wellness Library in light theme" /> | <img src="docs/screenshots/dark-library.png" width="480" alt="Wellness Library in dark theme" /> |
| <img src="docs/screenshots/light-tasks.png" width="480" alt="To-Do and Focus Timer in light theme" /> | <img src="docs/screenshots/dark-tasks.png" width="480" alt="To-Do and Focus Timer in dark theme" /> |
| <img src="docs/screenshots/light-games.png" width="480" alt="Mindfulness and Games in light theme" /> | <img src="docs/screenshots/dark-games.png" width="480" alt="Mindfulness and Games in dark theme" /> |
| <img src="docs/screenshots/light-companion.png" width="480" alt="AI Companion in light theme" /> | <img src="docs/screenshots/dark-companion.png" width="480" alt="AI Companion in dark theme" /> |
| <img src="docs/screenshots/light-tor.png" width="480" alt="Anonymous Group Chat over Tor in light theme" /> | <img src="docs/screenshots/dark-tor.png" width="480" alt="Anonymous Group Chat over Tor in dark theme" /> |
| <img src="docs/screenshots/light-profile.png" width="480" alt="Profile and Settings in light theme" /> | <img src="docs/screenshots/dark-profile.png" width="480" alt="Profile and Settings in dark theme" /> |

## What changed in the overhaul

Moodboost used to be a Qt Widgets app backed by SQLCipher, Botan, and llama.cpp. The new version keeps the same calm desktop idea and replaces almost everything underneath. The result is smaller and fits better on modest hardware.

### A native Qt Quick interface

Every screen is now QML. Long pages use native `ListView` and `ScrollView` controls instead of hand-built scrolling, page transitions run on the render thread, and the default window opens at 1100x780 so the left sidebar fits without scrolling. Moodboost ships with automatic, light, and dark themes, text sizes from 85% to 150%, reduced-motion support, and English, Spanish, and Bengali translations.

The interface also got a full visual pass: calmer spacing, consistent cards and pills, a redesigned AI Companion with prompt chips and an animated typing state, and a cleaner Tor chat layout.

### A single-file JWE vault

The old encrypted database is gone. A journal is now one JWE file written with cjose, Jansson, and OpenSSL 3. It uses `PBES2-HS512+A256KW` key wrapping and `A256GCM` content encryption, with PBKDF2-SHA512 at 600,000 iterations by default (accepted range: 300,000 to 1,000,000).

Writes are debounced and encrypted on a worker thread. Lock, backup, passphrase changes, and app exit still flush synchronously. Theme, language, and text-size preferences live in the authenticated protected header so the unlock screen can style itself before decryption. Backups are encrypted vault files, and secure wipe removes the vault after confirmation. SQLCipher, SQLite, Botan, GPG, and the old plaintext metadata paths are gone.

### AI that runs on your machine

The companion runs on MNN 3.6.2, compiled as a CPU-only static library with the rest of the app's minimal dependency stack. The model is downloaded from inside the app when you choose to enable it and is never bundled in the installer. Conversations stay in memory for the session and are cleared on New Chat, Clear Chat, lock, or exit.

Replies pass through a deterministic sanitizer that removes em dashes, affirmations rotate through focus themes and avoid recent repeats, and crisis phrases route to support resources instead of being treated as rule breaking. The old llama.cpp runtime is removed.

### A calmer, safer Tor room

Anonymous Group Chat has a new layout: connection header with one pill-shaped Connect button, privacy notice, chat panel, participant sidebar, and a fixed composer. The Connect button fills with real setup progress while Tor starts, then fills red while disconnecting. Bootstrapping progress lives in the status line and button fill instead of a separate progress card.

The chat stays ephemeral. Messages, participants, and aliases live in memory and disappear when you disconnect or lock Moodboost. Local moderation checks every outgoing and incoming message before it appears.

### ChatGuard

Mood moderation moved into a small local classifier called [ChatGuard](https://github.com/thisisarnabdas/chatguard). The shipped model is a 1.28 MB hashed TF-IDF + logistic regression file with 80,000 features, running on a worker thread. It blocks links, phone numbers, and email addresses with a notice only, blocks severe abuse with a seven-day chat lock, and keeps per-sender mute and block lists local.

The model was retrained with permissively licensed Bengali and Banglish corpora (CC BY 4.0) so common slurs and spelling variants are caught without a runtime blocklist. Full attribution and training steps are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

### A smaller base

The app links only what it uses: Qt 6.12, OpenSSL 3, vendored cjose and Jansson, and static MNN. Third-party libraries dead-strip at link time, resources are split and compressed, and CMake offers opt-in LTO, unity builds, PCH, and ccache. A single build script runs 10 Qt Test suites plus an architecture check that enforces module boundaries, dependency direction, and legacy-removal rules.

## Everything inside

| | Feature | What it does |
| :---: | :--- | :--- |
| <img src="resources/icons/readme/mood.svg" width="42" height="42" alt="" /> | **Mood Journal and charts** | Check in with 12 emotions, add private notes, build streaks, unlock milestone badges, and review only your own mood history. |
| <img src="resources/icons/readme/library.svg" width="42" height="42" alt="" /> | **Wellness Library** | Search free books, quotes, music, talks, and videos from the Internet Archive by mood. Off by default; cached items stay in your vault. |
| <img src="resources/icons/readme/tasks.svg" width="42" height="42" alt="" /> | **Tasks and focus timer** | Keep daily tasks in Today, Upcoming, and Completed views with tags, due dates, and a built-in Pomodoro timer. |
| <img src="resources/icons/readme/breathing.svg" width="42" height="42" alt="" /> | **Breathing and gratitude** | Follow Box Breathing or 4-7-8 breathing, and keep a gratitude journal with 60 prompts. |
| <img src="resources/icons/readme/games.svg" width="42" height="42" alt="" /> | **Six offline games** | Snake, Tic Tac Toe, Memory Match, 2048, Minesweeper, and Tetris with gentle sound effects and optional mood-aware pacing. |
| <img src="resources/icons/readme/ai.svg" width="42" height="42" alt="" /> | **On-device AI Companion** | A private listening space that runs locally, works offline after one model download, and clears its transcript on lock or exit. |
| <img src="resources/icons/readme/tor.svg" width="42" height="42" alt="" /> | **Anonymous Tor chat** | A shared room over Tor with random aliases, local moderation, and no saved history. Off until you enable it. |
| <img src="resources/icons/readme/care.svg" width="42" height="42" alt="" /> | **Gentle care** | 300 daily affirmations, optional reminders, a private quick note, and crisis and support helplines by country. |

## Privacy and security

> [!TIP]
> Your journal is encrypted on your device. Moodboost has no accounts, no analytics, and no ads.

- **One encrypted file per journal.** No plaintext database, no sidecar metadata.
- **Automatic locking.** Lock manually, after idle time, or when the window is minimized.
- **Encrypted backups.** Export and import backups without leaving them readable.
- **Optional network features stay off until you turn them on.** Internet Archive search and Tor chat are disabled by default. The AI model downloads only when you ask for it.
- **Local moderation.** ChatGuard runs on the same machine and keeps no message contents.

## ChatGuard

[ChatGuard](https://github.com/thisisarnabdas/chatguard) is the local moderation engine used by Moodboost's Tor chat. It ships in its own repository with the C++ engine, the `chatguard_stage1.bin` model, the Python training pipeline, golden vectors, and adversarial tests.

Highlights:

- 1.28 MB hashed TF-IDF + logistic regression model (80,000 features) in a small custom binary format
- Word 1-2 and character 3-6 n-grams for English, Bengali script, and Banglish
- Advisory nudge at 0.45 and block threshold at 0.85
- Contact-info guard for links, phone numbers, and email addresses before scoring
- Anti-evasion views for leetspeak, spacing, punctuation, homoglyphs, and Banglish spelling variants
- Optional Stage 2 ONNX classifier, off by default
- No network access and no built-in slur list

## Download and run

Builds are produced by GitHub Actions on every push to `main` and on version tags. Check the [Releases](https://github.com/thisisarnabdas/Moodboost/releases) page or the latest workflow artifacts.

| Platform | File | How to start |
| :--- | :--- | :--- |
| Windows x64 | `Moodboost-<version>-Windows-x64-Setup.exe` | Run the installer and follow the steps. No administrator password is needed. |
| Linux x86_64 | `Moodboost-<version>-anylinux-x86_64.AppImage` | Make it executable and run it. Bundles Qt, Tor, and the media plugins. |

```bash
chmod +x Moodboost-*-x86_64.AppImage
./Moodboost-*-x86_64.AppImage
```

The Windows build uses MSYS2 CLANG64 with Clang and lld and bundles the official Tor Expert Bundle. The Linux AppImage is built on Arch with Clang and lld and bundles Tor through its packaging scripts. The AI model is downloaded separately from inside the app.

## Build from source

### Requirements

- Qt **6.12.0** exactly (`Core`, `Gui`, `Svg`, `Network`, `Multimedia`, `Concurrent`, `LinguistTools`, `Qml`, `Quick`, `QuickControls2`, `QuickLayouts`, `QuickDialogs2`, `Test`, `LabsPlatform`)
- C++23 compiler with Clang and lld
- CMake 3.22 or newer, Ninja
- OpenSSL 3 development files
- Python 3 with `numpy`, `scipy`, `scikit-learn` when retraining ChatGuard
- Network access on the first configure so CMake can fetch MNN 3.6.2

### Windows (MSYS2 CLANG64)

```powershell
$env:PATH = "C:\msys64\clang64\bin;C:\msys64\usr\bin;$env:PATH"

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ `
  -DCMAKE_C_FLAGS="-fuse-ld=lld" -DCMAKE_CXX_FLAGS="-fuse-ld=lld"

cmake --build build --parallel 8

$env:QT_QPA_PLATFORM = "offscreen"
ctest --test-dir build --output-on-failure
python tools/check_architecture.py
```

Build the NSIS installer after the app builds:

```powershell
makensis.exe /DAPP_VERSION="2.0.1" packaging\windows\moodboost.nsi
```

### Linux

The AppImage build uses the scripts in `packaging/linux/`:

```bash
/bin/sh ./packaging/linux/get-dependencies.sh
/bin/sh ./packaging/linux/make-appimage.sh
```

Both scripts expect Qt 6.12.0 and produce `dist/Moodboost-<version>-anylinux-x86_64.AppImage`.

### CMake options

| Option | Default | Purpose |
| :--- | :--- | :--- |
| `MOODBOOST_IA_COLLECTION` | `moodboost_wellness` | Internet Archive collection identifier |
| `MOODBOOST_FEEDBACK_EMAIL` | `feedback@moodboost.example.org` | Recipient for user-reviewed mailto feedback |
| `MOODBOOST_TOR_CHAT_HOST` | OFTC v3 `.onion` | Default Tor relay host |
| `MOODBOOST_TOR_CHAT_PORT` | `6667` | Default Tor relay port |
| `MOODBOOST_TOR_CHAT_CHANNEL` | `moodboost-community` | Fixed group chat channel |
| `MOODBOOST_BUILD_TESTS` | `ON` | Build the Qt Test suites |
| `CHATGUARD_ENABLE_STAGE2` | `OFF` | Build the optional ONNX Stage 2 classifier |
| `MOODBOOST_ENABLE_LTO` | `OFF` | Release ThinLTO builds |
| `MOODBOOST_ENABLE_UNITY` | `OFF` | CMake unity builds for stable modules |
| `MOODBOOST_ENABLE_PCH` | `OFF` | Precompiled headers per target |
| `MOODBOOST_ENABLE_CCACHE` | `OFF` | Use ccache when available |

### Project layout

```text
ai_companion/       MNN-based on-device companion runtime and QML gate
moderation/         ChatGuard engine, model, training pipeline, and tests
qml/                Qt Quick interface for every screen and dialog
resources/          icons, fonts, sounds, model registry, curated JSON
src/
  ai_helpers/       prompt building, safety filters, companion helpers
  app_support/      single-instance guard
  content/          archive service and media helpers
  data/             encrypted repositories and item models
  foundation/       shared types
  games_logic/      breathing, gratitude, and six game engines
  tor/              Tor daemon manager, chat service, moderation policy
  ui_qml/           QML bridges and theme/service bindings
  vault/            JWE vault, crypto, secure buffers
  wellness/         affirmations, streaks, reminders, idle lock
tests/              Qt Test suites (security, repositories, services, games,
                    ai, tor, moderation, companion, user journey, qml)
third_party/        vendored cjose and Jansson
tools/              architecture checker and training helpers
packaging/          Windows NSIS and Linux AppImage packaging
translations/       English, Spanish, and Bengali Qt Linguist files
```

## License

Copyright (C) 2026 Arnab Das.

Distributed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`). See [LICENSE](LICENSE) for the full text and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for component and dataset attributions.

<div align="center">

Copyright &copy; 2026 **Arnab Das**. Licensed under GPL-3.0-or-later.

</div>

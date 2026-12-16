# BB Pets

**English** · [Русский](README.ru.md) · [Download for macOS and Windows](https://github.com/xsharov/bb-pets/releases/latest)

Follow [BB](https://github.com/get-bb/bb) and local Codex threads in the ChatGPT desktop app with one pet. A card tells you when an agent needs an answer, hits an error or finishes work. Click it to return to the conversation in its app.

<p align="center">
  <img src="docs/harnesses.png" alt="Pip with sample BB and Codex cards and two new-chat buttons in light and dark mode" width="90%">
</p>

BB Pets comes with Pip, the blue courier pictured here. You can also use your own Codex pet. The screenshots show sample threads on Windows.

## Install

Use BB Desktop 0.52.0 or later on **macOS 13 or later** (Apple Silicon or Intel) or **Windows 10 or 11 x64**. The companion runs on the computer hosting the BB server, so it needs an interactive desktop there.

With Git available to BB, look for **BB Pets** by **xsharov** in [BB Community](https://getbb.app/marketplace/desktop-pets) or run `bb plugin install desktop-pets@bb-community`. For a direct GitHub install, use Terminal on macOS or PowerShell on Windows.

```sh
bb plugin install "git:https://github.com/xsharov/bb-pets.git@semver:0.x"
bb desktop-pets status
```

If `bb` is missing from your PATH, replace it with `"$HOME/.bb/bin/bb"` on macOS or `& "$HOME\.bb\bin\bb.cmd"` in PowerShell.

Use `bb plugin update desktop-pets` to update. Keep `@semver:0.x` in the GitHub install command so BB selects a release with both native builds.

### Install from a ZIP

1. Download **bb-pets-0.6.3-macos-universal.zip** or **bb-pets-0.6.3-win-x64.zip** from [Releases](https://github.com/xsharov/bb-pets/releases/latest).
2. Extract the ZIP to a permanent folder. BB loads this folder in place.
3. Open Terminal or PowerShell in the folder containing `package.json` and run `bb plugin install .`.

BB starts the pet automatically and stops it when you disable the plugin. On macOS, leave `BBPets.app` in the plugin’s `bin` folder. BB launches it and sends thread updates over standard input. The Mac app is signed ad hoc and has not been notarized by Apple. The Windows executable is unsigned. Neither ZIP requires a separate runtime or build tools.

## Multi Harness

BB is selected by default. To follow both apps, open **Settings → Installed plugins → BB Pets → Follow Harness** and check **Codex** alongside **BB**. You can also right-click the pet and choose **Follow Harness**. Changes take effect immediately.

Cards from both apps share one stack. The faint **bb** or **Codex** pattern on each card identifies its source. To start a new chat, click **bb** on the left or the **Codex cloud** in the middle. The button on the right controls the stack.

| Compact stack | Titles hidden | Cards hidden |
| :---: | :---: | :---: |
| ![Pip with a BB question on top and the Codex new-chat button highlighted](docs/multi-harness-stack.png) | ![BB is working and Codex is done, with both thread titles hidden](docs/multi-harness-private.png) | ![Two new-chat buttons and a bell showing three hidden notifications](docs/multi-harness-hidden.png) |
| Hover to expand up to four cards. Scroll for more. | Turn off **Show thread titles on the desktop** to keep just the app names and statuses. | Click the bell to restore cards from both apps. |

For Codex alone, check **Codex** first, then uncheck **BB**. With either app selected on its own, the pencil starts a chat there. Keep BB running because it hosts the plugin in every mode.

## Using the pet

Click the **paw** at the bottom of the BB sidebar to hide or show the pet. It also reopens the pet after you close it from its menu. If the paw is missing, check the **…** menu in the same row. The plugin must be enabled for the button to appear.

| Action | Result |
| --- | --- |
| Click a notification | Open its thread in connected BB clients or in the local ChatGPT desktop app |
| Hover over the stack | Expand up to four notifications, then scroll through the rest |
| Click × | Dismiss this turn |
| Right-click a notification | Open, dismiss or mute that thread |
| Click the arrow or bell on the right | Hide or restore the stack. The bell shows the number of hidden thread notifications |
| Click the pet | Bring BB forward, or open Codex if it is the only selection |
| Drag the pet | Move it and remember its position on this monitor |
| Release while holding Alt or Option | Snap to a corner or the middle of a screen edge |
| Right-click the pet | Select a pet, folder, size or language, toggle activity and cursor tracking, or unmute threads |
| Control+Option+P on Mac or Ctrl+Alt+P on Windows | Hide or show the pet if the shortcut is available. You can also restore it from the menu bar or system tray |

Blue means work in progress, orange means input or a host connection is needed, red means a failure, and green means an unread result. Reading a result clears its card. Error notifications expire after an hour and completed results after seven days. The desktop menu supports English and Russian.

## Pets and settings

On first launch the plugin reads the selected pet and size from Codex when available. It looks for local pets in `~/.bb/pets`, `~/.codex/pets` and `~/.claude/pets` in that order. Change the source in **Pets folder**. Pip is available in every folder. A custom pet is a directory containing `pet.json` and a PNG or WebP spritesheet. Both 8×9 and 8×11 sheets are supported. The last two rows of a v2 sheet let the pet look toward the pointer.

The experimental [v2-plus format](docs/v2-plus.md) uses a 24×11 sheet (4608×2288 px). All nine animations share a single duration for their 24 frames. The default is 6.6 seconds per cycle, including idle. The last two rows hold 48 gaze directions. Add `"spriteVersion": "v2-plus"` to `pet.json` to validate the grid when loading. BB Pets also recognizes the grid by its dimensions.

**Settings → Installed plugins → BB Pets** controls the light, dark or system theme and whether thread titles appear. Hide titles before sharing your screen. The pet menu manages the remaining preferences. These are stored in the plugin’s files directory, normally `~/.bb/plugins/desktop-pets/files/settings.json`.

```sh
bb desktop-pets status
bb desktop-pets hide
bb desktop-pets show
bb plugin disable desktop-pets
bb plugin enable desktop-pets
```

Use `bb desktop-pets show` after closing the pet from its menu. To upgrade a ZIP installation, extract the next release to a new folder and run `bb plugin install .` there. To remove the plugin and its settings, run `bb plugin remove desktop-pets`. The extracted folder remains on disk.

## How it works

The TypeScript service uses the [BB plugin SDK](https://github.com/get-bb/bb/tree/main/packages/plugin-sdk) for BB threads. The native process receives IDs, optional titles, timestamps and status data over standard input. Title privacy applies to both apps. The plugin does not fetch transcripts, install hooks or change Claude or Codex settings.

**Codex support is experimental.** Enable it on the computer running ChatGPT Desktop. BB Pets reads local thread metadata, turn status and read receipts from `state_5.sqlite` and `thread_history_1.sqlite` in `CODEX_HOME` (normally `~/.codex`). It opens both indexes read-only and checks for changes every 1.5 seconds. These internal formats may change. It skips archived, attached and BB-originated threads. Codex actions use the registered `codex://` links.

When an existing [Codex App Server](https://developers.openai.com/codex/app-server/) control socket is available, BB Pets also checks for approval and input requests. Windows uses the local Codex CLI proxy for this connection. If the desktop app keeps its server private, a waiting thread may still say **Working**. BB Pets does not launch a second server.

The C++20 overlay is adapted from [Claude Pets](https://github.com/xsharov/claude-pets/tree/9ee4ec240e9151f13b9f9ef7c5d661d4e719d9ef) under the [MIT license](LICENSE). It uses Direct2D on Windows and AppKit/Core Animation on macOS.

## Build and test

Use Node.js 24 and BB 0.52.0 with its CLI. Windows builds require Visual Studio 2022 or Build Tools with MSVC x64, the Windows SDK, CMake and Ninja. On macOS, use Xcode Command Line Tools with the macOS 14 SDK or newer and CMake 3.24+. The build checks both architectures and verifies the app signature.

```sh
npm ci
npm run typecheck
npm test
npm run build
npm run test:overlay
npm run package
```

The build produces the native companion in `bin/` and the BB server and app bundles in `dist/`. The overlay test briefly displays sample threads with isolated preferences. The packaging command writes a ZIP to `release/`. To install from source, run `bb plugin install .` after building. Disable the plugin before rebuilding an in-use Windows executable.

To prepare a release, build and test the same version on both platforms. Put both ZIPs in `release/` on the Windows build machine. Run `npm run release:tag` from the clean source commit. The tag points to a separate commit containing the Windows executable and the signed Mac app. The macOS workflow also produces a tested ZIP for each push to `master`.

Run `node tools/make-pip.mjs` to regenerate the original sprite sheet and desktop icons.

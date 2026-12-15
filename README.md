# BB Pets

**English** · [Русский](README.ru.md) · [Download for macOS and Windows](https://github.com/xsharov/bb-pets/releases/latest)

An animated desktop companion for [BB](https://github.com/get-bb/bb). Watch your agents work, spot a question or a failed run and click a notification to return to its thread. BB Pets works across providers and uses the pets you already have in Codex.

<p align="center">
  <img src="docs/macos-light.png" alt="Pip with four sample BB notifications in Russian on macOS in light mode" width="44%">
  <img src="docs/macos-dark.png" alt="The same stack in English on macOS in dark mode" width="44%">
</p>

Pip, a tiny blue courier, comes with the plugin. The screenshots show sample threads on macOS. See the [Windows desktop](docs/desktop.png) and [expanded notifications](docs/notifications.png).

## Install

Use BB Desktop 0.52.0 or later on **macOS 13 or later** (Apple Silicon or Intel) or **Windows 10 or 11 x64**. The companion runs on the computer hosting the BB server, so it needs an interactive desktop there.

With Git available to BB, look for **BB Pets** by **xsharov** in [BB Community](https://getbb.app/marketplace/desktop-pets) or run `bb plugin install desktop-pets@bb-community`. For a direct GitHub install, use Terminal on macOS or PowerShell on Windows.

```sh
bb plugin install "git:https://github.com/xsharov/bb-pets.git@semver:0.x"
bb desktop-pets status
```

If `bb` is missing from your PATH, replace it with `"$HOME/.bb/bin/bb"` on macOS or `& "$HOME\.bb\bin\bb.cmd"` in PowerShell.

Use `bb plugin update desktop-pets` to update. Keep the version selector in the GitHub command. Release tags starting at v0.4.0 contain both native builds. The development branch requires a native build.

### Upgrading from BB Pets 0.1 or 0.2

BB Pets now uses the ID `desktop-pets`. A separate community plugin owns `pets`. Check `bb plugin source pets` before migrating. Follow these steps only for an older installation of **xsharov/bb-pets**.

1. Note the theme and title privacy settings, then run `bb plugin disable pets` to stop the old companion.
2. To keep the pet and its position, copy `~/.bb/plugins/pets/files/settings.json` into `~/.bb/plugins/desktop-pets/files/`. Create the destination directory if needed. Keep any existing settings there.
3. Install BB Pets using one of the methods on this page and restore your theme and title preferences. Check `bb desktop-pets status`.

### Install from a ZIP

1. Download **bb-pets-0.5.0-macos-universal.zip** or **bb-pets-0.5.0-win-x64.zip** from [Releases](https://github.com/xsharov/bb-pets/releases/latest).
2. Extract the ZIP to a permanent folder. BB loads this folder in place.
3. Open Terminal or PowerShell in the folder containing `package.json` and run `bb plugin install .`.

BB starts the pet automatically and stops it when you disable the plugin. On macOS, leave `BBPets.app` in the plugin’s `bin` folder. BB launches it and sends thread updates over standard input. The Mac app is signed ad hoc and has not been notarized by Apple. The Windows executable is unsigned. Neither ZIP requires a separate runtime or build tools.

## Using the pet

Click the **paw** at the bottom of the BB sidebar to hide or show the pet. It also reopens the pet after you close it from its menu. If the paw is missing, check the **…** menu in the same row. The plugin must be enabled for the button to appear.

| Action | Result |
| --- | --- |
| Click a notification | Open its thread in connected BB clients and bring BB Desktop forward |
| Hover over the stack | Expand up to four notifications, then scroll through the rest |
| Click × | Dismiss this turn |
| Right-click a notification | Open, dismiss or mute that thread |
| Click the pencil under the pet | Open the new thread composer in connected BB clients and focus the prompt |
| Click the arrow or bell next to the pencil | Hide or restore the stack. The bell shows the number of hidden thread notifications |
| Click the pet | Bring BB Desktop forward |
| Drag the pet | Move it and remember its position on this monitor |
| Release while holding Alt or Option | Snap to a corner or the middle of a screen edge |
| Right-click the pet | Select a pet, folder, size or language, toggle activity and cursor tracking, or unmute threads |
| Control+Option+P on Mac or Ctrl+Alt+P on Windows | Hide or show the pet if the shortcut is available. You can also restore it from the menu bar or system tray |

Blue means work in progress, orange means input or a host connection is needed, red means a failure, and green means an unread result. Read results are cleared by BB. Error notifications expire after an hour and completed results after seven days. The desktop menu supports English and Russian.

## Pets and settings

On first launch the plugin reads the selected pet and size from Codex when available. It looks for local pets in `~/.bb/pets`, `~/.codex/pets` and `~/.claude/pets` in that order. Change the source in **Pets folder**. Pip is available in every folder. A custom pet is a directory containing `pet.json` and a PNG or WebP spritesheet. Both 8×9 and 8×11 sheets are supported. The last two rows of a v2 sheet let the pet look toward the pointer.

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

The TypeScript service uses the [BB plugin SDK](https://github.com/get-bb/bb/tree/main/packages/plugin-sdk) to read thread summaries, subscribe to changes and open selected threads. BB sends the open request to connected clients. The native process receives IDs, optional titles, timestamps and status data over standard input. It never needs a BB token, a network listener or provider hooks. The plugin does not fetch transcripts or change Claude or Codex settings.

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

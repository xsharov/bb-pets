# BB Pets

**English** · [Русский](README.ru.md) · [Download for macOS and Windows](https://github.com/xsharov/bb-pets/releases/latest)

Follow [BB](https://github.com/get-bb/bb) and local or remote Codex threads in the ChatGPT desktop app with one pet. A card tells you when an agent needs an answer, hits an error or finishes work. Click it to return to the conversation in its app.

<p align="center">
  <img src="docs/harnesses.png" alt="Pip with sample BB and Codex cards and two new-chat buttons in light and dark mode" width="90%">
</p>

BB Pets includes Pip, the blue courier pictured here, and a selection of pets for [v2-plus mode](#smooth-animation-v2-plus). You can also use your own Codex pet. The screenshots show sample threads on Windows.

## Install

### Codex Pets without BB

Use **Codex Pets** for local and remote Codex threads in the ChatGPT desktop app. The ZIP includes the same pets as BB Pets and the runtime. You can install it without BB, Git or a separate copy of Node.js.

- **Windows x64** · Extract [codex-pets-0.13.1-win-x64.zip](https://github.com/xsharov/bb-pets/releases/download/v0.13.1/codex-pets-0.13.1-win-x64.zip) to a permanent folder. Keep `resources` next to **Codex Pets.exe** and double-click the executable.
- **Mac (Apple Silicon or Intel)** · Extract [codex-pets-0.13.1-macos-universal.zip](https://github.com/xsharov/bb-pets/releases/download/v0.13.1/codex-pets-0.13.1-macos-universal.zip), move **Codex Pets.app** to Applications and open it.

Click the pet to open Codex, the pencil to start a new thread or a card to return to its thread. Cards have a plain background. Right-click the pet and open **Settings → Notifications** for **Notification theme** and **Show thread titles**. The app uses your Codex pets in `CODEX_HOME/pets` (normally `~/.codex/pets`) and has no harness selector.

Choose **Close split** before updating the app. Settings are kept separately in `%APPDATA%\CodexPets\settings.json` on Windows or `~/Library/Application Support/CodexPets/settings.json` on macOS. To avoid duplicate notifications, follow Codex in only one copy. The Windows executable is unsigned. The Mac app is signed ad hoc and has not been notarized by Apple.

### BB Pets plugin

Use BB Desktop 0.52.0 or later on **macOS 13 or later** (Apple Silicon or Intel) or **Windows 10 or 11 x64**. Enable BB Pets on the built-in server of the computer where you want the pet.

With Git available to BB, look for **BB Pets** by **xsharov** in [BB Community](https://getbb.app/marketplace/desktop-pets) or run `bb plugin install desktop-pets@bb-community`. For a direct GitHub install, use Terminal on macOS or PowerShell on Windows.

```sh
bb plugin install "git:https://github.com/xsharov/bb-pets.git@semver:0.x"
bb desktop-pets status
```

If `bb` is missing from your PATH, replace it with `"$HOME/.bb/bin/bb"` on macOS or `& "$HOME\.bb\bin\bb.cmd"` in PowerShell.

Use `bb plugin update desktop-pets` to update. Keep `@semver:0.x` in the GitHub install command so BB selects a release with both native builds.

### Install the BB plugin from a ZIP

1. Download **bb-pets-0.13.1-macos-universal.zip** or **bb-pets-0.13.1-win-x64.zip** from [Releases](https://github.com/xsharov/bb-pets/releases/latest).
2. Extract the ZIP to a permanent folder. BB loads this folder in place.
3. Open Terminal or PowerShell in the folder containing `package.json` and run `bb plugin install .`.

BB starts the pet automatically and stops it when you disable the plugin. On macOS, leave `BBPets.app` in the plugin’s `bin` folder. BB launches it and sends thread updates over standard input. The Mac app is signed ad hoc and has not been notarized by Apple. The Windows executable is unsigned. Neither ZIP requires a separate runtime or build tools.

## Switching BB servers

Install or update BB Pets on both the built-in server and each remote server you use. Start with the built-in server, then choose a custom address or BB Connect in **Desktop Settings → Server**. Your local pet replaces its BB cards with the selected server’s current threads. Switching BB servers leaves Codex cards unchanged. The paw controls the pet on this computer, and a remote BB card opens in this BB Desktop session.

**On Mac**, after updating both plugins, open **This Mac** once, switch to your remote server and let the pet connect. BB remembers on this Mac that the paw can start the local service for that server. The next time BB opens directly on the remote server, click the paw. If BB asks, allow it to open `bb-pets://start-local`. This starts the Mac’s built-in server and its enabled plugins while your window stays on the remote server. The server started this way stops when you quit BB Desktop.

If you haven’t connected before or the pet is unavailable, select **Desktop Settings → Server → This Mac** (**This Computer** on Windows), then switch back. To change which apps you follow, right-click the local pet and open **Settings → Notifications**. A remote title appears only when both servers allow titles.

The local plugin checks BB Desktop’s `server-target.json` and accepts a WebSocket connection on `127.0.0.1:47386` only from the selected remote origin. The signed-in BB window sends notification metadata through this connection. The plugin does not copy session cookies or sign in separately.

## Multi Harness

The BB plugin follows BB by default. To follow both apps, open **Settings → Installed plugins → BB Pets → Follow Harness** and check **Codex** alongside **BB**. You can also right-click the pet and choose **Settings → Notifications**. Changes take effect immediately.

Cards from both apps share one stack. The faint **bb** or **Codex** pattern on each card identifies its source. To start a new chat, click **bb** or the **Codex cloud**. The rightmost button controls the stack.

While following Codex, open **Settings → Notifications** on the pet and turn on **Show Dots button**. Click the Dots icon between Codex and the stack control to open Dots in Codex. The option is off by default. If you stop following Codex, both the shortcut and the setting disappear. Your preference is saved.

To start speaking with the same click, also check **Start dictation in Dots**. This option starts off. The pet waits up to five seconds for the Dots message field and presses **Dictate** once. Stop or cancel in Dots. The pet never sends a message or handles audio. Codex needs microphone access. On macOS, the pet also needs Accessibility access. If the pet cannot identify the focused Dots field and its dictation control, it leaves Dots open for manual input.

| Compact stack | Titles hidden | Cards hidden |
| :---: | :---: | :---: |
| ![Pip with a BB question on top and the Codex new-chat button highlighted](docs/multi-harness-stack.png) | ![BB is working and Codex is done, with both thread titles hidden](docs/multi-harness-private.png) | ![Two new-chat buttons and a bell showing three hidden notifications](docs/multi-harness-hidden.png) |
| Hover to expand up to four cards. Scroll for more. | Turn off **Show thread titles on the desktop** to keep just the app names and statuses. | Click the bell to restore cards from both apps. |

To follow Codex alone in the plugin, check **Codex** and then uncheck **BB**. With one app selected, the background pattern disappears and the pencil starts a chat in that app. Only the plugin needs the BB server.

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
| Right-click the pet | Choose **Settings** to configure your pet or **Close split** to close it |
| Control+Option+P on Mac or Ctrl+Alt+P on Windows | Hide or show the pet if the shortcut is available. You can also restore it from the menu bar or system tray |

Blue means work in progress, orange means input or a host connection is needed, red means a failure, and green means an unread result. Reading a result clears its card. Error notifications expire after an hour and completed results after seven days. The desktop menu supports English and Russian.

## Pets and settings

Right-click the pet and turn on **Settings → General → Launch at login** to start it when you sign in to Windows or macOS. This is off by default. Codex Pets starts on its own. The BB Pets plugin opens BB Desktop, so keep the plugin enabled there. Turn the switch off before uninstalling. If you move the app, enable it again from the new location.

In **Settings → General**, select **Check for updates**. For a managed installation, choose **Update to …** to let BB install the compatible version and restart the pet. For Codex Pets or a local plugin, choose **Download version …** and follow the ZIP instructions above. The pet only checks when you click.

If you installed BB Pets 0.9.5 or 0.10.0 from Git or BB Community, run `bb plugin update desktop-pets` once on the computer running the pet. Those versions can show “Couldn’t update” when BB finds a new Git release. Switching servers in BB Desktop only changes which threads the pet follows.

In **Settings → Pet**, drag **Scale** from 50% to 200% to resize the pet. The cards stay the same size. 100% matches the previous Medium preset. Changes apply immediately. **Notifications** controls activity cards and Dots. **General** includes language, app shortcuts and **Hide pet**.

In **Settings → Layout**, adjust card width (50–200%), card height (75–200%) and toolbar scale (50–200%) independently. Card height changes the padding around the two lines of text. Turn on **Allow dragging past screen edges** to let the pet extend beyond the desktop. The toolbar stays on screen and the cards shift inward. You can drag the toolbar to bring the pet back.

In either edition, open **Settings → Notifications → Card position**. The default, **Automatic**, shows cards below the pet in the top half of the screen and above it in the bottom half. **Inverted** reverses this behavior. Choose **Always above** or **Always below** to keep cards on one side. Near an edge, the pet temporarily shifts to make room for a card. Scroll to see the rest.

Both editions read the selected pet and size from Codex on first launch when available. In normal mode, the **Pet** menu lists v1 (8×9), v2 (8×11) and the bundled Pip. The two extra v2 rows provide 16 cursor directions. Each custom pet lives in a separate folder with `pet.json` and a PNG or WebP sheet.

**Settings → Installed plugins → BB Pets** controls the light, dark or system theme and whether thread titles appear. Hide titles before sharing your screen. Open **Settings** on the pet for the remaining preferences. These are stored in the plugin’s files directory, normally `~/.bb/plugins/desktop-pets/files/settings.json`.

```sh
bb desktop-pets status
bb desktop-pets hide
bb desktop-pets show
bb plugin disable desktop-pets
bb plugin enable desktop-pets
```

Use `bb desktop-pets show` after closing the pet from its menu. To upgrade a ZIP installation, extract the next release to a new folder and run `bb plugin install .` there. To remove the plugin and its settings, run `bb plugin remove desktop-pets`. The extracted folder remains on disk.

## Smooth animation (v2-plus)

**Off by default** in both BB Pets and standalone Codex Pets. Both editions include `ardelia-plus`, `reflux-plus`, `fern-goth-plus` and `frieren-goth-plus`.

1. Right-click your pet, open **Settings → Pet** and turn on **Smooth animation**. The app reloads the list for that mode and selects `ardelia-plus` on first use.
2. Open **Pet** to choose another compatible pet. Enable **Follow the cursor** to use the 48 gaze poses.
3. Turn off **Smooth animation** to return to your regular pet. Each mode remembers its pet and folder across restarts. If the saved pet is missing or cannot load, the app picks the first available pet in the new list.

To add your own pet, choose **Open pets folder**, create a subfolder such as `pixel` and put `pet.json` and `spritesheet.webp` inside it. For PNG, change the file name in the manifest too.

BB Pets restores the saved source when the pet is still available. Otherwise, automatic discovery checks `~/.bb/pets`, `~/.codex/pets`, then `~/.claude/pets`. **Pets folder** pins a source for the current mode. Counts exclude bundled pets. Standalone Codex Pets uses only `CODEX_HOME/pets` (normally `~/.codex/pets`) and its bundled pets.

### Example pet.json

```json
{
  "id": "pixel",
  "displayName": "Pixel",
  "spriteVersion": "v2-plus",
  "spritesheetPath": "spritesheet.webp",
  "animationDurationMs": 3000
}
```

### Sheet requirements

Use one transparent **24×11** sheet, normally **4608×2288 px** with **192×208 px** cells. Scaled sheets must have whole cells with a 12∶13 aspect ratio. Leave no gaps or outer padding. Fill every cell, starting at the upper left. Both row and column numbers start at zero.

| Rows | Contents, left to right |
| --- | --- |
| 0–2 | `idle`, `running-right`, `running-left`, one animation per row |
| 3–5 | `waving`, `jumping`, `failed` |
| 6–8 | `waiting`, `running`, `review` |
| 9–10 | `look-00` through `look-23`, then `look-24` through `look-47` |

By default, each animation uses **24 frames in 3 seconds** (8 fps, 125 ms per frame). `animationDurationMs` sets the duration of all nine rows together, from 400 to 10000 ms. For example, `frieren-goth-plus` uses 2000 ms for 12 fps. Each action plays once, then idle loops at the same rate. Gaze uses one still per direction, clockwise from up in 7.5° steps. Right is `look-12`, down is `look-24`, left is `look-36`. See the [complete angle table and offline preview](docs/v2-plus.md).

**If a pet is missing**, check the folder, file name, image dimensions and WebP support. The app detects compatible sheets by size even without the version field. Marking an 8-column sheet as v2-plus cannot convert it. A matching `spritesheet.png` can serve as a fallback. If no sheet loads, the selected mode stays active with a placeholder. Add a compatible pet and reopen **Settings** to refresh the list.

## How it works

The TypeScript service uses the [BB plugin SDK](https://github.com/get-bb/bb/tree/main/packages/plugin-sdk) for BB threads. The native process receives IDs, optional titles, timestamps and status data over standard input. Title privacy applies to both apps. The plugin does not fetch transcripts, install hooks or change Claude or Codex settings.

**Codex support is experimental.** Both editions use the same local watcher on the computer running ChatGPT Desktop. It reads local thread metadata, turn status and read receipts from `state_5.sqlite` and `thread_history_1.sqlite` in `CODEX_HOME` (normally `~/.codex`). It opens both indexes read-only and checks for changes every 1.5 seconds. These internal formats may change. It skips archived and attached threads. Codex actions use the registered `codex://` links.

If you start a thread in BB and continue it in Codex, the pet shows a Codex card when the Desktop log confirms that you started the current turn there. This works with local and remote threads. For local threads, a start event can show a card for up to two minutes while the turn history catches up. You can leave the built-in Codex pet closed.

For local threads, an existing [Codex App Server](https://developers.openai.com/codex/app-server/) control socket lets the pet check for approval and input requests. Windows uses the local Codex CLI proxy for this connection. If the desktop app keeps its server private, a waiting thread may still say **Working**. BB Pets does not launch a second server.

**Remote Codex threads** from Remote Control, SSH and WSL appear alongside local cards when Desktop syncs them. Keep Desktop connected to the host. Clicking a card opens that thread on its original host. You only need the pet on this computer.

The pet reads the local Desktop catalog (`sqlite/codex.db`) and read receipts (`.codex-global-state.sqlite`) in `CODEX_HOME` in read-only mode. It checks recent Desktop logs for turn starts, interruptions, completions and requests for input. It keeps only event types, thread IDs and times in memory and makes no connection to remote machines. If Desktop misses an event, the status can lag or the card may appear only when the result is unread. Remote failures can appear as unread results.

The C++20 overlay is adapted from [Claude Pets](https://github.com/xsharov/claude-pets/tree/9ee4ec240e9151f13b9f9ef7c5d661d4e719d9ef) under the [MIT license](LICENSE). It uses Direct2D on Windows and AppKit/Core Animation on macOS.

## Build and test

Use Node.js 24. The plugin build also requires the BB 0.52.0 CLI. Windows builds require Visual Studio 2022 or Build Tools with MSVC x64, the Windows SDK, CMake and Ninja. On macOS, use Xcode Command Line Tools with the macOS 14 SDK or newer and CMake 3.24+. The build checks both architectures and verifies the app signature.

```sh
npm ci
npm run typecheck
npm test
npm run package:codex
npm run test:codex
```

The standalone build downloads the official Node.js runtime, checks its SHA-256 digest and caches it in `build/runtimes/`. The test extracts the ZIP and runs it against sample Codex data with an empty PATH. To build the BB plugin as well, run the following commands.

```sh
npm run build
npm run test:overlay
npm run package
```

The build produces the native companion in `bin/` and the BB server and app bundles in `dist/`. The overlay test briefly displays sample threads with isolated preferences. The packaging command writes a ZIP to `release/`. To install from source, run `bb plugin install .` after building. Disable the plugin before rebuilding an in-use Windows executable.

To prepare a release, build and test the same version on both platforms. Collect all four ZIPs in `release/` on the Windows build machine. Run `npm run release:tag` from the clean source commit. The tag points to a separate commit containing the Windows executable and the signed Mac app. Publish both editions for each platform. The macOS workflow builds and tests both ZIPs on each push to `master`.

Run `node tools/make-pip.mjs` to regenerate the original sprite sheet and desktop icons.

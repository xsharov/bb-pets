## Follow BB and Codex from one desktop pet

Pip, a tiny blue courier, sits on your Mac or Windows desktop. A stack of cards shows when an agent is working, needs an answer, has failed or has a result you haven't read. Click a card to return to its thread in the right app.

## Multi Harness

BB is selected by default. To follow both apps, open **Follow Harness** in the plugin settings or the pet menu and check **Codex** alongside **BB**. A faint wordmark identifies the source of each card only when both apps are selected.

Click the **bb** symbol or the **Codex** cloud under the pet to start a chat. With one app selected, the pencil starts a chat there. Click the arrow to hide all cards and the bell to bring them back. Its count covers both apps.

## Controls

- Click the paw at the bottom of the BB sidebar to hide, show or reopen the pet.
- Hover over the stack to see up to four threads. Scroll for more.
- Right-click the pet to choose a pet from your BB, Codex or Claude collection, change its size or switch languages.
- For 24-frame pets, add a [v2-plus sheet](https://github.com/xsharov/bb-pets/blob/master/docs/v2-plus.md) and check **v2-plus (experimental)** in the pet menu. This optional mode shows only compatible pets. Turn it off to return to Pip and your regular collection.
- Drag your pet to move it. Hold Option on Mac or Alt on Windows as you release to snap to an edge.
- Press Control+Option+P on Mac or Ctrl+Alt+P on Windows to hide or show the pet. Hide thread titles in the plugin settings before sharing your screen.

## What you need

Use BB Desktop 0.52 or later on macOS 13+ (Apple Silicon or Intel) or Windows 10 or 11 x64. BB needs Git and a desktop session on the computer hosting the BB server. The Mac app has an ad hoc signature and is not notarized by Apple. The Windows executable is unsigned.

BB threads come from the BB SDK. Optional Codex support reads thread metadata and read receipts from the local ChatGPT desktop app's SQLite indexes. This integration is experimental. Waiting for input can appear as working if the app keeps its server private. The pet receives statuses, IDs, timestamps and optional titles. It does not fetch conversation transcripts or change your Codex or Claude settings.

[Installation and usage guide](https://github.com/xsharov/bb-pets#install)

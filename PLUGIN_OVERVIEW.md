## Follow BB and Codex from one desktop pet

Pip, a tiny blue courier, sits on your Mac or Windows desktop. A stack of cards shows when an agent is working, needs an answer, has failed or has a result you haven't read. Click a card to return to its thread in the right app.

## Multi Harness

BB is selected by default. To follow both apps, open **Follow Harness** in the plugin settings or **Settings → Notifications** on the pet and check **Codex** alongside **BB**. A faint wordmark identifies the source of each card only when both apps are selected.

Click the **bb** symbol or the **Codex** cloud under the pet to start a chat. With one app selected, the pencil starts a chat there. Click the arrow to hide all cards and the bell to bring them back. Its count covers both apps.

## Controls

- Click the paw at the bottom of the BB sidebar to hide, show or reopen the pet.
- Hover over the stack to see up to four threads. Scroll for more.
- Right-click the pet and open **Settings** to choose a BB, Codex or Claude pet, adjust the scale from 50% to 200% or switch languages.
- Turn on **Smooth animation** under **Pet** to choose from the bundled pets or add your own [24-frame pet](https://github.com/xsharov/bb-pets/blob/master/docs/v2-plus.md). Turn it off to return to your regular pet. Each mode remembers its own selection.
- Drag your pet to move it. Hold Option on Mac or Alt on Windows as you release to snap to an edge.
- Press Control+Option+P on Mac or Ctrl+Alt+P on Windows to hide or show the pet. Hide thread titles in the plugin settings before sharing your screen.

## What you need

Use BB Desktop 0.52 or later on macOS 13+ (Apple Silicon or Intel) or Windows 10 or 11 x64. BB needs Git for marketplace installs. The Mac app has an ad hoc signature and is not notarized by Apple. The Windows executable is unsigned.

To follow **Desktop Settings → Server**, enable the current BB Pets version on your built-in server and on each remote server. Start the built-in server once before switching. Your BB window sends the selected server’s notification metadata to the local pet over loopback. The paw controls this computer’s pet. Switching BB servers leaves Codex cards unchanged.

On Mac, once the pet has connected to a remote server, the paw can start the built-in server and its enabled plugins when BB reopens on that remote server. Approve `bb-pets://start-local` if prompted. Your window stays on the remote server. Quitting BB Desktop stops the local server started by the paw.

BB threads come from the BB SDK. Optional Codex support follows local threads and Remote Control, SSH and WSL threads synced by ChatGPT Desktop. Click a card to return to the thread on its original host. The pet reads local SQLite indexes and checks recent Desktop logs for turn events. This lets it recognize work started in Codex even when the thread was created in BB. It does not connect to remote Codex hosts, fetch conversation transcripts or change your Codex or Claude settings. This integration is experimental. Remote cards may show only unread results if Desktop misses an event.

[Installation and usage guide](https://github.com/xsharov/bb-pets#install)

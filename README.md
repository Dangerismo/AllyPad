# AllyPad

Use your ROG Ally or ROG Xbox Ally as a wireless Xbox controller for your Windows PC. Someone else wants the TV? Tap **Take the screen** and keep playing on the Ally.

![AllyPad running on a ROG Xbox Ally X20 with touchpad controls and live PC metrics](media/ally-touchpad.jpg)

## Download

**[Download AllyPad 1.0](https://github.com/Dangerismo/AllyPad/releases/download/v1.0/AllyPad_1.0.exe)** · Windows x64 · Portable EXE · 1.75 MB

Run the same file on both devices. English and German · [Source code](Source/) · [Build and verify](BUILDING.md)

## Features

### From TV to handheld and back

- **Switch screens mid-game** — Stream video and audio through Sunshine and Moonlight at up to 1080p and 120 FPS on supported hardware. Tap **Back to TV** or hold **View + Menu** for 0.8 seconds to end the stream. Your game keeps running and the Ally stays connected as your controller.
- **Automatic HDR** — AllyPad streams in HDR when both displays have HDR enabled and the encoder supports 10-bit video. Otherwise it falls back to SDR. You can set HDR separately for the PC and Ally before each stream.
- **Match Ally** — Temporarily switch Windows to the Ally’s resolution, or keep your TV at 4K and scale the stream instead. AllyPad automatically restores the previous resolution and HDR settings when the stream ends.
- **Mini touchpad** — Dock a translucent pad on either side of the stream. Hold to drag, tap with two fingers to right-click or use the scroll strip. Hold a function key (F1–F12) with one finger and move the cursor with another. Taps outside the pad go straight to the game.

### Controller and desktop

- **Xbox controls with rumble** — AllyPad forwards stick and trigger input 1:1 from XInput. Open **Stick test** to check both sticks and triggers live.
- **Windows from the couch** — Use the touchpad or point with the right stick and scroll with the left. RB clicks, RT right-clicks. The keyboard can pop up automatically when you select a text field.
- **Your own shortcut bar** — Assign nine touchscreen buttons to actions like Alt+Tab, fullscreen, media playback and Game Bar. Adjust PC volume, put the PC to sleep or wake it with Wake-on-LAN on supported setups.

### Live stats on the Ally

- **Catch a stutter** — Tap **FPS** for a 30-second frame time graph with average FPS, 1% lows and 0.1% lows. Check GPU temperature, CPU and GPU load, RAM and VRAM without covering the game on your TV.
- **Track down lag spikes** — Tap **Ping** to see the last 10 seconds of latency, plus jitter and late or missing packets. AllyPad automatically adjusts the gamepad send rate up to 1,000 Hz over Wi-Fi. Bluetooth Classic supports up to 125 Hz.

## Screenshots

| Handheld performance view | PC receiver |
| --- | --- |
| [![Live FPS and frametime chart on the handheld](media/ally-performance.jpg)](media/ally-performance.jpg) | [![PC-side controller monitor with an active Wi-Fi connection](media/pc-gaming.png)](media/pc-gaming.png) |

*Device name anonymized in the handheld photos.*

## Setup

1. Start AllyPad on the handheld and the PC. For the first pairing, connect both to the same trusted local network.
2. Select the PC on the handheld and confirm pairing on both devices. Allow private network access if Windows asks. AllyPad reconnects automatically over Wi-Fi.
3. Choose **Gaming** on the PC and enable Gamepad mode on the Ally. Select **Allow FPS** for live frame rates. For desktop controls alone, choose **Remote only**.

Gaming mode may require a one-time [ViGEmBus](https://github.com/nefarius/ViGEmBus/releases/tag/v1.22.0) driver installation on the PC. To launch AllyPad from your Steam library, select **Add to Steam** on the Ally.

Streaming is optional. On first use, AllyPad downloads [Sunshine](https://github.com/SunshineStream/Sunshine) and [Moonlight](https://github.com/moonlight-stream/moonlight-qt) (GPL-3.0) directly from their respective projects.

## Release information

Release **1.0** uses build **1.10**, the number shown in the app. The EXE is unsigned. You can [rebuild it from source](BUILDING.md) and compare the [SHA-256 checksum](SHA256SUMS.txt).

[Third-party notices](THIRD_PARTY_NOTICES.txt)

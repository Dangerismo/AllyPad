# AllyPad

Use your ROG Ally or ROG Xbox Ally as a wireless Xbox controller for your Windows PC. Someone else wants the TV? Tap **Take the screen** and keep playing on the Ally.

![AllyPad running on a ROG Xbox Ally X20 with touchpad controls and live PC metrics](media/ally-touchpad.jpg)

## Download

**[Download AllyPad 1.0](https://github.com/Dangerismo/AllyPad/releases/download/v1.0/AllyPad_1.0.exe)** · Windows x64 · Portable EXE · 1.75 MB

Run the same file on both devices. English and German · [Source code](Source/) · [Build and verify](BUILDING.md)

## Features

- **Xbox controls with rumble.** AllyPad forwards stick and trigger input 1:1 from XInput, with no added dead zone or smoothing.
- **Windows from the couch.** Click through launchers, type, adjust volume or hit Alt+Tab on the touchscreen. In Desktop mode, the right stick moves the cursor and the left scrolls.
- **Stats on the Ally, game on the TV.** Check GPU temperature, CPU load, RAM and VRAM. Tap **FPS** to see the last 30 seconds of frame times alongside your 1% and 0.1% lows.
- **Track down lag spikes.** Tap **Ping** to see jitter and late or missing packets. AllyPad adjusts the gamepad send rate up to 1,000 Hz on Wi-Fi or uses up to 125 Hz over Bluetooth Classic.
- **Switch screens mid-game.** Stream video and audio to the Ally with Sunshine and Moonlight. **Back to TV** ends the stream and leaves the game running on your PC.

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
